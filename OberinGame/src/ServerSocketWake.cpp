// Shared socket wake helpers used by server listener threads.

#include "ServerSocketWake.h"

#include <cstring>

#if defined(_WIN32)
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#endif

void ServerCloseSocket(SocketHandle socketHandle)
{
    if (socketHandle == kInvalidSocketHandle)
    {
        return;
    }

#if defined(_WIN32)
    shutdown(socketHandle, SD_BOTH);
    closesocket(socketHandle);
#else
    shutdown(socketHandle, SHUT_RDWR);
    close(socketHandle);
#endif
}

bool ServerCreateWakeSocketPair(ServerSocketWakePair* wakePair)
{
    if (wakePair == nullptr)
    {
        return false;
    }

    wakePair->readSocket = kInvalidSocketHandle;
    wakePair->writeSocket = kInvalidSocketHandle;

#if defined(_WIN32)
    SocketHandle listenerSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenerSocket == kInvalidSocketHandle)
    {
        return false;
    }

    struct sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;

    if (bind(listenerSocket, reinterpret_cast<struct sockaddr*>(&address), sizeof(address)) != 0)
    {
        ServerCloseSocket(listenerSocket);
        return false;
    }

    if (listen(listenerSocket, 1) != 0)
    {
        ServerCloseSocket(listenerSocket);
        return false;
    }

    int addressLength = sizeof(address);
    if (getsockname(listenerSocket, reinterpret_cast<struct sockaddr*>(&address), &addressLength) != 0)
    {
        ServerCloseSocket(listenerSocket);
        return false;
    }

    wakePair->writeSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (wakePair->writeSocket == kInvalidSocketHandle)
    {
        ServerCloseSocket(listenerSocket);
        return false;
    }

    if (connect(wakePair->writeSocket, reinterpret_cast<struct sockaddr*>(&address), sizeof(address)) != 0)
    {
        ServerCloseSocket(wakePair->writeSocket);
        wakePair->writeSocket = kInvalidSocketHandle;
        ServerCloseSocket(listenerSocket);
        return false;
    }

    wakePair->readSocket = accept(listenerSocket, nullptr, nullptr);
    ServerCloseSocket(listenerSocket);
    if (wakePair->readSocket == kInvalidSocketHandle)
    {
        ServerCloseSocket(wakePair->writeSocket);
        wakePair->writeSocket = kInvalidSocketHandle;
        return false;
    }

    return true;
#else
    int sockets[2] = {-1, -1};
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) != 0)
    {
        return false;
    }

    wakePair->readSocket = sockets[0];
    wakePair->writeSocket = sockets[1];
    return true;
#endif
}

void ServerDrainWakeSocket(const ServerSocketWakePair* wakePair)
{
    if (wakePair == nullptr || wakePair->readSocket == kInvalidSocketHandle)
    {
        return;
    }

    char buffer[64];
#if defined(_WIN32)
    (void) recv(wakePair->readSocket, buffer, static_cast<int>(sizeof(buffer)), 0);
#else
    (void) recv(wakePair->readSocket, buffer, sizeof(buffer), 0);
#endif
}

void ServerSignalWakeSocket(const ServerSocketWakePair* wakePair)
{
    if (wakePair == nullptr || wakePair->writeSocket == kInvalidSocketHandle)
    {
        return;
    }

    const char wakeByte = '\n';
#if defined(_WIN32)
    (void) send(wakePair->writeSocket, &wakeByte, 1, 0);
#else
    (void) send(wakePair->writeSocket, &wakeByte, 1, 0);
#endif
}

void ServerCloseWakeReadSocket(ServerSocketWakePair* wakePair)
{
    if (wakePair == nullptr)
    {
        return;
    }
    ServerCloseSocket(wakePair->readSocket);
    wakePair->readSocket = kInvalidSocketHandle;
}

void ServerCloseWakeWriteSocket(ServerSocketWakePair* wakePair)
{
    if (wakePair == nullptr)
    {
        return;
    }
    ServerCloseSocket(wakePair->writeSocket);
    wakePair->writeSocket = kInvalidSocketHandle;
}

void ServerCloseWakeSocketPair(ServerSocketWakePair* wakePair)
{
    ServerCloseWakeReadSocket(wakePair);
    ServerCloseWakeWriteSocket(wakePair);
}
