#pragma once
#include<iostream>
#include<algorithm>
#include<string>
#include<unordered_map>
#include<vector>
#include "http_request.h"
#include "http_response.h"
using namespace std;
class http_handler{
    public:
        string handlerRequest(http_request &req,http_response &res);
    private:
        void handleGet(http_request &req,http_response &res);
        void handlerr(http_response &res);
        bool resolvePath(http_request &req,string &path);
        bool readFile(http_request &req,string &context);
        string getFileExtension(http_request &req);
        int err;
};