#include <iostream>
#include <string>
#include <arpa/inet.h>
#include <unistd.h>
#include "drone.pb.h"

int main() {
    // 1. 配置目标地址（发给你的 pilot_server）
    std::string server_ip = "127.0.0.1";
    int port = 8080;

    // 2. 构造并填充数据 (对应你 proto 截图中的字段)
    pilot::DroneStatus status;
    status.set_drone_id(101);       // 无人机 ID
    status.set_distance(0.5f);      // 避障距离 (米)
    status.set_pitch(5.2f);         // 俯仰角
    status.set_roll(-2.1f);         // 横滚角
    status.set_is_emergency(true); // 紧急状态

    // 3. 序列化成二进制字符串
    std::string output;
    if (!status.SerializeToString(&output)) {
        std::cerr << "序列化失败！" << std::endl;
        return -1;
    }

    // 4. 创建 UDP Socket 并发送
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in servaddr;
    servaddr.sin_family = AF_INET;
    servaddr.sin_port = htons(port);
    servaddr.sin_addr.s_addr = inet_addr(server_ip.c_str());

    ssize_t sent_bytes = sendto(sock, output.c_str(), output.size(), 0,
                                (struct sockaddr*)&servaddr, sizeof(servaddr));

    if (sent_bytes > 0) {
        std::cout << "------------------------------------" << std::endl;
        std::cout << "已向 " << server_ip << ":" << port << " 发送 Protobuf 数据包" << std::endl;
        std::cout << "数据内容: ID=" << status.drone_id() 
                  << ", Dist=" << status.distance() << "m" << std::endl;
        std::cout << "序列化后长度: " << sent_bytes << " 字节" << std::endl;
        std::cout << "------------------------------------" << std::endl;
    } else {
        perror("发送失败");
    }

    close(sock);
    return 0;
}
