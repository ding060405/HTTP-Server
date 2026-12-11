#include"utils.h"
#include<iostream>
using namespace std;
bool setNonBlock(int fd){
    auto flag=fcntl(fd,F_GETFL);
    if(flag<0) return false;
    if(fcntl(fd,F_SETFL,flag|O_NONBLOCK)<0) return false;
    return true;
}