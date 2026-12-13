#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "SelectedServerConnectionInfo.h"
#include "SelectedServerState.h"

namespace
{

SelectedServerState gSelectedServerState = { 0, "", "" };

void SetEnvironmentValue(const char *key, const char *value)
{
#if defined(_WIN32)
    _putenv_s(key, value);
#else
    setenv(key, value, 1);
#endif
}

void UnsetEnvironmentValue(const char *key)
{
#if defined(_WIN32)
    _putenv_s(key, "");
#else
    unsetenv(key);
#endif
}

void ClearEnvironmentOverrides()
{
    UnsetEnvironmentValue("OBERIN_SERVER_TCP_PORT");
}


} // namespace

extern "C" void ss_GetSelectedServerState(SelectedServerState *outState)
{
    if (outState != nullptr)
    {
        *outState = gSelectedServerState;
    }
}

extern "C" TBoolean sdbsvc_ResolveNativeServerId(const char *serverId,
                                                 char *destination,
                                                 size_t destinationSize,
                                                 UInt16 *resolvedTcpPort)
{
    if (serverId == nullptr)
    {
        return false;
    }

    if (std::strcmp(serverId, "development-2") == 0)
    {
        if (destination != nullptr && destinationSize > 0)
        {
            std::snprintf(destination, destinationSize, "%s", "localhost");
        }
        if (resolvedTcpPort != nullptr)
        {
            *resolvedTcpPort = 44777;
        }
        return true;
    }

    if (std::strcmp(serverId, "development") != 0)
    {
        return false;
    }

    if (destination != nullptr && destinationSize > 0)
    {
        std::snprintf(destination, destinationSize, "%s", "dev.oberin.example");
    }
    if (resolvedTcpPort != nullptr)
    {
        *resolvedTcpPort = 45678;
    }
    return true;
}


TEST_CASE("Selected server connection info uses explicit Oberin defaults", "[unit][selected-server][connection-info]")
{
    ClearEnvironmentOverrides();

    OberinServerTransportConfig serverTransportConfig = {};
    obconn_ReadServerTransportConfig(&serverTransportConfig);

    CHECK(serverTransportConfig.tcpPort == OBERIN_DEFAULT_SERVER_TCP_PORT);
}

TEST_CASE("Selected server connection info honors the exact native TCP listener override", "[unit][selected-server][connection-info]")
{
    SetEnvironmentValue("OBERIN_SERVER_TCP_PORT", "41000");

    OberinServerTransportConfig serverTransportConfig = {};
    obconn_ReadServerTransportConfig(&serverTransportConfig);

    CHECK(serverTransportConfig.tcpPort == 41000);

    ClearEnvironmentOverrides();
}

TEST_CASE("Selected server connection info resolves named selections to exact native targets", "[unit][selected-server][connection-info]")
{
    gSelectedServerState = { 0, "development", "" };

    SelectedServerConnectionInfo connectionInfo = {};
    REQUIRE(obconn_ResolveCurrentSelectedServerConnectionInfo(&connectionInfo) == true);

    CHECK(std::string(connectionInfo.selectedServerId) == "development");
    CHECK(std::string(connectionInfo.openPlayAddress) == "dev.oberin.example");
    CHECK(connectionInfo.openPlayPort == 45678);
    CHECK(std::string(connectionInfo.resolvedTcpHost) == "dev.oberin.example");
    CHECK(connectionInfo.resolvedTcpPort == 45678);
}

TEST_CASE("Selected server connection info resolves named loopback servers to native TCP targets", "[unit][selected-server][connection-info]")
{
    gSelectedServerState = { 0, "development-2", "" };

    SelectedServerConnectionInfo connectionInfo = {};
    REQUIRE(obconn_ResolveCurrentSelectedServerConnectionInfo(&connectionInfo) == true);

    CHECK(std::string(connectionInfo.selectedServerId) == "development-2");
    CHECK(std::string(connectionInfo.openPlayAddress) == "localhost");
    CHECK(connectionInfo.openPlayPort == 44777);
    CHECK(std::string(connectionInfo.resolvedTcpHost) == "localhost");
    CHECK(connectionInfo.resolvedTcpPort == 44777);
}

TEST_CASE("Selected server connection info keeps explicit custom native ports", "[unit][selected-server][connection-info]")
{
    gSelectedServerState = { 1, "", "backend.example.com:54382" };

    SelectedServerConnectionInfo connectionInfo = {};
    REQUIRE(obconn_ResolveCurrentSelectedServerConnectionInfo(&connectionInfo) == true);

    CHECK(std::string(connectionInfo.openPlayAddress) == "backend.example.com:54382");
    CHECK(connectionInfo.openPlayPort == 54382);
    CHECK(connectionInfo.resolvedTcpPort == 54382);
}

TEST_CASE("Selected server connection info defaults custom native ports explicitly", "[unit][selected-server][connection-info]")
{
    gSelectedServerState = { 1, "", "backend.example.com" };

    SelectedServerConnectionInfo connectionInfo = {};
    REQUIRE(obconn_ResolveCurrentSelectedServerConnectionInfo(&connectionInfo) == true);

    CHECK(std::string(connectionInfo.openPlayAddress) == "backend.example.com");
    CHECK(connectionInfo.openPlayPort == OBERIN_DEFAULT_SERVER_TCP_PORT);
    CHECK(connectionInfo.resolvedTcpPort == OBERIN_DEFAULT_SERVER_TCP_PORT);
}


TEST_CASE("Local Server resolves without a directory and Other never falls back to it",
          "[unit][selected-server][connection-info]")
{
    SelectedServerConnectionInfo connection{};
    gSelectedServerState = {};
    REQUIRE(obconn_ResolveCurrentSelectedServerConnectionInfo(&connection));
    CHECK(std::string(connection.openPlayAddress) == "127.0.0.1");
    CHECK(std::string(connection.resolvedTcpHost) == "127.0.0.1");
    CHECK(connection.resolvedTcpPort == 44777);
    CHECK(connection.openPlayPort == 44777);

    gSelectedServerState = {1, "", ""};
    CHECK_FALSE(obconn_ResolveCurrentSelectedServerConnectionInfo(&connection));
    CHECK(connection.openPlayAddress[0] == 0);
    gSelectedServerState = {0, "missing", ""};
    CHECK_FALSE(obconn_ResolveCurrentSelectedServerConnectionInfo(&connection));
    CHECK(connection.openPlayAddress[0] == 0);
    gSelectedServerState = {1, "", "127.0.0.1:45777"};
    REQUIRE(obconn_ResolveCurrentSelectedServerConnectionInfo(&connection));
    CHECK(connection.openPlayPort == 45777);
}
