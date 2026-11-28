#pragma once
#include<iostream>
#include<netinet/in.h>
#include<sys/socket.h>
#include<sys/types.h>
#include<arpa/inet.h>
#include<unistd.h>
#include<string>
using namespace std;
#define MAX_BACKLOG 128
class TCPServer{
    public:
    TCPServer();
    TCPServer(int _domain,string _host,int _port);
    void run();
    private:
        int domain;
        string host;
        int port;
        int welcomfd;
        void init();
        void acceptconn();
        string recvMess(int fd);
        void sendAll(int fd,string& mess);
        string& handleMess(string &mess);
        void closeTCP();
};