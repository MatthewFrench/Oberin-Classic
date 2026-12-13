// Shared socket wake helpers for server-owned listener threads.
// The pattern is: listener thread blocks on select(listener, wakeRead), and
// shutdown writes a byte to wakeWrite so the listener exits and closes its own
// listening socket cleanly.

#ifndef OBERIN_SERVER_SOCKET_WAKE_H
#define OBERIN_SERVER_SOCKET_WAKE_H

#if defined(_WIN32)
#include <winsock2.h>
using SocketHandle = SOCKET;
constexpr SocketHandle kInvalidSocketHandle = INVALID_SOCKET;
#else
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
constexpr SocketHandle kInvalidSocketHandle = -1;
#endif

struct ServerSocketWakePair
{
    SocketHandle readSocket = kInvalidSocketHandle;
    SocketHandle writeSocket = kInvalidSocketHandle;
};

void ServerCloseSocket(SocketHandle socketHandle);
bool ServerCreateWakeSocketPair(ServerSocketWakePair* wakePair);
void ServerDrainWakeSocket(const ServerSocketWakePair* wakePair);
void ServerSignalWakeSocket(const ServerSocketWakePair* wakePair);
void ServerCloseWakeReadSocket(ServerSocketWakePair* wakePair);
void ServerCloseWakeWriteSocket(ServerSocketWakePair* wakePair);
void ServerCloseWakeSocketPair(ServerSocketWakePair* wakePair);

#endif // OBERIN_SERVER_SOCKET_WAKE_H
