#pragma once
#include<string>
#include<cstring>
#include<string_view>
#include<unordered_map>
#include<vector>
using namespace std;
class http_request{
    public:
        http_request();
        void parse(string_view &mess);
        string& getMethod();
        string& getPath();
        unordered_map<string,vector<string>>& getHeaders();
        string& getBody();
        void reset();
        bool isComplete();
        bool isFailed();
        bool isKeep_alive();
    private:
        string method;
        string path;
        string target;
        string version;
        string query;
        
        unordered_map<string,vector<string>> headers;
        string body;
        size_t length;
        enum class State{
            REQUEST_LINE,
            HEADER,
            BODY,
            COMPLETE,
            FAILED,
        };
        State state;
        void parseRequestline(string_view& reqline);
        void parseHeaders(string_view& head);
        void parseBody(string_view& bd);
        void parseTarget(string_view& tar);
        void parseVersion(string_view& v);
        bool validateMethod(string_view md);
        bool validateVersion(string_view v);
        bool validateHeaders(string_view head);
};