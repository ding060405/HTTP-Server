#include "server.h"
#include<iostream>
#include<cstdio>
#include<cstring>
#include<string>
using namespace std;
//默认地址为127.0.0.0
//默认端口为8080
//默认协议为IPv4
TCPServer::TCPServer():domain(AF_INET),host("127.0.0.0"),port(8080),welcomfd(-1){
}
TCPServer::TCPServer(int _domain,string _host,int _port):domain(_domain),host(_host),port(_port),welcomfd(-1){
}
//create welcome socket
void TCPServer:: init(){
    // creat socket
    welcomfd=socket(domain,SOCK_STREAM,0);
    int op=1;
    setsockopt(welcomfd,SOL_SOCKET,SO_REUSEADDR,&op,sizeof(op));
    if(welcomfd<0){
        perror("socket");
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
    listen(welcomfd,MAX_BACKLOG);
    return;
}
void TCPServer::acceptconn(){
    while(true){
        sockaddr_in clientaddr{};
        socklen_t len=sizeof(clientaddr);
        int connfd=accept(welcomfd,(sockaddr*)&clientaddr,&len);
        if(connfd<0){
            perror("accept");
            exit(1);
        }
        string mess=recvMess(connfd);
        cout<<"\""<<mess<<"\""<<"was recieved"<<endl;
        mess=handleMess(mess);
        sendAll(connfd,mess);
        cout<<"\""<<mess<<"\""<<"was sended"<<endl;
        close(connfd);
    }
    return ;
}
string TCPServer::recvMess(int connfd){
    string mess;
    char buffer[2048];
    while(true){
        if(mess.find("\r\n\r\n")!=string::npos){
            break;
        }
        ssize_t n=recv(connfd,buffer,sizeof(buffer),0);
        if(n>0){
            mess.append(buffer,n);
        }
        else if(n==0){
            cout<<"HTTP request is not complete"<<endl;
            exit(1);
        }
        else if(n<0){
            perror("recv");
            exit(1);
        }
    }
    return mess;
}
void TCPServer::sendAll(int connfd,string& mess){
    ssize_t sendn=0;
    while(sendn<(ssize_t)mess.size()){
        ssize_t m=send(connfd,mess.c_str()+sendn,mess.size()-sendn,0);
        if(m<=0){
            break;
        }
        sendn+=m;
    }
    if(sendn!=(ssize_t)mess.size()){
        perror("send");
        exit(1);    
    }
    return;
}
string TCPServer::handleMess(string &mess){
   string retmess;
   string statline="HTTP/1.1 200 ok\r\n";
   string headline="Content-Type:text/plain\r\nContent-Length:5\r\nConnection:close\r\n";
   string entline="\r\nHello";
   retmess+=statline+headline+entline;
   return retmess;
}
void TCPServer::closeTCP(){
    close(welcomfd);
}
void TCPServer::run(){
    init();
    acceptconn();
    closeTCP();
}
