#pragma once
#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <memory>
#include <unistd.h>
#include <cstring>
#include <errno.h>
#include <poll.h>
#include "drone.pb.h"
class Socket
{
public:
    virtual void createSockfd() = 0;
    virtual bool bindPort(uint16_t port) = 0;
    virtual ssize_t sendTo(const pilot::DroneStatus &status, const struct sockaddr_in &dest) = 0;
    virtual ssize_t recvFrom(char *buf, size_t buf_len, struct sockaddr_in &client_addr) = 0;
    virtual void closeSocket() = 0;
};
class PilotLinkUdpServer : public Socket
{
private:
    void triggerConnectionLossFailsafe()
    {
        // 补救措施 C：发送紧急指令回传给无人机
        // 强制 ESP32-S3 进入停步模式，直到收到下一个合法包
        std::cerr << "[SYSTEM] 链路干扰过大，尝试向无人机发送『原地悬停』指令..." << std::endl;
        pilot::DroneStatus emergency_cmd;
        emergency_cmd.set_is_emergency(true); // 借用这个字段触发避障逻辑
        // 调用之前写的 sendTo 发送给无人机
    }
    void handleMessage(const char *buffer, ssize_t len)
    {
        pilot::DroneStatus status;

        // 1. 将收到的二进制字段反序列化为 Protobuf 对象
        if (status.ParseFromArray(buffer, len))
        {
            std::cout << "\n[收到数据] 无人机ID: " << status.drone_id() << std::endl;
            std::cout << "当前距离: " << status.distance() << "m" << std::endl;

            if (status.is_emergency() || status.distance() <= 1.0)
            {
                std::cout << "\033[31m[危险] 触发急刹保护！\033[0m" << std::endl;
            }
            else if (status.distance() <= 2.0)
            {
                std::cout << "\033[33m[警告] 前方障碍物过近！\033[0m" << std::endl;
            }
            else
            {
                std::cout << "\033[32m[安全] 飞行路径清晰\033[0m" << std::endl;
            }
        }
        else
        {
            std::cerr << "[ERROR] Protobuf 协议解析失败！" << std::endl;
            _parse_error_streak++;
            if (_parse_error_streak > 10)
            {
                // 补救措施 B：连续 10 个包解析失败，判定为“通讯链路异常”
                triggerConnectionLossFailsafe();
            }
        }
    }

public:
    PilotLinkUdpServer(uint16_t port)
        : _sockfd(-1), _port(port), _is_running(false)
    {
        createSockfd();
        bindPort(_port);
    }
    void createSockfd() override
    {
        _sockfd = ::socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0);
        if (_sockfd < 0)
        {
            perror("sockfd create error");
            exit(-1);
        }
    }
    
    bool bindPort(uint16_t port) override
    {
        memset(&_addr, 0, sizeof(_addr));
        _addr.sin_family = AF_INET;
        _addr.sin_port = htons(port);
        _addr.sin_addr.s_addr = INADDR_ANY;
        if (bind(_sockfd, (struct sockaddr *)&_addr, sizeof(_addr)) < 0)
        {
            perror("bind port error");
            close(_sockfd);
            exit(-2);
        }
        // 设置为非阻塞（已用 SOCK_NONBLOCK，此处冗余确认）
        fcntl(_sockfd, F_SETFL, O_NONBLOCK);
        std::cout << "[INFO] UDP server listening on port:" << port << std::endl;
        return true;
    }
    ssize_t sendTo(const pilot::DroneStatus &status, const struct sockaddr_in &dest) override
    {
        std::string serialized;
        // 将协议对象序列化为二进制字符串
        status.SerializeToString(&serialized);
        // 发送 UDP 数据报
        return sendto(_sockfd, serialized.data(), serialized.size(), 0,
                      (struct sockaddr *)&dest, sizeof(dest));
    }
    ssize_t recvFrom(char *buf, size_t buf_len, struct sockaddr_in &client_addr) override
    {
        socklen_t addr_len = sizeof(client_addr);
        // recvfrom 会填充 client_addr 以便我们知道数据是哪台无人机发的
        return recvfrom(_sockfd, buf, buf_len, 0, (struct sockaddr *)&client_addr, &addr_len);
    }
    void closeSocket() override
    {
        close(_sockfd);
    }

    void service()
    {
        _is_running = true;
        const int MAX_BUF = 4096;
        char buffer[MAX_BUF];
        struct sockaddr_in client_addr;

        // D. 配置 poll 结构体，用于监听读事件 (POLLIN)
        struct pollfd pfd;
        pfd.fd = _sockfd;
        pfd.events = POLLIN;

        std::cout << "[SUCCESS] PilotLink 高性能后端已在端口 " << _port << " 启动..." << std::endl;

        while (_is_running)
        {
            // E. 使用 poll 进行高效轮询，超时时间 100ms
            int ret = poll(&pfd, 1, 100);

            if (ret < 0)
            {
                if (errno == EINTR)
                    continue; // 处理系统中断
                break;
            }

            if (ret > 0 && (pfd.revents & POLLIN))
            {
                // F. 发现有数据进入，调用接收函数
                ssize_t n = recvFrom(buffer, MAX_BUF, client_addr);
                if (n > 0)
                {
                    // G. 接收成功，调用业务逻辑进行协议解析
                    handleMessage(buffer, n);
                }
                else
                {
                    _is_running = false;
                    std::cerr << "[ERROR]RecvFrom error,sockfd:" << _sockfd << std::endl;
                }
            }

            // H. 这里可以添加心跳检测或日志定时任务
        }
    }

private:
    int _sockfd;
    uint16_t _port;
    struct sockaddr_in _addr;
    bool _is_running;
    int _parse_error_streak = 0;
};