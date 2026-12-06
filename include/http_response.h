#pragma once
#include<iostream>
#include<string>
#include<unordered_map>
#include<vector>
#include<string_view>
using namespace std;
class http_response{
    public:
        http_response();
        void setHeader(const string &key,const vector<string> &value);
        void setState(int code,const string &st);
        void setBody(const string &bd);
        string serialize();
        void reset();
        void addHeader(const string &key,const string &value);
        void setVersion(const string &v);
        size_t getLength();
    private:
        int stateCode;
        string state;
        unordered_map<string,vector<string>> header;
        string body;
        size_t length;
        string version;
};