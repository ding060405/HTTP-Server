#include"server.h"
int main(){
    TCPServer t(AF_INET,"127.0.0.1",12000);
    t.run();
    return 0;
}