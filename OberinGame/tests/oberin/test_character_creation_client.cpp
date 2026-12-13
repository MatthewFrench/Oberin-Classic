#include <catch2/catch_test_macros.hpp>
#include "CharacterCreationClient.h"
#include <nlohmann/json.hpp>
#include <atomic>
#include <chrono>
#include <thread>

#ifdef OBERIN_HAVE_LIBCURL
#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#endif

namespace client = OberinCharacterCreationClient;
namespace
{
// Explicit synthetic metadata fixture; core/HTTP tests cover the production tables.
const std::string kOptions = R"({"status":"OK","skillPointBudget":3,"sexes":["Male","Female"],"classes":[{"name":"Fighter","skills":[{"name":"Melee","maxLevel":4,"levelImpacting":true},{"name":"Hiding","maxLevel":1,"levelImpacting":false}]},{"name":"Cleric","skills":[{"name":"Margery/Cleric","maxLevel":4,"levelImpacting":true}]}]})";

client::Options Options()
{
    client::Options options;
    std::string error;
    REQUIRE(client::ParseOptions(kOptions, options, error));
    return options;
}
client::Form Form()
{
    client::Form form;
    form.name = "Aldor";
    form.email = "aldor@example.invalid";
    form.password = "test-secret";
    form.confirmation = form.password;
    form.levels = {4, 1};
    return form;
}
}

TEST_CASE("Creator endpoints reject unsafe routes and pin loopback", "[oberin][character-creation][client]")
{
    std::string origin;
    std::string error;
    REQUIRE(client::NormalizeEndpoint("http://localhost:44779/", origin, error));
    CHECK(origin == "http://127.0.0.1:44779");
    CHECK(client::NormalizeEndpoint("http://127.2.3.4:44779", origin, error));
    CHECK(client::NormalizeEndpoint("http://[::1]:44779", origin, error));
    CHECK(client::NormalizeEndpoint("https://server.example:8443", origin, error));
    for (const char* input : {"http://server.example", "http://127.evil.example", "http://2130706433",
        "http://127.01.0.1", "http://0x7f000001", "https://user:pass@server.example", "https://server.example/path",
        "https://server.example?x", "https://server.example#x", "https://server.example\\other", "https://server.example:",
        "https://server.example:65536", "https://server.example:0", "https://server.example:abc", "https://server.example\n"})
    {
        CHECK_FALSE(client::NormalizeEndpoint(input, origin, error));
        CHECK(origin.empty());
        CHECK_FALSE(error.empty());
    }
    CHECK(client::DefaultEndpointForHost("localhost") == "http://127.0.0.1:44779");
    CHECK(client::DefaultEndpointForHost("127.0.0.1:44776") == "http://127.0.0.1:44779");
    CHECK(client::DefaultEndpointForHost("LOCALHOST:44776") == "http://127.0.0.1:44779");
    CHECK(client::DefaultEndpointForHost("[::1]:44776") == "http://[::1]:44779");
    CHECK(client::DefaultEndpointForHost("server.example") == "https://server.example");
    CHECK(client::DefaultEndpointForHost("server.example:44776") == "https://server.example");
    CHECK(client::DefaultEndpointForHost("").empty());
}

TEST_CASE("Created credentials transfer exactly once and cancellation clears the handoff", "[oberin][character-creation][client]")
{
    client::PendingLogin login;
    char name[32] = {};
    char password[32] = {};
    CHECK_FALSE(login.Take(name, sizeof(name), password, sizeof(password)));
    login.Stage("Elowen", "caf\xc3\xa9" "123");
    CHECK_FALSE(login.Take(name, 2, password, sizeof(password)));
    REQUIRE(login.Take(name, sizeof(name), password, sizeof(password)));
    CHECK(std::string(name) == "Elowen");
    CHECK(std::string(password) == "caf\xc3\xa9" "123");
    CHECK_FALSE(login.Take(name, sizeof(name), password, sizeof(password)));
    login.Stage("Elowen", "disposable");
    login.Clear();
    CHECK_FALSE(login.Take(name, sizeof(name), password, sizeof(password)));
    login.Stage("Original", "original-test");
    login.Stage("Replacement", "replacement-test");
    REQUIRE(login.Take(name, sizeof(name), password, sizeof(password)));
    CHECK(std::string(name) == "Replacement");
    CHECK(std::string(password) == "replacement-test");
    CHECK_FALSE(login.Take(name, sizeof(name), password, sizeof(password)));
}

TEST_CASE("Creator responses require application success and redact untrusted errors", "[oberin][character-creation][client]")
{
    std::string error;
    CHECK(client::ParseResponse(200, R"({"status":"OK"})", error));
    CHECK_FALSE(client::ParseResponse(200, R"({"status":"Error","error":"Character name already exists."})", error));
    CHECK(error == "Character name already exists.");
    CHECK_FALSE(client::ParseResponse(200, R"({"status":"Error","error":"echoed-test-password"})", error));
    CHECK(error.find("echoed-test-password") == std::string::npos);
    CHECK_FALSE(client::ParseResponse(302, R"({"status":"OK"})", error));
    CHECK_FALSE(client::ParseResponse(200, "<html>echoed-test-password</html>", error));
    CHECK(error.find("echoed-test-password") == std::string::npos);
    CHECK_FALSE(client::ParseResponse(200, R"({"status":true})", error));
    CHECK_FALSE(client::ParseResponse(200, R"({"status":"unknown"})", error));
    CHECK_FALSE(client::ParseResponse(200, std::string(65537, 'x'), error));
}

TEST_CASE("Creator metadata bounds and exact server skill names are respected", "[oberin][character-creation][client]")
{
    const auto options = Options();
    CHECK(options.classes.size() == 2);
    CHECK(options.classes[1].skills[0].name == "Margery/Cleric");
    CHECK(client::RecommendedLevels(options, 0) == std::vector<int>{4, 1});
    CHECK(client::RecommendedLevels(options, 1) == std::vector<int>{4});
    CHECK(client::RecommendedLevels(options, 99).empty());
    auto document = nlohmann::json::parse(kOptions);
    client::Options rejected;
    std::string error;
    document["classes"][0]["skills"][0]["maxLevel"] = 5;
    CHECK_FALSE(client::ParseOptions(document.dump(), rejected, error));
    CHECK(rejected.classes.empty());
    document = nlohmann::json::parse(kOptions);
    document["classes"][0]["skills"][0]["maxLevel"] = 3.5;
    CHECK_FALSE(client::ParseOptions(document.dump(), rejected, error));
    document = nlohmann::json::parse(kOptions);
    document["classes"][0]["skills"].push_back(document["classes"][0]["skills"][0]);
    CHECK_FALSE(client::ParseOptions(document.dump(), rejected, error));
    document = nlohmann::json::parse(kOptions);
    document["skillPointBudget"] = 1000;
    CHECK_FALSE(client::ParseOptions(document.dump(), rejected, error));
    document["skillPointBudget"] = 4294967299ULL;
    CHECK_FALSE(client::ParseOptions(document.dump(), rejected, error));
    document = nlohmann::json::parse(kOptions);
    document["classes"][0]["skills"][0]["maxLevel"] = 4294967300ULL;
    CHECK_FALSE(client::ParseOptions(document.dump(), rejected, error));
    document = nlohmann::json::parse(kOptions);
    document["classes"][0]["name"] = "Bad\nLabel";
    CHECK_FALSE(client::ParseOptions(document.dump(), rejected, error));
}

TEST_CASE("Creator validates identity and allocation before serializing", "[oberin][character-creation][client]")
{
    const auto options = Options();
    auto form = Form();
    std::string payload;
    std::string error;
    REQUIRE(client::BuildPayload(options, form, payload, error));
    const auto document = nlohmann::json::parse(payload);
    CHECK(document["characterName"] == "Aldor");
    CHECK(document["characterSex"] == "Male");
    CHECK(document["characterClass"] == "Fighter");
    CHECK(document["skillSheet"] == nlohmann::json{{"Melee", 4}, {"Hiding", 1}});
    CHECK_FALSE(document.contains("confirmation"));
    form.password = std::string("caf\xc3\xa9") + std::string(15, 'x');
    form.confirmation = form.password;
    REQUIRE(form.password.size() == 20);
    REQUIRE(client::BuildPayload(options, form, payload, error));
    CHECK(nlohmann::json::parse(payload)["password"] == form.password);
    form.password += "x";
    form.confirmation = form.password;
    CHECK_FALSE(client::BuildPayload(options, form, payload, error));
    form.password = "test-secret";
    form.confirmation = form.password;
    form.confirmation = "different";
    CHECK_FALSE(client::BuildPayload(options, form, payload, error));
    CHECK(payload.empty());
    form.confirmation = form.password;
    form.name = "Ab";
    CHECK_FALSE(client::ValidateIdentity(form).empty());
    form.name = "Aldor1";
    CHECK_FALSE(client::ValidateIdentity(form).empty());
    form.name = "Aldor";
    form.password = std::string(21, 'x');
    form.confirmation = form.password;
    CHECK_FALSE(client::ValidateIdentity(form).empty());
    form.password = "abc\ndef";
    form.confirmation = form.password;
    CHECK_FALSE(client::ValidateIdentity(form).empty());
    form.password = "abcde";
    form.confirmation = form.password;
    form.email = "a b@example.invalid";
    CHECK_FALSE(client::ValidateIdentity(form).empty());
    form.email = "aldor@example.invalid";
    form.levels = {3, 2};
    CHECK_FALSE(client::ValidateForm(options, form).empty());
    form.levels = {3, 1};
    CHECK_FALSE(client::ValidateForm(options, form).empty());
    form.classIndex = 1;
    form.sexIndex = 1;
    form.levels = {4};
    REQUIRE(client::BuildPayload(options, form, payload, error));
    CHECK(nlohmann::json::parse(payload)["skillSheet"].contains("Margery/Cleric"));
    CHECK(nlohmann::json::parse(payload)["characterSex"] == "Female");
    client::EraseSecret(payload);
    CHECK(payload.empty());
}

#ifdef OBERIN_HAVE_LIBCURL
namespace
{
#if defined(_WIN32)
using Socket = SOCKET;
constexpr Socket kInvalidSocket = INVALID_SOCKET;
void CloseSocket(Socket socket) { closesocket(socket); }
#else
using Socket = int;
constexpr Socket kInvalidSocket = -1;
void CloseSocket(Socket socket) { close(socket); }
#endif

// One loopback HTTP peer exercising the production curl transport; no game state.
class HttpPeer
{
public:
    HttpPeer(std::string body, bool stall = false, int status = 200)
    {
#if defined(_WIN32)
        WSADATA data{};
        REQUIRE(WSAStartup(MAKEWORD(2, 2), &data) == 0);
#endif
        listener_ = socket(AF_INET, SOCK_STREAM, 0);
        REQUIRE(listener_ != kInvalidSocket);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        REQUIRE(bind(listener_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
#if defined(_WIN32)
        int length = sizeof(address);
#else
        socklen_t length = sizeof(address);
#endif
        REQUIRE(getsockname(listener_, reinterpret_cast<sockaddr*>(&address), &length) == 0);
        port_ = ntohs(address.sin_port);
        REQUIRE(listen(listener_, 1) == 0);
        worker_ = std::thread([this, body = std::move(body), stall, status] {
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
            while (!stop_.load() && std::chrono::steady_clock::now() < deadline)
            {
                fd_set set;
                FD_ZERO(&set);
                FD_SET(listener_, &set);
                timeval delay{0, 10000};
                if (select(static_cast<int>(listener_ + 1), &set, nullptr, nullptr, &delay) > 0)
                {
                    break;
                }
            }
            if (stop_.load() || std::chrono::steady_clock::now() >= deadline)
            {
                return;
            }
            Socket connection = accept(listener_, nullptr, nullptr);
            if (connection == kInvalidSocket)
            {
                return;
            }
            accepted_.store(true);
            if (!stall)
            {
                // curl sends headers/body immediately; consume until the request is complete.
                while (std::chrono::steady_clock::now() < deadline && !stop_.load())
                {
                    fd_set set;
                    FD_ZERO(&set);
                    FD_SET(connection, &set);
                    timeval delay{0, 10000};
                    if (select(static_cast<int>(connection + 1), &set, nullptr, nullptr, &delay) <= 0)
                    {
                        continue;
                    }
                    char buffer[4096];
                    const int bytes = static_cast<int>(recv(connection, buffer, sizeof(buffer), 0));
                    if (bytes <= 0)
                    {
                        break;
                    }
                    received_.append(buffer, static_cast<size_t>(bytes));
                    const size_t end = received_.find("\r\n\r\n");
                    if (end != std::string::npos)
                    {
                        const size_t header = received_.find("Content-Length: ");
                        const size_t bodySize = header == std::string::npos ? 0 : std::stoul(received_.substr(header + 16));
                        if (received_.size() >= end + 4 + bodySize)
                        {
                            break;
                        }
                    }
                }
                const std::string response = "HTTP/1.1 " + std::to_string(status) + " Test\r\nContent-Length: " +
                    std::to_string(body.size()) + "\r\nLocation: http://127.0.0.1:1/credential-trap\r\nConnection: close\r\n\r\n" + body;
                size_t offset = 0;
                while (offset < response.size())
                {
                    const int sent = static_cast<int>(send(connection, response.data() + offset, static_cast<int>(response.size() - offset), 0));
                    if (sent <= 0)
                    {
                        break;
                    }
                    offset += static_cast<size_t>(sent);
                }
            }
            else
            {
                while (!stop_.load() && std::chrono::steady_clock::now() < deadline)
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
            }
            CloseSocket(connection);
        });
    }
    ~HttpPeer()
    {
        stop_.store(true);
        if (worker_.joinable())
        {
            worker_.join();
        }
        CloseSocket(listener_);
#if defined(_WIN32)
        WSACleanup();
#endif
    }
    std::string Endpoint() const { return "http://127.0.0.1:" + std::to_string(port_); }
    bool Accepted() const { return accepted_.load(); }
    std::string Received()
    {
        worker_.join();
        return received_;
    }
private:
    Socket listener_ = kInvalidSocket;
    unsigned port_ = 0;
    std::atomic<bool> stop_{false};
    std::atomic<bool> accepted_{false};
    std::thread worker_;
    std::string received_;
};

bool Await(client::Request& request, client::Response& response)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(4);
    while (std::chrono::steady_clock::now() < deadline)
    {
        if (request.Poll(response))
        {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}
}

TEST_CASE("Native creator uses production HTTP transport and does not follow redirects", "[oberin][character-creation][client][http]")
{
    client::Request request;
    client::Response response;
    {
        HttpPeer peer(kOptions);
        REQUIRE(request.Start(client::Operation::Options, peer.Endpoint()));
        CHECK_FALSE(request.Start(client::Operation::Options, peer.Endpoint()));
        REQUIRE(Await(request, response));
        CHECK(response.success);
        CHECK(response.options.classes.size() == 2);
        CHECK(peer.Received().rfind("GET /character-creator/options HTTP/", 0) == 0);
    }
    {
        HttpPeer peer(R"({"status":"OK"})");
        std::string payload;
        std::string error;
        REQUIRE(client::BuildPayload(Options(), Form(), payload, error));
        REQUIRE(request.Start(client::Operation::Create, peer.Endpoint(), std::move(payload)));
        REQUIRE(Await(request, response));
        CHECK(response.success);
        CHECK_FALSE(response.outcomeUncertain);
        const std::string received = peer.Received();
        CHECK(received.rfind("PUT /create HTTP/", 0) == 0);
        CHECK(received.find("\"skillSheet\"") != std::string::npos);
    }
    {
        HttpPeer peer(R"({"status":"OK"})", false, 302);
        REQUIRE(request.Start(client::Operation::Create, peer.Endpoint(), "{}"));
        REQUIRE(Await(request, response));
        CHECK_FALSE(response.success);
        CHECK(response.outcomeUncertain);
        CHECK(response.error.find("302") != std::string::npos);
    }
}

TEST_CASE("Cancel is nonblocking and suppresses stale results before reopening", "[oberin][character-creation][client][http]")
{
    client::Request request;
    client::Response response;
    {
        HttpPeer peer("", true);
        REQUIRE(request.Start(client::Operation::Create, peer.Endpoint(), "{}"));
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (!peer.Accepted() && std::chrono::steady_clock::now() < deadline)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        REQUIRE(peer.Accepted());
        const auto before = std::chrono::steady_clock::now();
        request.Cancel();
        CHECK(std::chrono::steady_clock::now() - before < std::chrono::milliseconds(50));
        CHECK_FALSE(request.Start(client::Operation::Options, peer.Endpoint()));
        while (request.Busy() && std::chrono::steady_clock::now() < deadline)
        {
            CHECK_FALSE(request.Poll(response));
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK_FALSE(request.Busy());
    }
    HttpPeer reopened(kOptions);
    REQUIRE(request.Start(client::Operation::Options, reopened.Endpoint()));
    REQUIRE(Await(request, response));
    CHECK(response.success);
    CHECK(response.operation == client::Operation::Options);
}
#endif
