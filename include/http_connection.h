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
enum class IOResult{
            ERROR,
            AGAIN,
            COMPLETE,
            CLOSE,
        };
enum class connectionState{
            READING,
            PROCESSING,
            WRITING,
            COMPLETE,
    };
class http_connection{
    public:
        http_connection();
        http_connection(int connfd);
        IOResult Read();
        void Process();
        IOResult Write();
        bool Close();
        void Reset();
        bool isKeepAlive();
        ~http_connection();
        http_connection(const http_connection&) = delete;
        http_connection& operator=(const http_connection&) = delete;
        connectionState getState();
    private:
        int fd;
        http_request req;
        http_response res;
        string readBuffer;
        string writeBuffer;
        size_t writeOffset;
        bool keepAlive;
        void setConnection();
        connectionState state;
};