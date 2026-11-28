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
    return;
}
void TCPServer::acceptconn(){
    cout<<"listening the port "<<port<<"......"<<endl;
    listen(welcomfd,MAX_BACKLOG);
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
    ssize_t total=0;
    char buffer[2048];
    while(true){
        ssize_t n=recv(connfd,buffer+total,sizeof(buffer)-total,0);
        if(n>0){
            total+=n;
        }
        else if(n==0){
            break;
        }
        else{
            perror("recv");
            exit(1);
        }
    }

    string res=string(buffer);
    return res;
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
string& TCPServer::handleMess(string &mess){
    for(auto &c : mess){
        c=tolower(c);
    }
    return mess;
}
void TCPServer::closeTCP(){
    close(welcomfd);
}
void TCPServer::run(){
    init();
    acceptconn();
    closeTCP();
}
