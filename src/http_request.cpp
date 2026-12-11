#include"http_request.h"
#include<iostream>
#include<string_view>
#include<cctype>
#include<algorithm>
#include <charconv>
#include <system_error>
using namespace std;
http_request::http_request(){
    length=0;
    state=State::REQUEST_LINE;
}
void http_request::parse(string_view &mess){
    while(state!=State::COMPLETE&&state!=State::FAILED){
        switch(state){
            case State::REQUEST_LINE:{
                auto pos=mess.find("\r\n");
                if(pos==string::npos){
                    return;
                }
                string_view reql=mess.substr(0,pos);
                parseRequestline(reql);
                mess.remove_prefix(pos+2);
                break;
            }
            case State::HEADER:{
                if(mess.substr(0,2)=="\r\n"){
                    state=State::FAILED;
                    return;
                }
                auto pos=mess.find("\r\n\r\n");
                if(pos==string::npos){
                    return;
                }
                auto h=mess.substr(0,pos+2);
                mess.remove_prefix(pos+4);
                parseHeaders(h);
                break;
            }
            case State::BODY:{
                parseBody(mess);
                return;
            }
            default :{
                return;
            }
        }
    }
    return;
}
void http_request::parseRequestline(string_view& reqline){
    //找到method结束的位置
    auto pos=reqline.find(" ");
    if(pos==string::npos){
        state=State::FAILED;
        return;
    }
    string tmethod(reqline.substr(0,pos));
    if(!validateMethod(tmethod)){
        state=State::FAILED;
        return;
    }
    method=tmethod;
    reqline.remove_prefix(pos+1);
    // 找到target结束的位置
    pos=reqline.find(" ");
    if(pos==string::npos){
        state=State::FAILED;
        return;
    }
    target=reqline.substr(0,pos);
    string_view t=target;
    parseTarget(t);
    reqline.remove_prefix(pos+1);
    //剩余为版本信息
    if(reqline.empty()){
        state=State::FAILED;
        return;
    }
    if(!validateVersion(reqline)){
        state=State::FAILED;
        return;
    }
    parseVersion(reqline);
    state=State::HEADER;
    return;
}
void http_request::parseHeaders(string_view& head){
    size_t pos;
    while((pos=head.find("\r\n"))!=string_view::npos){
        string_view line=head.substr(0,pos);
        head.remove_prefix(pos+2);
        auto temp_pos=line.find(':');
        if(temp_pos==string::npos){
            state=State::FAILED;
            return;
        }
        // 提取键
        string key(line.substr(0,temp_pos));
        line.remove_prefix(temp_pos+1);
        transform(key.begin(),key.end(),key.begin(),[](unsigned char c){
            return tolower(c);
        });
        string value="";
        if(!line.empty()){
            auto first=line.find_first_not_of(" \t");
            auto end=line.find_last_not_of(" \t");
            if(first!=string::npos)
                // 提取值
                value=line.substr(first,end-first+1);
        }
        headers[key].push_back(value);
    }
    state=State::BODY;
    return;
}
void http_request::parseBody(string_view& bd){
    auto &h=getHeaders();
    if(h.find("transfer-encoding")!=h.end()){
        state=State::FAILED;
        return;
    }
    if(h.find("content-length")!=h.end()){
        auto &len=h["content-length"];
        if(len.size()>1){
            state=State::FAILED;
            return;
        }
        auto result=from_chars(len[0].data(),len[0].data()+len[0].size(),length);
        if (result.ec != errc{} ||
            result.ptr != len[0].data() + len[0].size()) {
            state = State::FAILED;
            return;
        }
        if(bd.size()<length) return;
        body=bd.substr(0,length);
        bd.remove_prefix(length);
        state=State::COMPLETE;
        return;
    }
    else{
        state=State::COMPLETE;
        return;
    }
}
void http_request::parseTarget(string_view &tar){
    auto pos=tar.find('?');
    // 有查询参数
    if(pos==string::npos){
        path=tar;
    }
    // 无查询参数
    else{
        path=tar.substr(0,pos);
        tar.remove_prefix(pos+1);
        query=tar;
    }
    return;
}
void http_request::parseVersion(string_view &v){
    version=v;
    return;
}
bool http_request::validateMethod(string_view md){
    string tmd(md);
    return tmd=="GET"||tmd=="POST"||tmd=="HEAD"||tmd=="DELETE"||tmd=="PUT";
}
bool http_request::validateVersion(string_view v){
    if(v=="HTTP/1.1"||v=="HTTP/1.0") return true;
    else return false;
}
//void http_request::validateHeaders(string_view &head){}
string& http_request::getMethod(){
    return method;
}
string& http_request::getPath(){
    return path;
}
unordered_map<string,vector<string>>& http_request::getHeaders(){
    return headers;
}
string& http_request::getBody(){
    return body;
}
void http_request::reset(){
    method.clear();
    path.clear();
    target.clear();
    version.clear();
    query.clear();   
    headers.clear();
    body.clear();
    length=0;
    state=State::REQUEST_LINE;
    return; 
}
bool http_request::isComplete(){
    if(state==State::COMPLETE) return true;
    else return false;
}
bool http_request::isFailed(){
    if(state==State::FAILED) return true;
    else return false;
}
bool http_request::isKeep_alive(){
    bool keep=false;
    auto it=headers.find("connection");
    if(it!=headers.end()){
        auto &[key,value]=*it;
        for(auto v:value){
            transform(v.begin(),v.end(),v.begin(),[](unsigned char c){
                return tolower(c);
            });
            string_view view(v);
            while(!view.empty()){
                auto pos=view.find(",");
                string_view temp=view.substr(0,pos);
                auto first=temp.find_first_not_of(" \t");
                auto last=temp.find_last_not_of(" \t");
                if(first!=string_view::npos&&last!=string_view::npos){
                    temp=temp.substr(first,last-first+1);
                    if(temp=="close") return false;
                    if(temp=="keep-alive") keep=true;
                }
                if(pos==string_view::npos) break;
                view.remove_prefix(pos+1);
            }
        }
    }
    if(version=="HTTP/1.1") return true;
    if(version=="HTTP/1.0") return keep;
    return false;
}