#include"http_connection.h"
#include"http_request.h"
#include"http_response.h"
#include<string_view>
#include<cerrno>
http_connection::http_connection(){
    fd=-1;
    writeOffset=0;
    keepAlive=false;
    state=connectionState::READING;
}
http_connection::http_connection(int connfd){
    fd=connfd;
    writeOffset=0;
    keepAlive=false;
    state=connectionState::READING;
}
IOResult http_connection::Read(){
    char buffer[2048];
    if(!readBuffer.empty()){
        string_view view(readBuffer);
        req.parse(view);
        auto consumed=readBuffer.size()-view.size();
        readBuffer.erase(0,consumed);        
    }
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
            return IOResult::CLOSE;
        }
        else if(n<0){
            if(errno==EINTR) continue;
            if(errno==EAGAIN||errno==EWOULDBLOCK) return IOResult::AGAIN;
            else return IOResult::ERROR;
        }
    }
    if(req.isFailed()) return IOResult::ERROR;
    state=connectionState::PROCESSING;
    return IOResult::COMPLETE;
}
void http_connection::Process(){
    http_handler h;
    h.handlerRequest(req,res);
    setConnection();
    if(keepAlive) res.setHeader("connection",{"keep-alive"});
    else res.setHeader("connection",{"close"});
    writeBuffer=res.serialize();
    writeOffset=0;
    state=connectionState::WRITING;
    return;
}
IOResult http_connection::Write(){
    while(writeOffset<writeBuffer.size()){
        auto m=send(fd,writeBuffer.c_str()+writeOffset,writeBuffer.size()-writeOffset,MSG_NOSIGNAL);
        if(m>0){
            writeOffset+=m;
        }
        if(m<0){
            if(errno==EINTR) continue;
            if(errno==EAGAIN||errno==EWOULDBLOCK) return IOResult::AGAIN;
            else return IOResult::ERROR;
        }
        if(m==0) break;
    }
    if(writeBuffer.size()!=writeOffset) return IOResult::ERROR;
    state=connectionState::COMPLETE;
    return IOResult::COMPLETE;
}
bool http_connection::Close(){
    if(fd==-1) return true;
    int ret=close(fd);
    fd=-1;
    return ret==0;
}
void http_connection::Reset(){
    req.reset();
    res.reset();
    writeBuffer.clear();
    writeOffset=0;
    keepAlive=false;
    state=connectionState::READING;
    return;
}
void http_connection::setConnection(){
    if(req.isKeep_alive()) keepAlive=true;
    else keepAlive=false;
    return;
}
bool http_connection::isKeepAlive(){
    return keepAlive;
}
http_connection::~http_connection(){
    Close();
}
connectionState http_connection::getState(){
    return state;
}