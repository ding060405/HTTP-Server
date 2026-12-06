#include"http_response.h"
#include<iostream>
#include<string>
#include<string_view>
#include<vector>
#include<unordered_map>
#include<cctype>
#include<algorithm>
using namespace std;
http_response::http_response(){
    stateCode=200;
    state="OK";
    version="HTTP/1.1";
    length=0;
}
void http_response::setHeader(const string &key,const vector<string> &value){
    string k=key;
    transform(k.begin(),k.end(),k.begin(),[](unsigned char c){
                return tolower(c);
            });
    header[k]=value;
    return;
}
void http_response::setState(int code,const string &st){
    stateCode=code;
    state=st;
    return;
}
void http_response::setBody(const string &bd){
    body=bd;
    length=bd.size();
    return;
}
string http_response::serialize(){
    string response;
    response.append(version);
    response.append(" ");
    response.append(to_string(stateCode));
    response.append(" ");
    response.append(state);
    response.append("\r\n");
    string hd;
    for(auto &[key,value]:header){
        for(auto &x:value){
            hd.append(key);
            hd.append(": ");
            hd.append(x);
            hd.append("\r\n");
        }
    }
    response.append(hd);
    response.append("\r\n");
    response.append(body);
    return response;
}
size_t http_response::getLength(){
    return length;;
}
void http_response::reset(){
    stateCode=200;
    state="OK";
    header.clear();
    body.clear();
    length=0;
    version="HTTP/1.1";
    return;
}
void http_response::addHeader(const string &key,const string &value){
    string k=key;
    transform(k.begin(),k.end(),k.begin(),[](unsigned char c){
                return tolower(c);
            });
    header[k].push_back(value);
    return;
}
void http_response::setVersion(const string &v){
    version=v;
}