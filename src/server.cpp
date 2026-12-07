#include "server.h"
#include "http_request.h"
#include "http_response.h"
#include "http_handler.h"
#include<iostream>
#include<cstdio>
#include<cstring>
#include<string>
#include<cerrno>
#include<string_view>
using namespace std;
//默认地址为127.0.0.0
//默认端口为8080
//默认协议为IPv4
TCPServer::TCPServer():domain(AF_INET),host("127.0.0.1"),port(8080),welcomfd(-1){
}
TCPServer::TCPServer(int _domain,string _host,int _port):domain(_domain),host(_host),port(_port),welcomfd(-1){
}
//create welcome socket
void TCPServer:: init(){
    // creat socket
    welcomfd=socket(domain,SOCK_STREAM,0);
    if(welcomfd<0){
        perror("socket");
        exit(1);
    }
    int op=1;
    if((setsockopt(welcomfd,SOL_SOCKET,SO_REUSEADDR,&op,sizeof(op)))<0){
        perror("setsockopt");
        exit(1);
    }
    // bind socket to the IP:port
    sockaddr_in addr{};
    addr.sin_family=domain;
    addr.sin_port=htons(port);
    if(inet_pton(domain,host.c_str(),&addr.sin_addr)<=0){
        perror("inet_pton");
        exit(1);
    }
    if(bind(welcomfd,(sockaddr*)&addr,sizeof(addr))<0){
        perror("bind");
        exit(1);
    }
    cout<<"listening the port "<<port<<"......"<<endl;
    if(listen(welcomfd,MAX_BACKLOG)<0){
        close(welcomfd);
        return;
    }
    return;
}
void TCPServer::acceptconn(){
    while(true){
        http_request req;
        http_response res;
        sockaddr_in clientaddr{};
        socklen_t len=sizeof(clientaddr);
        int connfd=accept(welcomfd,(sockaddr*)&clientaddr,&len);
        if(connfd<0){
            if(errno==EINTR) continue;
            perror("accept");
            continue;
        }
        if(!recvRequest(connfd,req)){
            close(connfd);
            continue;
        }
        string resMess=handleMess(req,res);
        if(!sendAll(connfd,resMess)){
            close(connfd);
            continue;
        }
        cout<<"\""<<resMess<<"\""<<"was sended"<<endl;
        close(connfd);
    }
    return ;
}
bool TCPServer::recvRequest(int connfd,http_request &req){
    char buffer[2048];
    string mess;
    
    while(!req.isComplete()&&!req.isFailed()){
        auto n=recv(connfd,buffer,sizeof(buffer),0);
        if(n>0){
            mess.append(buffer,n);
            string_view view(mess);
            req.parse(view);
            size_t consumed=mess.size()-view.size();
            mess.erase(0,consumed);
        } 
        else if(n==0){
            if(req.isComplete()||req.isFailed()) break;
            else return false;
        }
        else if(n<0){
            if(errno==EINTR){
                continue;
            }
            else return false;
        }
    }
    if(req.isFailed()) return false;
    return true;
}
bool TCPServer::sendAll(int connfd,const string& mess){
    ssize_t sendn=0;
    while(sendn<(ssize_t)mess.size()){
        ssize_t m=send(connfd,mess.c_str()+sendn,mess.size()-sendn,MSG_NOSIGNAL);
        if(m<0){
            if(errno==EINTR) continue;
            else return false;
        }
        if(m==0){
            break;
        }
        if(m>0) sendn+=m;
    }
    if(sendn!=(ssize_t)mess.size()){
        return false;   
    }
    return true;
}
string TCPServer::handleMess(http_request &req,http_response &res){
    http_handler h;
    return h.handlerRequest(req,res);
}
void TCPServer::closeTCP(){
    close(welcomfd);
}
void TCPServer::run(){
    init();
    acceptconn();
    closeTCP();
}
