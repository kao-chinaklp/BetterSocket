#ifndef BETTERSOCKET_H
#define BETTERSOCKET_H

#include "ThreadPool.h"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <string>

#pragma comment(lib, "ws2_32.lib")

constexpr int BUFFER_SIZE{1024};

struct PerIoContent {
    OVERLAPPED overlapped;
    WSABUF wsaBuf;
    char buffer[BUFFER_SIZE];
    SOCKET socket;
};

class BetterSocket {
    typedef unsigned int uint;
    std::string eof="\r\n\r\n";

    public:
        enum class SocketType {
            TCP,
            UDP
        };

        using OnAcceptHandler=std::function<void(SOCKET client)>;
        using OnReceiveHandler=std::function<void(SOCKET client, const std::string& data)>;
        using OnCloseHandler=std::function<void(SOCKET client)>;

    public:
        explicit BetterSocket(const uint port, const SocketType type) : port(port), socketType(type) {}
        ~BetterSocket();

        bool Initialize();
        void Cleanup();

    private:
        OnAcceptHandler OnAccept;
        OnReceiveHandler OnReceive;
        OnCloseHandler OnClose;

        bool Send(const std::string& data);
        void Start();

    private:
        WSADATA wsaData{};
        SOCKET listenSocket{};
        sockaddr_in6 addr{};
        HANDLE iocp{};
        uint port;
        SocketType socketType;

        std::unique_ptr<ThreadPool> receivePool;
        std::unique_ptr<ThreadPool> sendPool;
        std::unordered_map<SOCKET, std::string> messageMap;
};

#endif //BETTERSOCKET_H