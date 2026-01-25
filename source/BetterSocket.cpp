#include "BetterSocket.h"

#include <stdexcept>

BetterSocket::~BetterSocket() {
    Cleanup();
}

bool BetterSocket::Initialize() {
    if(WSAStartup(MAKEWORD(2,2), &wsaData)!=0) {
        // TO DO: Handle error
        return false;
    }

    if(socketType==SocketType::TCP)
        listenSocket=WSASocket(AF_INET, SOCK_STREAM, IPPROTO_TCP, nullptr, 0, WSA_FLAG_OVERLAPPED);
    else
        listenSocket=WSASocket(AF_INET, SOCK_DGRAM, IPPROTO_UDP, nullptr, 0, WSA_FLAG_OVERLAPPED);

    DWORD disable=0;
    if(setsockopt(listenSocket, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<char *>(&disable), sizeof(int))==SOCKET_ERROR) {
        // TO DO: Handle error
        return false;
    }

    addr.sin6_family=AF_INET6;
    addr.sin6_addr=in6addr_any;
    addr.sin6_port=htons(port);

    if(bind(listenSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr))==SOCKET_ERROR) {
        // TO DO: Handle error
        throw std::runtime_error("Can't bind socket");
    }
    listen(listenSocket, SOMAXCONN);

    iocp=CreateIoCompletionPort(INVALID_HANDLE_VALUE, nullptr, 0, 0);
    CreateIoCompletionPort(iocp, INVALID_HANDLE_VALUE, 0, 1);

    const uint numReceiveThreads=std::thread::hardware_concurrency()*2;
    const uint numSendThreads=std::thread::hardware_concurrency();

    receivePool=std::make_unique<ThreadPool>(numReceiveThreads);
    for(uint i=0;i<numReceiveThreads;i++) {
        receivePool->Submit([this](LPVOID lpParam)->DWORD {
            auto iocpHandle=lpParam;
            DWORD bytesTransferred;
            ULONG_PTR completionKey;
            OVERLAPPED* overlapped;

            while(true) {
                if(const BOOL result=GetQueuedCompletionStatus(iocpHandle, &bytesTransferred, &completionKey, &overlapped, INFINITE); !result||overlapped==nullptr) {
                    // TO DO: Handle error
                    continue;
                }

                auto* perIoContent=reinterpret_cast<PerIoContent*>(overlapped);
                SOCKET clientSocket=perIoContent->socket;

                if(bytesTransferred==0) {
                    // Connection closed
                    if(OnClose) OnClose(clientSocket);
                    messageMap.erase(clientSocket);
                    closesocket(clientSocket);
                    delete perIoContent;
                    continue;
                }

                std::string data(perIoContent->buffer, bytesTransferred);
                DataProcessing:
                if(const size_t pos=data.find(eof); pos!=std::string::npos) {
                    // Message process
                    messageMap[clientSocket].append(data.substr(0, pos));
                    data=data.substr(pos+eof.size());

                    // Trigger OnReceive event
                    if(OnReceive) OnReceive(clientSocket, messageMap[clientSocket]);

                    messageMap[clientSocket].clear();
                    if(!data.empty()) goto DataProcessing;
                }

                delete perIoContent;
            }
            return 0;
        }, static_cast<LPVOID>(iocp));
    }

    sendPool=std::make_unique<ThreadPool>(numSendThreads);
    for(uint i=0;i<numSendThreads;i++) {
        sendPool->Submit([](LPVOID lpParam)->DWORD {
            auto iocpHandle=lpParam;
            DWORD bytesTransferred;
            ULONG_PTR completionKey;
            OVERLAPPED* overlapped;

            while(true) {
                if(const BOOL result=GetQueuedCompletionStatus(iocpHandle, &bytesTransferred, &completionKey, &overlapped, INFINITE); !result||overlapped==nullptr) {
                    // TO DO: Handle error
                    continue;
                }

                auto* perIoContent=reinterpret_cast<PerIoContent*>(overlapped);
                SOCKET clientSocket=perIoContent->socket;

                if(bytesTransferred==0) continue;

                DWORD flags=1;
                DWORD sendSize=0;

                if(const int ret=WSASend(clientSocket, &perIoContent->wsaBuf, flags, &sendSize, 0, &perIoContent->overlapped, nullptr); ret==SOCKET_ERROR&&WSAGetLastError()!=WSA_IO_PENDING) {
                    // TO DO: Handle error
                }

                delete perIoContent;
            }

            return 0;
        }, static_cast<LPVOID>(iocp));
    }

    Start();

    return true;
}

void BetterSocket::Cleanup() {
    if(listenSocket!=INVALID_SOCKET) {
        closesocket(listenSocket);
        listenSocket=INVALID_SOCKET;
    }
    if(iocp) {
        CloseHandle(iocp);
        iocp=nullptr;
    }
    WSACleanup();
}

bool BetterSocket::Send(const std::string& data) {
    // TO DO: Implement send functionality
    return true;
}

void BetterSocket::Start() {
    while(true) {
        SOCKET clientSocket=accept(listenSocket, nullptr, nullptr);
        if(clientSocket==INVALID_SOCKET) continue;
        if(OnAccept) OnAccept(clientSocket);

        // Associate clientSocket with IOCP and initiate recv
        CreateIoCompletionPort(reinterpret_cast<HANDLE>(clientSocket), iocp, (ULONG_PTR)clientSocket, 0);

        // Prepare PerIoContent for receiving data
        auto* perIoContent=new PerIoContent();
        ZeroMemory(perIoContent, sizeof(*perIoContent));
        perIoContent->socket=clientSocket;
        perIoContent->wsaBuf.buf=perIoContent->buffer;
        perIoContent->wsaBuf.len=BUFFER_SIZE;
        DWORD flags=0;
        DWORD recvSize=0;
        if(WSARecv(clientSocket, &perIoContent->wsaBuf, 1, &recvSize, &flags, &perIoContent->overlapped, nullptr)==SOCKET_ERROR) {
            if(WSAGetLastError()!=WSA_IO_PENDING) {
                // TO DO: Handle error
                delete perIoContent;
                continue;
            }
        }
    }
}