#include"http_connection.h"
#include"http_request.h"
#include"http_response.h"
#include<string_view>
#include<cerrno>
http_connection::http_connection(){
    fd=-1;
    writeOffset=0;
}
http_connection::http_connection(int connfd){
    fd=connfd;
    writeOffset=0;
}
bool http_connection::Read(){
    char buffer[2048];
    while(!req.isComplete()&&!req.isFailed()){
        auto n=recv(fd,buffer,sizeof(buffer),0);
        if(n>0){
            readBuffer.append(buffer,n);
            string_view v(readBuffer);
            req.parse(v);
            auto consumed=readBuffer.size()-v.size();
            readBuffer.erase(0,consumed);
        }  
        else if(n==0){
            return false;
        }
        else if(n<0){
            if(errno==EINTR) continue;
            else return false;
        }
    }
    if(req.isFailed()) return false;
    return true;
}
void http_connection::Process(){
    http_handler h;
    writeBuffer=h.handlerRequest(req,res);
    writeOffset=0;
    return;
}
bool http_connection::Write(){
    while(writeOffset<writeBuffer.size()){
        auto m=send(fd,writeBuffer.c_str()+writeOffset,writeBuffer.size()-writeOffset,MSG_NOSIGNAL);
        if(m>0){
            writeOffset+=m;
        }
        if(m<0){
            if(errno==EINTR) continue;
            else return false;
        }
        if(m==0) break;
    }
    if(writeBuffer.size()!=writeOffset) return false;
    return true;
}
bool http_connection::Close(){
    if(fd==-1) return true;
    int ret=close(fd);
    fd=-1;
    return ret==0;
}
http_connection::~http_connection(){
    Close();
}