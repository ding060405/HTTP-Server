#pragma once
#include"http_request.h"
#include "http_response.h"
#include "http_handler.h"
#include<string>
#include<unordered_map>
#include<vector>
#include<netinet/in.h>
#include<sys/socket.h>
#include<sys/types.h>
#include<arpa/inet.h>
#include<unistd.h>
using namespace std;
class http_connection{
    public:
        http_connection();
        http_connection(int connfd);
        bool Read();
        void Process();
        bool Write();
        bool Close();
        ~http_connection();
        http_connection(const http_connection&) = delete;
        http_connection& operator=(const http_connection&) = delete;
    private:
        int fd;
        http_request req;
        http_response res;
        string readBuffer;
        string writeBuffer;
        size_t writeOffset;
};