#include "CharacterCreationClient.h"
#include "OberinPasswordPolicy.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstring>
#include <mutex>
#include <set>
#include <thread>
#include <utility>
#include <nlohmann/json.hpp>
#ifdef OBERIN_HAVE_LIBCURL
#include <curl/curl.h>
#endif

namespace OberinCharacterCreationClient
{
namespace
{
using json = nlohmann::json;
constexpr size_t kMaxResponseBytes = 64 * 1024;
bool AsciiLetter(unsigned char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}
bool SafeLabel(const std::string& value)
{
    return !value.empty() && value.size() <= 64 &&
        std::all_of(value.begin(), value.end(), [](unsigned char c) {
            return AsciiLetter(c) || c == ' ' || c == '/';
        });
}
bool Loopback(const std::string& host)
{
    if (host == "localhost" || host == "[::1]")
    {
        return true;
    }
    size_t start = 0;
    for (int component = 0; component < 4; ++component)
    {
        const size_t finish = host.find('.', start);
        const std::string part = host.substr(start, finish - start);
        if (part.empty() || part.size() > 3 || (part.size() > 1 && part[0] == '0') ||
            !std::all_of(part.begin(), part.end(), [](unsigned char c) { return c >= '0' && c <= '9'; }))
        {
            return false;
        }
        const int number = std::stoi(part);
        if (number > 255 || (component == 0 && number != 127) ||
            ((component == 3) != (finish == std::string::npos)))
        {
            return false;
        }
        start = finish + 1;
    }
    return true;
}
std::string SafeServerError(const std::string& value)
{
    // Never echo arbitrary responses: a proxy could reflect the password body.
    static const std::set<std::string> allowed = {
        "Character Creator is offline.", "Character name already exists.",
        "Invalid character name.", "Invalid password.", "Invalid email.",
        "Invalid character sex.", "Invalid character class.",
        "Invalid level values for class.", "Invalid number of points used.",
        "Unable to create account directory.", "Unable to hash account password."
    };
    return allowed.count(value) ? value : "The server rejected the request. Check the server configuration.";
}
}

void EraseSecret(std::string& value)
{
    volatile char* bytes = value.empty() ? nullptr : &value[0];
    for (size_t i = 0; i < value.size(); ++i)
    {
        bytes[i] = 0;
    }
    value.clear();
}
Form::~Form()
{
    EraseSecret(password);
    EraseSecret(confirmation);
}

PendingLogin::~PendingLogin() { Clear(); }
void PendingLogin::Stage(const std::string& name, const std::string& password)
{
    Clear();
    name_ = name;
    password_ = password;
}
void PendingLogin::Clear()
{
    name_.clear();
    EraseSecret(password_);
}
bool PendingLogin::Take(char* name, size_t nameCapacity, char* password, size_t passwordCapacity)
{
    if (name_.empty() || password_.empty() || !name || !password ||
        nameCapacity <= name_.size() || passwordCapacity <= password_.size())
    {
        return false;
    }
    std::memcpy(name, name_.c_str(), name_.size() + 1);
    std::memcpy(password, password_.c_str(), password_.size() + 1);
    Clear();
    return true;
}

bool NormalizeEndpoint(const std::string& input, std::string& origin, std::string& error)
{
    origin.clear();
    error = "Use an http:// or https:// server origin, with optional port and no path or credentials.";
    const bool https = input.rfind("https://", 0) == 0;
    if (!https && input.rfind("http://", 0) != 0)
    {
        return false;
    }
    std::string authority = input.substr(https ? 8 : 7);
    if (!authority.empty() && authority.back() == '/')
    {
        authority.pop_back();
    }
    if (authority.empty() || authority.size() > 253 ||
        authority.find_first_of("/@?#%\\") != std::string::npos ||
        std::any_of(authority.begin(), authority.end(), [](unsigned char c) { return c <= 32 || c >= 127; }))
    {
        return false;
    }
    std::string host;
    std::string port;
    if (authority[0] == '[')
    {
        const size_t close = authority.find(']');
        if (close == std::string::npos || close < 3)
        {
            return false;
        }
        host = authority.substr(0, close + 1);
        if (!std::all_of(host.begin() + 1, host.end() - 1, [](unsigned char c) {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F') || c == ':';
        }))
        {
            return false;
        }
        if (close + 1 < authority.size())
        {
            if (authority[close + 1] != ':')
            {
                return false;
            }
            port = authority.substr(close + 2);
            if (port.empty())
            {
                return false;
            }
        }
    }
    else
    {
        const size_t colon = authority.find(':');
        host = authority.substr(0, colon);
        if (colon != std::string::npos)
        {
            port = authority.substr(colon + 1);
            if (port.empty())
            {
                return false;
            }
        }
        if (host.empty() || !std::all_of(host.begin(), host.end(), [](unsigned char c) {
            return AsciiLetter(c) || (c >= '0' && c <= '9') || c == '-' || c == '.';
        }))
        {
            return false;
        }
    }
    if (!port.empty() && (port.size() > 5 ||
        !std::all_of(port.begin(), port.end(), [](unsigned char c) { return c >= '0' && c <= '9'; }) ||
        std::stoi(port) < 1 || std::stoi(port) > 65535))
    {
        return false;
    }
    std::transform(host.begin(), host.end(), host.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (!https && !Loopback(host))
    {
        error = "Remote account creation requires HTTPS. Use your server's HTTPS address or a local tunnel.";
        return false;
    }
    if (!https && host == "localhost")
    {
        host = "127.0.0.1";
    }
    origin = std::string(https ? "https://" : "http://") + host + (port.empty() ? "" : ":" + port);
    error.clear();
    return true;
}

std::string DefaultEndpointForHost(const std::string& host)
{
    std::string inputHost = host;
    if (inputHost == "::1")
    {
        inputHost = "[::1]";
    }
    std::string origin;
    std::string error;
    // Native custom connections retain an optional gameplay port in this field.
    // Validate the authority, then choose the independent account-service port.
    if (!NormalizeEndpoint("https://" + inputHost, origin, error))
    {
        return "";
    }
    inputHost = origin.substr(8);
    if (inputHost[0] == '[')
    {
        inputHost.resize(inputHost.find(']') + 1);
    }
    else
    {
        const auto colon = inputHost.find(':');
        if (colon != std::string::npos)
        {
            inputHost.resize(colon);
        }
    }
    const std::string proposed = Loopback(inputHost)
        ? "http://" + inputHost + ":44779" : "https://" + inputHost;
    return NormalizeEndpoint(proposed, origin, error) ? origin : "";
}

bool ParseResponse(long httpStatus, const std::string& body, std::string& error)
{
    if (httpStatus < 200 || httpStatus >= 300)
    {
        error = "The account service returned HTTP " + std::to_string(httpStatus) + ". Check the address; redirects are not followed.";
        return false;
    }
    if (body.size() > kMaxResponseBytes)
    {
        error = "The account service response is too large.";
        return false;
    }
    const json document = json::parse(body, nullptr, false);
    if (!document.is_object() || !document.contains("status") || !document["status"].is_string())
    {
        error = "The account service returned an invalid response.";
        return false;
    }
    const std::string status = document["status"].get<std::string>();
    if (status == "OK")
    {
        error.clear();
        return true;
    }
    error = status == "Error" && document.contains("error") && document["error"].is_string()
        ? SafeServerError(document["error"].get<std::string>())
        : "The account service returned an unexpected response.";
    return false;
}

bool ParseOptions(const std::string& body, Options& options, std::string& error)
{
    options = {};
    if (!ParseResponse(200, body, error))
    {
        return false;
    }
    error = "The server's character options are incompatible. Check client and server versions.";
    try
    {
        const json document = json::parse(body);
        Options parsed;
        const auto& budget = document.at("skillPointBudget");
        if (!budget.is_number_integer() || budget < 1 || budget > 100)
        {
            return false;
        }
        parsed.skillPointBudget = budget.get<int>();
        if (!document.at("sexes").is_array() || !document.at("classes").is_array())
        {
            return false;
        }
        std::set<std::string> unique;
        for (const auto& value : document.at("sexes"))
        {
            const std::string name = value.get<std::string>();
            if (!SafeLabel(name) || !unique.insert(name).second)
            {
                return false;
            }
            parsed.sexes.push_back(name);
        }
        unique.clear();
        for (const auto& value : document.at("classes"))
        {
            ClassOption selected;
            selected.name = value.at("name").get<std::string>();
            if (!SafeLabel(selected.name) || !unique.insert(selected.name).second || !value.at("skills").is_array())
            {
                return false;
            }
            std::set<std::string> skillNames;
            int capacity = 0;
            for (const auto& skill : value.at("skills"))
            {
                const auto& maximum = skill.at("maxLevel");
                if (!maximum.is_number_integer() || maximum < 1 || maximum > 4)
                {
                    return false;
                }
                SkillOption option{skill.at("name").get<std::string>(), skill.at("maxLevel").get<int>(), skill.at("levelImpacting").get<bool>()};
                if (!SafeLabel(option.name) || !skillNames.insert(option.name).second || option.maxLevel < 1 || option.maxLevel > 4)
                {
                    return false;
                }
                capacity += option.maxLevel - 1;
                selected.skills.push_back(std::move(option));
            }
            if (selected.skills.empty() || selected.skills.size() > 64 || capacity < parsed.skillPointBudget)
            {
                return false;
            }
            parsed.classes.push_back(std::move(selected));
        }
        if (parsed.sexes.empty() || parsed.sexes.size() > 8 || parsed.classes.empty() || parsed.classes.size() > 16)
        {
            return false;
        }
        options = std::move(parsed);
        error.clear();
        return true;
    }
    catch (const json::exception&)
    {
        return false;
    }
}

std::vector<int> RecommendedLevels(const Options& options, size_t classIndex)
{
    if (classIndex >= options.classes.size())
    {
        return {};
    }
    const auto& skills = options.classes[classIndex].skills;
    std::vector<int> levels(skills.size(), 1);
    int remaining = options.skillPointBudget;
    for (bool classSkills : {true, false})
    {
        for (size_t i = 0; i < skills.size(); ++i)
        {
            if (skills[i].levelImpacting == classSkills)
            {
                const int points = std::min(remaining, skills[i].maxLevel - 1);
                levels[i] += points;
                remaining -= points;
            }
        }
    }
    return levels;
}

std::string ValidateIdentity(const Form& form)
{
    if (form.name.size() < 3 || form.name.size() > 14 || !std::all_of(form.name.begin(), form.name.end(), AsciiLetter))
    {
        return "Use 3 to 14 letters for the character name.";
    }
    if (form.password.size() < kOberinPasswordMinLength || form.password.size() > kOberinPasswordMaxLength ||
        std::any_of(form.password.begin(), form.password.end(), [](unsigned char c) { return c < 32 || c == 127; }))
    {
        return "Use a password of 5 to 20 UTF-8 bytes, without control characters.";
    }
    if (form.password != form.confirmation)
    {
        return "The passwords do not match.";
    }
    const size_t at = form.email.find('@');
    if (at == std::string::npos || at == 0 || at + 1 == form.email.size() ||
        std::any_of(form.email.begin(), form.email.end(), [](unsigned char c) { return std::isspace(c) || c < 32 || c == 127; }))
    {
        return "Enter an email address without spaces.";
    }
    return {};
}

std::string ValidateForm(const Options& options, const Form& form)
{
    std::string error = ValidateIdentity(form);
    if (!error.empty())
    {
        return error;
    }
    if (form.classIndex >= options.classes.size() || form.sexIndex >= options.sexes.size())
    {
        return "Choose a class and appearance.";
    }
    const auto& skills = options.classes[form.classIndex].skills;
    if (form.levels.size() != skills.size())
    {
        return "Choose the starting skills again.";
    }
    int used = 0;
    for (size_t i = 0; i < skills.size(); ++i)
    {
        if (form.levels[i] < 1 || form.levels[i] > skills[i].maxLevel)
        {
            return "A starting skill exceeds the server's limit.";
        }
        used += form.levels[i] - 1;
    }
    return used == options.skillPointBudget ? "" : "Allocate all starting skill points before creating your character.";
}

bool BuildPayload(const Options& options, const Form& form, std::string& payload, std::string& error)
{
    EraseSecret(payload);
    error = ValidateForm(options, form);
    if (!error.empty())
    {
        return false;
    }
    json skills = json::object();
    const auto& selected = options.classes[form.classIndex];
    for (size_t i = 0; i < selected.skills.size(); ++i)
    {
        skills[selected.skills[i].name] = form.levels[i];
    }
    json document = {{"characterName", form.name}, {"email", form.email}, {"password", form.password},
        {"characterClass", selected.name}, {"characterSex", options.sexes[form.sexIndex]}, {"skillSheet", skills}};
    payload = document.dump();
    EraseSecret(document["password"].get_ref<std::string&>());
    return true;
}

struct Request::Impl
{
    std::thread worker;
    std::atomic<bool> canceled{false};
    std::atomic<bool> finished{false};
    std::uint64_t generation = 0;
    Response response;
};
Request::Request() : impl_(new Impl) {}
Request::~Request()
{
    Cancel();
    if (impl_->worker.joinable())
    {
        impl_->worker.join();
    }
}
bool Request::Available()
{
#ifdef OBERIN_HAVE_LIBCURL
    return true;
#else
    return false;
#endif
}
bool Request::Busy() const { return impl_->worker.joinable(); }
void Request::Cancel()
{
    impl_->canceled.store(true);
    ++impl_->generation;
}
bool Request::Poll(Response& response)
{
    if (!Busy() || !impl_->finished.load(std::memory_order_acquire))
    {
        return false;
    }
    impl_->worker.join();
    if (impl_->canceled.load() || impl_->response.generation != impl_->generation)
    {
        impl_->response = {};
        return false;
    }
    response = std::move(impl_->response);
    return true;
}

#ifdef OBERIN_HAVE_LIBCURL
namespace
{
size_t CaptureResponse(char* data, size_t size, size_t count, void* context)
{
    auto& body = *static_cast<std::string*>(context);
    if (count > kMaxResponseBytes || size > kMaxResponseBytes || (size && count > (kMaxResponseBytes - body.size()) / size))
    {
        return 0;
    }
    body.append(data, size * count);
    return size * count;
}
int CheckCanceled(void* context, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    return static_cast<std::atomic<bool>*>(context)->load() ? 1 : 0;
}
}
#endif

bool Request::Start(Operation operation, const std::string& endpoint, std::string payload)
{
    if (Busy() || !Available())
    {
        EraseSecret(payload);
        return false;
    }
    std::string origin;
    std::string error;
    if (!NormalizeEndpoint(endpoint, origin, error))
    {
        EraseSecret(payload);
        return false;
    }
#ifdef OBERIN_HAVE_LIBCURL
    static std::once_flag initialization;
    static CURLcode initializationResult = CURLE_FAILED_INIT;
    std::call_once(initialization, [] { initializationResult = curl_global_init(CURL_GLOBAL_DEFAULT); });
    if (initializationResult != CURLE_OK)
    {
        EraseSecret(payload);
        return false;
    }
    impl_->canceled.store(false);
    impl_->finished.store(false);
    const auto generation = ++impl_->generation;
    Impl* state = impl_.get();
    state->worker = std::thread([state, operation, origin, generation, payload = std::move(payload)]() mutable {
        Response result;
        result.operation = operation;
        result.generation = generation;
        CURL* curl = curl_easy_init();
        std::string body;
        if (curl)
        {
            const std::string url = origin + (operation == Operation::Create ? "/create" : "/character-creator/options");
            curl_slist* headers = curl_slist_append(nullptr, "Content-Type: application/json");
            headers = curl_slist_append(headers, "Expect:");
            curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
            curl_easy_setopt(curl, CURLOPT_PROXY, "");
            curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
            curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 4000L);
            curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 12000L);
            curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CaptureResponse);
            curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
            curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
            curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, CheckCanceled);
            curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &state->canceled);
            if (operation == Operation::Create)
            {
                curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PUT");
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload.data());
                curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(payload.size()));
            }
            const CURLcode code = curl_easy_perform(curl);
            long status = 0;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
            result.success = code == CURLE_OK && ParseResponse(status, body, result.error);
            if (code != CURLE_OK)
            {
                result.error = "Unable to reach the account service securely. Check the address and server, then try again.";
            }
            if (operation == Operation::Options && result.success)
            {
                result.success = ParseOptions(body, result.options, result.error);
            }
            // An interrupted or malformed create response cannot prove rollback.
            result.outcomeUncertain = operation == Operation::Create && !result.success &&
                (code != CURLE_OK || status < 200 || status >= 300 ||
                 result.error == "The account service returned an invalid response." ||
                 result.error == "The account service returned an unexpected response.");
            curl_slist_free_all(headers);
            curl_easy_cleanup(curl);
        }
        else
        {
            result.error = "Unable to initialize the account connection.";
        }
        EraseSecret(payload);
        EraseSecret(body);
        state->response = std::move(result);
        state->finished.store(true, std::memory_order_release);
    });
    return true;
#else
    (void)operation;
    EraseSecret(payload);
    return false;
#endif
}
}
