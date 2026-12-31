#include "Inetaddress.h"
#include <cstring>
#include <strings.h>
#include <sys/socket.h>
#include <sys/socket.h>
#include <arpa/inet.h>
InetAddress::InetAddress(uint16_t port, std::string ip) {
    bzero(&addr_, sizeof(addr_));
    addr_.sin_family = AF_INET;
    addr_.sin_port = htons(port);
    inet_pton(AF_INET, ip.c_str(), &addr_.sin_addr);
}
std::string InetAddress::toIp() const {
    char buf[128];
    inet_ntop(AF_INET, &addr_.sin_addr, buf, sizeof(buf));
    return buf;
}
std::string InetAddress::toIpPort() const {
    char buf[128];
    inet_ntop(AF_INET, &addr_.sin_addr, buf, sizeof(buf));
    size_t len = strlen(buf);
    uint16_t port = ntohs(addr_.sin_port);
    sprintf(buf + len, ":%u", port);
    return buf;
}
uint16_t InetAddress::toPort() const {
    return ntohs(addr_.sin_port);
}
// int main()
// {
//     InetAddress addr(8888);
//     std::cout<<addr.toIpPort()<<std::endl;
// }