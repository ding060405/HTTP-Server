#include "http_handler.h"
#include<iostream>
#include<algorithm>
#include<unordered_map>
#include<string>
#include<vector>
#include<filesystem>
#include<fstream>
#include<fcntl.h>
#include<sys/stat.h>
#include<unistd.h>
#include<cerrno>
#include<cstring>
using namespace std;
#define METHOD -3
#define PATH -2
#define NOTALLOWFILE -1
string http_handler::handlerRequest(http_request &req,http_response &res){
    res.reset();
    err=0;
    string &m=req.getMethod();
    if(m=="GET"){
        handleGet(req,res);
    }
    else{
        err=METHOD;
        handlerr(res);
    }
    string seg=res.serialize();
    return seg;
}
void http_handler::handleGet(http_request &req,http_response &res){
    string content;
    if(!readFile(req,content)){
        handlerr(res);
        return;
    }
    res.setState(200,"OK");
    string ext=getFileExtension(req);
    string mime="application/octet-stream";
    if(ext=="html"){
        mime="text/html";
    }
    else if(ext=="css") mime="text/css";
    else if(ext=="js")  mime="text/javascript";
    else if(ext=="png") mime="image/png";
    else if(ext=="jpg") mime="image/jpeg";
    else if(ext=="txt") mime="text/plain";
    else if(ext=="json") mime="application/json";
    res.setBody(content);
    res.setHeader("content-length",{to_string(content.size())});
    res.setHeader("content-type",{mime});
    res.setHeader("connection",{"close"});
}
void http_handler::handlerr(http_response &res){
    switch(err){
        case METHOD:
            {
                string temp="Not Implemented";
                res.setState(501,temp);
                res.setBody(temp);
                res.addHeader("content-length",{to_string(temp.size())});
                res.addHeader("content-type",{"text/plain"});
                res.addHeader("connection",{"close"});
                break;
            }
        case ENOENT:
        case ENOTDIR:
            {
                res.setState(404,"Not Found");
                res.setBody("Not Found");
                res.addHeader("content-length",{to_string(9)});
                res.addHeader("content-type",{"text/plain"});
                res.addHeader("connection",{"close"});
                break;
            }
            case EACCES:
            case PATH:
            case NOTALLOWFILE:
            case EPERM:
            case ELOOP:
                {
                    res.setState(403,"Forbidden");
                    res.setBody("Forbidden");
                    res.addHeader("content-length",{to_string(9)});
                    res.addHeader("content-type",{"text/plain"});
                    res.addHeader("connection",{"close"});
                    break;
                }
            case EMFILE:
            case ENFILE:
                {
                    string temp="Service Unavailable";
                    res.setState(503,temp);
                    res.setBody(temp);
                    res.addHeader("content-length",{to_string(temp.size())});
                    res.addHeader("content-type",{"text/plain"});
                    res.addHeader("connection",{"close"});
                    break;
                }
            default:{
                    string temp="Internal Server Error";
                    res.setState(500,temp);
                    res.setBody(temp);
                    res.addHeader("content-length",{to_string(temp.size())});
                    res.addHeader("content-type",{"text/plain"});
                    res.addHeader("connection",{"close"});
                    break;
            }
    }
}
bool http_handler::resolvePath(http_request &req,string &path){
    string p=req.getPath();
    if(p.empty()||p[0]!='/'){
        err=PATH;
        return false;
    }
    if(p.find("..")!=string::npos){
        err=PATH;
        return false;
    }
    if(p.find('\0')!=string::npos){
        err=PATH;
        return false;
    }
    if(p.find("%")!=string::npos){
        err=PATH;
        return false;
    }
    if(p=="/"){
        p.append("index.html");
    }
    path.append("www");
    path.append(p);
    return true;
}
bool http_handler::readFile(http_request &req,string &content){
    string path;
    if(!resolvePath(req,path)){
        err=PATH;
        return false;
    }
    int fd=open(path.c_str(),O_RDONLY|O_CLOEXEC);
    if(fd<0){
        err=errno;
        return false;
    }
    struct stat st{};
    if(fstat(fd,&st)==-1){
        err=errno;
        close(fd);
        return false;
    }
    if(!S_ISREG(st.st_mode)){
        err=NOTALLOWFILE;
        close(fd);
        return false;
    }
    char buf[2048];
    while(true){
        auto n=read(fd,buf,sizeof(buf));
        if(n>0) content.append(buf,n);
        else if(n==0) break;
        else if(n==-1&&errno==EINTR){
            continue;
        }
        else if(n==-1){
            err=errno;
            close(fd);
            return false;
        }
    }
    close(fd);
    return true;
}
string http_handler::getFileExtension(http_request &req){
    string p=req.getPath();
    if(p=="/") return "html";
    transform(p.begin(),p.end(),p.begin(),[](unsigned char c){
        return tolower(c);
    });
    auto slash=p.rfind("/");
    auto dot=p.rfind(".");
    if(dot==string::npos){
        //无扩展名
        return "";
    }
    else if(dot==slash+1){
        //无扩展名
        return "";
    }
    else if(dot>slash){
        return p.substr(dot+1);
    }
    else return "";
}