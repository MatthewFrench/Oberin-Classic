// Dedicated supervisor IPC endpoint for native server lifecycle control.
// It only exists when the server is launched with explicit control endpoint
// configuration, and it is intentionally separate from feature-owned services.
//
// Hot-reload lifecycle contract:
// - "prepare-restart" sends the first player warning and takes the first checkpoint save.
// - "shutdown <delay>" starts the 5/3/1 countdown, then the final save/quit path.
// - "cancel-shutdown" aborts a pending countdown before final quit so a newer build can take over.
// - Control replies must be best-effort only; socket write failures must never kill the server.

#include "ServerControlService.h"

#include "Shell.h"
#include "Network.h"
#include "FileIO.h"
#include "ServerSocketWake.h"

#ifdef end
#undef end
#endif

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <mutex>
#include <string>
#include <thread>

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace
{

std::mutex gServerControlMutex;
std::thread* gServerControlThread = nullptr;
std::atomic<bool> gServerControlRunning(false);
std::atomic<unsigned long> gServerControlShutdownAtTick(0);
std::atomic<int> gServerControlShutdownDelaySeconds(0);
std::atomic<int> gServerControlLastCountdownWarningSeconds(-1);
enum ServerControlShutdownPhase
{
    kServerControlShutdownIdle = 0,
    kServerControlShutdownCountdown = 1,
    kServerControlShutdownSaving = 2,
    kServerControlShutdownReady = 3,
};
std::atomic<int> gServerControlShutdownPhase(kServerControlShutdownIdle);
std::string gServerControlEndpoint;
std::string gServerControlToken;

#if defined(_WIN32)
HANDLE gServerControlPipe = INVALID_HANDLE_VALUE;
#else
SocketHandle gServerControlListenerSocket = kInvalidSocketHandle;
ServerSocketWakePair gServerControlWakePair;
#endif

std::string ReadEnvironmentString(const char* key)
{
    const char* rawValue = getenv(key);
    return rawValue == nullptr ? std::string() : std::string(rawValue);
}

bool ParseShutdownDelaySeconds(const std::string& rawDelayText, int& shutdownDelaySeconds)
{
    errno = 0;
    char* endPtr = nullptr;
    const long parsedValue = strtol(rawDelayText.c_str(), &endPtr, 10);
    if (endPtr == rawDelayText.c_str() || (endPtr != nullptr && *endPtr != '\0'))
    {
        return false;
    }
    if (errno == ERANGE || parsedValue < 0 || parsedValue > static_cast<long>(std::numeric_limits<int>::max()))
    {
        return false;
    }

    shutdownDelaySeconds = static_cast<int>(parsedValue);
    return true;
}

const char* DescribeShutdownPhase(const int shutdownPhase)
{
    switch (shutdownPhase)
    {
    case kServerControlShutdownCountdown:
        return "countdown";
    case kServerControlShutdownSaving:
        return "saving";
    case kServerControlShutdownReady:
        return "ready";
    default:
        return "idle";
    }
}

std::string TrimControlMessage(const std::string& text)
{
    size_t endIndex = text.size();
    while (endIndex > 0)
    {
        const char currentChar = text[endIndex - 1];
        if (currentChar != '\r' && currentChar != '\n' && currentChar != '\0')
        {
            break;
        }
        endIndex -= 1;
    }

    return text.substr(0, endIndex);
}

bool ParseTokenAndPayload(
    const std::string& rawPayload,
    std::string& providedToken,
    std::string& remainingPayload)
{
    const std::string payload = TrimControlMessage(rawPayload);
    const size_t separatorIndex = payload.find(' ');
    if (separatorIndex == std::string::npos)
    {
        providedToken = payload;
        remainingPayload.clear();
        return !providedToken.empty();
    }

    providedToken = payload.substr(0, separatorIndex);
    size_t nextPayloadIndex = separatorIndex + 1;
    while (nextPayloadIndex < payload.size() && payload[nextPayloadIndex] == ' ')
    {
        nextPayloadIndex += 1;
    }
    remainingPayload = payload.substr(nextPayloadIndex);
    return !providedToken.empty();
}

bool ValidateControlToken(const std::string& rawPayload, std::string& remainingPayload, std::string& responseLine)
{
    std::string providedToken;
    if (!ParseTokenAndPayload(rawPayload, providedToken, remainingPayload))
    {
        responseLine = "error invalid-request\n";
        return false;
    }

    if (providedToken != gServerControlToken)
    {
        responseLine = "error token-mismatch\n";
        return false;
    }

    return true;
}

void LogServerControlAuditMessage(const char* message)
{
    if (message == nullptr || message[0] == '\0')
    {
        return;
    }

    fi_WriteToErrorLog(message);
    fprintf(stderr, "[ServerControlService] %s\n", message);
}

int BroadcastSystemTextToPlayers(char systemText[kStringLength])
{
    int recipientCount = 0;

    for (int playerIndex = 1; playerIndex < kMaxPlayers; playerIndex++)
    {
        if (player[playerIndex].active && player[playerIndex].online && player[playerIndex].id != 0)
        {
            nw_SendSystemTextToClient(playerIndex, systemText);
            recipientCount += 1;
        }
    }

    return recipientCount;
}

int CountActivePlayersForShutdown()
{
    int activePlayerCount = 0;
    for (int playerIndex = 1; playerIndex < kMaxPlayers; playerIndex++)
    {
        if (player[playerIndex].active)
        {
            activePlayerCount += 1;
        }
    }
    return activePlayerCount;
}

void ScheduleShutdownWithoutBroadcast(const int shutdownDelaySeconds)
{
    const unsigned long currentTick = TickCount();
    gServerControlShutdownDelaySeconds.store(shutdownDelaySeconds);
    gServerControlShutdownAtTick.store(currentTick + static_cast<unsigned long>(shutdownDelaySeconds) * 60ul);
    gServerControlLastCountdownWarningSeconds.store(shutdownDelaySeconds);
    gServerControlShutdownPhase.store(kServerControlShutdownCountdown);
}

void ResetScheduledShutdownState()
{
    gServerControlShutdownAtTick.store(0);
    gServerControlShutdownDelaySeconds.store(0);
    gServerControlLastCountdownWarningSeconds.store(-1);
    gServerControlShutdownPhase.store(kServerControlShutdownIdle);
}

void SaveServerCheckpointWithLog(const char* reason)
{
    fprintf(stderr, "[ServerControlService] Saving checkpoint (%s).\n", reason);
    fi_SaveServerRuntimeCheckpoint();
}

void BroadcastAndAuditSystemText(char systemText[kStringLength], const char* auditContext)
{
    char auditMessage[kStringLength];
    const int recipientCount = BroadcastSystemTextToPlayers(systemText);

    snprintf(auditMessage,
             sizeof(auditMessage),
             "%s recipients=%d message=\"%s\"",
             auditContext,
             recipientCount,
             systemText);
    LogServerControlAuditMessage(auditMessage);
}

void BroadcastShutdownCountdownWarning(const int remainingSeconds)
{
    char shutdownMessage[kStringLength];

    if (remainingSeconds <= 0)
    {
        strcpy(shutdownMessage, "Server shutting down now.");
    }
    else if (remainingSeconds == 1)
    {
        strcpy(shutdownMessage, "Server shutting down in 1 second.");
    }
    else
    {
        snprintf(shutdownMessage, sizeof(shutdownMessage), "Server shutting down in %d seconds.", remainingSeconds);
    }

    BroadcastAndAuditSystemText(shutdownMessage, "shutdown warning broadcast");
}

void MaybeBroadcastShutdownCountdownReminder(const long remainingSeconds)
{
    static const int kReminderThresholds[] = {3, 1};
    const int lastWarningSeconds = gServerControlLastCountdownWarningSeconds.load();

    if (remainingSeconds <= 0)
    {
        return;
    }

    for (size_t thresholdIndex = 0; thresholdIndex < sizeof(kReminderThresholds) / sizeof(kReminderThresholds[0]); thresholdIndex += 1)
    {
        const int threshold = kReminderThresholds[thresholdIndex];
        if (remainingSeconds <= threshold && lastWarningSeconds > threshold)
        {
            BroadcastShutdownCountdownWarning(threshold);
            gServerControlLastCountdownWarningSeconds.store(threshold);
            return;
        }
    }
}

bool HandleShutdownCommand(const std::string& rawPayload, std::string& responseLine)
{
    std::string delayPayload;
    if (!ValidateControlToken(rawPayload, delayPayload, responseLine))
    {
        return false;
    }

    int shutdownDelaySeconds = 0;
    if (!delayPayload.empty() && !ParseShutdownDelaySeconds(delayPayload, shutdownDelaySeconds))
    {
        responseLine = "error invalid-delay\n";
        return false;
    }

    const unsigned long currentTick = TickCount();
    const unsigned long maxDelayTicks = (std::numeric_limits<unsigned long>::max() - currentTick) / 60ul;
    if (static_cast<unsigned long>(shutdownDelaySeconds) > maxDelayTicks)
    {
        responseLine = "error invalid-delay\n";
        return false;
    }

    BroadcastShutdownCountdownWarning(shutdownDelaySeconds);
    SaveServerCheckpointWithLog("shutdown scheduled");
    ScheduleShutdownWithoutBroadcast(shutdownDelaySeconds);
    fprintf(stderr, "[ServerControlService] Shutdown countdown scheduled for %d seconds.\n", shutdownDelaySeconds);
    responseLine = "shutdown-ack\n";
    return true;
}

bool HandleShutdownStatusCommand(const std::string& rawPayload, std::string& responseLine)
{
    std::string ignoredPayload;
    if (!ValidateControlToken(rawPayload, ignoredPayload, responseLine))
    {
        return false;
    }

    const int shutdownPhase = gServerControlShutdownPhase.load();
    const int activePlayers = CountActivePlayersForShutdown();
    const unsigned long shutdownAtTick = gServerControlShutdownAtTick.load();
    long remainingSeconds = 0;
    if (shutdownAtTick > 0)
    {
        const unsigned long currentTick = TickCount();
        if (shutdownAtTick > currentTick)
        {
            remainingSeconds = static_cast<long>((shutdownAtTick - currentTick + 59ul) / 60ul);
        }
    }

    char responseBuffer[128];
    snprintf(responseBuffer,
             sizeof(responseBuffer),
             "shutdown-status %s activePlayers=%d remainingSeconds=%ld\n",
             DescribeShutdownPhase(shutdownPhase),
             activePlayers,
             remainingSeconds);
    responseLine = responseBuffer;
    return true;
}

bool HandleBroadcastCommand(const std::string& rawPayload, std::string& responseLine)
{
    std::string messagePayload;
    if (!ValidateControlToken(rawPayload, messagePayload, responseLine))
    {
        return false;
    }

    const std::string systemText = TrimControlMessage(messagePayload);
    if (systemText.empty())
    {
        responseLine = "error empty-message\n";
        return false;
    }
    if (systemText.size() >= kStringLength)
    {
        responseLine = "error message-too-long\n";
        return false;
    }

    char messageBuffer[kStringLength];
    strncpy(messageBuffer, systemText.c_str(), sizeof(messageBuffer) - 1);
    messageBuffer[sizeof(messageBuffer) - 1] = '\0';
    BroadcastAndAuditSystemText(messageBuffer, "control broadcast");
    responseLine = "broadcast-ack\n";
    return true;
}

bool HandlePrepareRestartCommand(const std::string& rawPayload, std::string& responseLine)
{
    std::string messagePayload;
    if (!ValidateControlToken(rawPayload, messagePayload, responseLine))
    {
        return false;
    }

    const std::string systemText = TrimControlMessage(messagePayload);
    if (systemText.empty())
    {
        responseLine = "error empty-message\n";
        return false;
    }
    if (systemText.size() >= kStringLength)
    {
        responseLine = "error message-too-long\n";
        return false;
    }

    char messageBuffer[kStringLength];
    strncpy(messageBuffer, systemText.c_str(), sizeof(messageBuffer) - 1);
    messageBuffer[sizeof(messageBuffer) - 1] = '\0';
    SaveServerCheckpointWithLog("restart prepare");
    BroadcastAndAuditSystemText(messageBuffer, "restart prepare broadcast");
    fprintf(stderr, "[ServerControlService] Restart prepare warning sent.\n");
    responseLine = "prepare-restart-ack\n";
    return true;
}

bool HandleCheckpointSaveCommand(const std::string& rawPayload, std::string& responseLine)
{
    std::string ignoredPayload;
    if (!ValidateControlToken(rawPayload, ignoredPayload, responseLine))
    {
        return false;
    }

    SaveServerCheckpointWithLog("explicit checkpoint request");
    responseLine = "checkpoint-ack\n";
    return true;
}

bool HandleCancelShutdownCommand(const std::string& rawPayload, std::string& responseLine)
{
    std::string ignoredPayload;
    if (!ValidateControlToken(rawPayload, ignoredPayload, responseLine))
    {
        return false;
    }

    const int shutdownPhase = gServerControlShutdownPhase.load();
    if (shutdownPhase != kServerControlShutdownCountdown)
    {
        responseLine = "cancel-shutdown-too-late\n";
        return false;
    }

    char messageBuffer[kStringLength];
    strcpy(messageBuffer, "Hot reload interrupted. Restart countdown reset for a new build; a fresh countdown starts when the replacement is ready.");
    BroadcastAndAuditSystemText(messageBuffer, "shutdown cancel broadcast");
    ResetScheduledShutdownState();
    fprintf(stderr, "[ServerControlService] Pending shutdown canceled before final quit signal.\n");
    responseLine = "cancel-shutdown-ack\n";
    return true;
}

bool HandleControlCommand(const std::string& rawCommandLine, std::string& responseLine)
{
    const std::string commandLine = TrimControlMessage(rawCommandLine);
    const size_t separatorIndex = commandLine.find(' ');
    const std::string command = separatorIndex == std::string::npos
        ? commandLine
        : commandLine.substr(0, separatorIndex);
    const std::string payload = separatorIndex == std::string::npos
        ? std::string()
        : commandLine.substr(separatorIndex + 1);

    if (command == "shutdown")
    {
        return HandleShutdownCommand(payload, responseLine);
    }
    if (command == "broadcast")
    {
        return HandleBroadcastCommand(payload, responseLine);
    }
    if (command == "prepare-restart")
    {
        return HandlePrepareRestartCommand(payload, responseLine);
    }
    if (command == "checkpoint-save")
    {
        return HandleCheckpointSaveCommand(payload, responseLine);
    }
    if (command == "cancel-shutdown")
    {
        return HandleCancelShutdownCommand(payload, responseLine);
    }
    if (command == "shutdown-status")
    {
        return HandleShutdownStatusCommand(payload, responseLine);
    }

    responseLine = "error unsupported-command\n";
    return false;
}

#if defined(_WIN32)
void CloseServerControlPipe()
{
    if (gServerControlPipe == INVALID_HANDLE_VALUE)
    {
        return;
    }

    CloseHandle(gServerControlPipe);
    gServerControlPipe = INVALID_HANDLE_VALUE;
}

void ServerControlThreadMain()
{
    fprintf(stderr, "[ServerControlService] Listening on named pipe %s.\n", gServerControlEndpoint.c_str());

    while (gServerControlRunning.load())
    {
        const BOOL connected = ConnectNamedPipe(gServerControlPipe, nullptr)
            ? TRUE
            : (GetLastError() == ERROR_PIPE_CONNECTED);

        if (!connected)
        {
            if (!gServerControlRunning.load())
            {
                break;
            }
            DisconnectNamedPipe(gServerControlPipe);
            continue;
        }

        char buffer[256] = {0};
        DWORD bytesRead = 0;
        if (ReadFile(gServerControlPipe, buffer, sizeof(buffer) - 1, &bytesRead, nullptr) != 0 && bytesRead > 0)
        {
            const std::string commandLine(buffer, buffer + bytesRead);
            std::string responseLine;
            (void) HandleControlCommand(commandLine, responseLine);
            DWORD bytesWritten = 0;
            (void) WriteFile(gServerControlPipe, responseLine.data(), static_cast<DWORD>(responseLine.size()), &bytesWritten, nullptr);
        }

        FlushFileBuffers(gServerControlPipe);
        DisconnectNamedPipe(gServerControlPipe);
    }
}

bool StartServerControlLocked()
{
    gServerControlEndpoint = ReadEnvironmentString("OBERIN_SERVER_CONTROL_ENDPOINT");
    gServerControlToken = ReadEnvironmentString("OBERIN_SERVER_CONTROL_TOKEN");
    if (gServerControlEndpoint.empty() || gServerControlToken.empty())
    {
        return false;
    }

    gServerControlPipe = CreateNamedPipeA(
        gServerControlEndpoint.c_str(),
        PIPE_ACCESS_DUPLEX,
        PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
        1,
        256,
        256,
        0,
        nullptr);
    if (gServerControlPipe == INVALID_HANDLE_VALUE)
    {
        fprintf(stderr, "[ServerControlService] Failed to create named pipe %s.\n", gServerControlEndpoint.c_str());
        return false;
    }

    gServerControlRunning.store(true);
    gServerControlThread = new std::thread(ServerControlThreadMain);
    return true;
}
#else
void CloseServerControlSocket()
{
    if (gServerControlListenerSocket != kInvalidSocketHandle)
    {
        ServerCloseSocket(gServerControlListenerSocket);
        gServerControlListenerSocket = kInvalidSocketHandle;
    }
}

void WakeServerControlSocket()
{
    ServerSignalWakeSocket(&gServerControlWakePair);
}

void ConfigureClientSocketForControlReplies(const SocketHandle clientSocket)
{
#if defined(SO_NOSIGPIPE)
    const int enableNoSigPipe = 1;
    (void) setsockopt(
        clientSocket,
        SOL_SOCKET,
        SO_NOSIGPIPE,
        reinterpret_cast<const char*>(&enableNoSigPipe),
        sizeof(enableNoSigPipe));
#else
    (void) clientSocket;
#endif
}

void SendServerControlResponseBestEffort(const SocketHandle clientSocket, const std::string& responseLine)
{
    if (responseLine.empty())
    {
        return;
    }

    int sendFlags = 0;
#if defined(MSG_NOSIGNAL)
    sendFlags |= MSG_NOSIGNAL;
#endif

    const ssize_t bytesSent = send(clientSocket, responseLine.data(), responseLine.size(), sendFlags);
    if (bytesSent < 0)
    {
        fprintf(stderr, "[ServerControlService] Control reply send failed (errno=%d).\n", errno);
    }
}

void ServerControlThreadMain()
{
    fprintf(stderr, "[ServerControlService] Listening on unix socket %s.\n", gServerControlEndpoint.c_str());

    while (gServerControlRunning.load())
    {
        fd_set readSet;
        FD_ZERO(&readSet);
        FD_SET(gServerControlListenerSocket, &readSet);
        FD_SET(gServerControlWakePair.readSocket, &readSet);
        const SocketHandle maxSocket = gServerControlListenerSocket > gServerControlWakePair.readSocket
            ? gServerControlListenerSocket
            : gServerControlWakePair.readSocket;

        const int selectResult = select(
            static_cast<int>(maxSocket + 1),
            &readSet,
            nullptr,
            nullptr,
            nullptr);
        if (selectResult <= 0)
        {
            if (!gServerControlRunning.load())
            {
                break;
            }
            continue;
        }

        if (FD_ISSET(gServerControlWakePair.readSocket, &readSet))
        {
            ServerDrainWakeSocket(&gServerControlWakePair);
            if (!gServerControlRunning.load())
            {
                break;
            }
        }

        if (!FD_ISSET(gServerControlListenerSocket, &readSet))
        {
            continue;
        }

        const SocketHandle clientSocket = accept(gServerControlListenerSocket, nullptr, nullptr);
        if (clientSocket == kInvalidSocketHandle)
        {
            if (!gServerControlRunning.load())
            {
                break;
            }
            continue;
        }

        if (!gServerControlRunning.load())
        {
            ServerCloseSocket(clientSocket);
            break;
        }

        struct timeval readTimeout = {};
        readTimeout.tv_sec = 0;
        readTimeout.tv_usec = 250000;
        ConfigureClientSocketForControlReplies(clientSocket);
        (void) setsockopt(
            clientSocket,
            SOL_SOCKET,
            SO_RCVTIMEO,
            reinterpret_cast<const char*>(&readTimeout),
            sizeof(readTimeout));

        char buffer[256] = {0};
        const ssize_t bytesRead = read(clientSocket, buffer, sizeof(buffer) - 1);
        if (bytesRead > 0)
        {
            const std::string commandLine(buffer, buffer + bytesRead);
            std::string responseLine;
            (void) HandleControlCommand(commandLine, responseLine);
            SendServerControlResponseBestEffort(clientSocket, responseLine);
        }

        ServerCloseSocket(clientSocket);
    }

    CloseServerControlSocket();
    ServerCloseWakeReadSocket(&gServerControlWakePair);
}

bool StartServerControlLocked()
{
    gServerControlEndpoint = ReadEnvironmentString("OBERIN_SERVER_CONTROL_ENDPOINT");
    gServerControlToken = ReadEnvironmentString("OBERIN_SERVER_CONTROL_TOKEN");
    if (gServerControlEndpoint.empty() || gServerControlToken.empty())
    {
        return false;
    }

    if (!ServerCreateWakeSocketPair(&gServerControlWakePair))
    {
        fprintf(stderr, "[ServerControlService] Failed to create wake socket pair.\n");
        return false;
    }

    unlink(gServerControlEndpoint.c_str());
    gServerControlListenerSocket = socket(AF_UNIX, SOCK_STREAM, 0);
    if (gServerControlListenerSocket < 0)
    {
        fprintf(stderr, "[ServerControlService] Failed to create unix socket.\n");
        ServerCloseWakeSocketPair(&gServerControlWakePair);
        return false;
    }

    struct sockaddr_un address = {};
    address.sun_family = AF_UNIX;
    if (gServerControlEndpoint.size() >= sizeof(address.sun_path))
    {
        fprintf(stderr,
                "[ServerControlService] Control socket path too long (%zu >= %zu): %s\n",
                gServerControlEndpoint.size(),
                sizeof(address.sun_path),
                gServerControlEndpoint.c_str());
        ServerCloseWakeSocketPair(&gServerControlWakePair);
        CloseServerControlSocket();
        return false;
    }
    strncpy(address.sun_path, gServerControlEndpoint.c_str(), sizeof(address.sun_path) - 1);

    if (bind(gServerControlListenerSocket, reinterpret_cast<struct sockaddr*>(&address), sizeof(address)) != 0)
    {
        fprintf(stderr, "[ServerControlService] Failed to bind unix socket %s.\n", gServerControlEndpoint.c_str());
        CloseServerControlSocket();
        ServerCloseWakeSocketPair(&gServerControlWakePair);
        return false;
    }

    if (listen(gServerControlListenerSocket, 4) != 0)
    {
        fprintf(stderr, "[ServerControlService] Failed to listen on unix socket %s.\n", gServerControlEndpoint.c_str());
        CloseServerControlSocket();
        ServerCloseWakeSocketPair(&gServerControlWakePair);
        unlink(gServerControlEndpoint.c_str());
        return false;
    }

    gServerControlRunning.store(true);
    gServerControlThread = new std::thread(ServerControlThreadMain);
    return true;
}
#endif

} // namespace

extern "C" void svctl_Start(void)
{
    std::lock_guard<std::mutex> guard(gServerControlMutex);
    if (gServerControlRunning.load())
    {
        return;
    }

    if (!StartServerControlLocked())
    {
        fprintf(stderr, "[ServerControlService] Startup skipped or failed.\n");
    }
}

extern "C" void svctl_Stop(void)
{
    std::lock_guard<std::mutex> guard(gServerControlMutex);
    if (!gServerControlRunning.load())
    {
        return;
    }

    gServerControlRunning.store(false);
#if defined(_WIN32)
    CancelIoEx(gServerControlPipe, nullptr);
    CloseServerControlPipe();
#else
    WakeServerControlSocket();
#endif

    if (gServerControlThread != nullptr && gServerControlThread->joinable())
    {
        gServerControlThread->join();
    }

    delete gServerControlThread;
    gServerControlThread = nullptr;

#if !defined(_WIN32)
    if (!gServerControlEndpoint.empty())
    {
        unlink(gServerControlEndpoint.c_str());
    }
    ServerCloseWakeWriteSocket(&gServerControlWakePair);
#endif

    gServerControlEndpoint.clear();
    gServerControlToken.clear();
    ResetScheduledShutdownState();

    fprintf(stderr, "[ServerControlService] Stopped.\n");
}

extern "C" void svctl_RequestImmediateShutdown(void)
{
    ScheduleShutdownWithoutBroadcast(0);
}

extern "C" void svctl_Pump(void)
{
    const int shutdownPhase = gServerControlShutdownPhase.load();
    if (shutdownPhase == kServerControlShutdownIdle || shutdownPhase == kServerControlShutdownReady)
    {
        return;
    }

    const unsigned long shutdownAtTick = gServerControlShutdownAtTick.load();
    if (shutdownPhase == kServerControlShutdownCountdown)
    {
        if (shutdownAtTick == 0)
        {
            return;
        }

        if (TickCount() < shutdownAtTick)
        {
            const unsigned long currentTick = TickCount();
            const long remainingSeconds = shutdownAtTick > currentTick
                ? static_cast<long>((shutdownAtTick - currentTick + 59ul) / 60ul)
                : 0;
            MaybeBroadcastShutdownCountdownReminder(remainingSeconds);
            return;
        }
    }

    gServerControlShutdownPhase.store(kServerControlShutdownSaving);
    fprintf(stderr, "[ServerControlService] Draining active players and saving before shutdown.\n");
    nw_DrainActivePlayersForShutdown();
    fi_SaveServerRuntimeCheckpoint();

    BroadcastShutdownCountdownWarning(0);
    gServerControlShutdownAtTick.store(0);
    gServerControlShutdownDelaySeconds.store(0);
    gServerControlLastCountdownWarningSeconds.store(-1);
    gServerControlShutdownPhase.store(kServerControlShutdownReady);
    sh_RequestGracefulQuit();
}
