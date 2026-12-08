#include "server.h"
#include"http_connection.h"
#include<iostream>
#include<cstdio>
#include<cstring>
#include<string>
#include<cerrno>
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
    if(listen(welcomfd,MAX_BACKLOG)<0){
        perror("listen");
        close(welcomfd);
        exit(1);
    }
    cout<<"listening the port "<<port<<"......"<<endl;
    return;
}
void TCPServer::acceptconn(){
    while(true){
        sockaddr_in clientaddr{};
        socklen_t len=sizeof(clientaddr);
        int connfd=accept(welcomfd,(sockaddr*)&clientaddr,&len);
        if(connfd<0){
            if(errno==EINTR) continue;
            perror("accept");
            continue;
        }
        http_connection hc(connfd);
        if(!hc.Read()){
            continue;
        }
        hc.Process();
        if(!hc.Write()){
            continue;
        }
    }
    return ;
}
void TCPServer::closeTCP(){
    close(welcomfd);
}
void TCPServer::run(){
    init();
    acceptconn();
    closeTCP();
}
