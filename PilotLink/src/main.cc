#include"Udp.hpp"
int main()
{
    PilotLinkUdpServer server(8080);
    server.service();
    std::cout << "[INFO] 正在关闭通信链路..." << std::endl;
    server.closeSocket();  
}
