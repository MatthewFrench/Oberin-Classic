// Native bootstrap directory consumer for stable `server:<id>` resolution.
//
// The implementation deliberately stays small and runtime-owned:
// - optional libcurl live fetch when available
// - writable cache file under Oberin Cache/
// - cached last-known-good data is the only non-live production fallback

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>
#include <string>
#include <vector>

#include "ServerDirectoryBootstrapService.h"
#include "RuntimePaths.h"
#include "ServerRuntimeLocalSupport.h"

#ifdef end
#pragma push_macro("end")
#undef end
#define OBERIN_RESTORE_MACRO_end 1
#endif

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wtautological-constant-out-of-range-compare"
#endif
#include <nlohmann/json.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#ifdef OBERIN_RESTORE_MACRO_end
#pragma pop_macro("end")
#undef OBERIN_RESTORE_MACRO_end
#endif

#ifdef OBERIN_HAVE_LIBCURL
#include <curl/curl.h>
#endif


namespace
{

using json = nlohmann::json;

constexpr const char* kServerDirectoryCachePath = "Oberin Cache/Server Directory Cache.json";
constexpr long kOnlineFreshnessWindowMs = 30000L;
// Independent native installations connect directly unless their operator opts
// into a directory through OBERIN_SERVER_DIRECTORY_URL or an override file.
constexpr const char* kDefaultNativeBootstrapDirectoryUrl = "";

struct BootstrapServerRecord
{
    std::string id;
    std::string label;
    std::string regionLabel;
    std::string tcpHost;
    UInt16 tcpPort = 0;
};

std::mutex gBootstrapDirectoryMutex;
std::vector<BootstrapServerRecord> gBootstrapServerRecords;
std::time_t gLastSuccessfulLiveFetchAt = 0;
bool gBootstrapDirectoryLoaded = false;
int gBootstrapDirectoryVersion = 0;

std::string TrimAsciiWhitespace(const std::string& text)
{
    const std::string whitespace = " \t\r\n";
    const std::size_t start = text.find_first_not_of(whitespace);
    if (start == std::string::npos)
    {
        return std::string();
    }

    const std::size_t finish = text.find_last_not_of(whitespace);
    return text.substr(start, finish - start + 1);
}

std::string ReadEnvironmentString(const char* key)
{
    const char* rawValue = getenv(key);
    return rawValue == nullptr ? std::string() : TrimAsciiWhitespace(rawValue);
}


bool ReadTextFile(const char* requestedPath, std::string& destination)
{
    destination.clear();

    FILE* stream = rp_FOpen(requestedPath, "r", __func__);
    if (stream == nullptr)
    {
        return false;
    }

    char buffer[4096];
    while (true)
    {
        const std::size_t bytesRead = fread(buffer, 1, sizeof(buffer), stream);
        if (bytesRead > 0)
        {
            destination.append(buffer, bytesRead);
        }
        if (bytesRead < sizeof(buffer))
        {
            break;
        }
    }

    fclose(stream);
    return !destination.empty();
}

bool ReadPlainFilesystemFile(const std::string& path, std::string& destination)
{
    destination.clear();
    if (path.empty())
    {
        return false;
    }

    FILE* stream = std::fopen(path.c_str(), "r");
    if (stream == nullptr)
    {
        return false;
    }

    char buffer[4096];
    while (true)
    {
        const std::size_t bytesRead = fread(buffer, 1, sizeof(buffer), stream);
        if (bytesRead > 0)
        {
            destination.append(buffer, bytesRead);
        }
        if (bytesRead < sizeof(buffer))
        {
            break;
        }
    }

    fclose(stream);
    return !destination.empty();
}

bool WriteTextFile(const char* requestedPath, const std::string& content)
{
    FILE* stream = rp_FOpen(requestedPath, "w", __func__);
    if (stream == nullptr)
    {
        return false;
    }

    const bool wroteAll = fwrite(content.data(), 1, content.size(), stream) == content.size();
    fclose(stream);
    return wroteAll;
}

#ifdef OBERIN_HAVE_LIBCURL
size_t AppendCurlResponse(char* ptr, size_t size, size_t nmemb, void* userdata)
{
    if (ptr == nullptr || userdata == nullptr)
    {
        return 0;
    }

    const std::size_t totalSize = size * nmemb;
    static_cast<std::string*>(userdata)->append(ptr, totalSize);
    return totalSize;
}
#endif

bool FetchServerDirectoryText(std::string& destination)
{
    destination.clear();

    const std::string overridePath = ReadEnvironmentString("OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH");
    if (!overridePath.empty())
    {
        return ReadPlainFilesystemFile(overridePath, destination);
    }

#ifdef OBERIN_HAVE_LIBCURL
    const std::string configuredUrl = ReadEnvironmentString("OBERIN_SERVER_DIRECTORY_URL");
    const std::string resolvedUrl = configuredUrl.empty()
        ? std::string(kDefaultNativeBootstrapDirectoryUrl)
        : configuredUrl;
    if (resolvedUrl.empty())
    {
        return false;
    }
    CURL* curl = curl_easy_init();
    if (curl == nullptr)
    {
        return false;
    }

    curl_easy_setopt(curl, CURLOPT_URL, resolvedUrl.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, AppendCurlResponse);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &destination);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, nullptr);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, nullptr);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 2000L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 5000L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "OberinClient/server-directory");

    const CURLcode result = curl_easy_perform(curl);
    long responseCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &responseCode);
    curl_easy_cleanup(curl);

    return result == CURLE_OK && responseCode >= 200 && responseCode < 300 && !destination.empty();
#else
    return false;
#endif
}

bool FindJsonStringField(const std::string& objectText, const char* fieldName, std::string& destination)
{
    const std::string fieldToken = std::string("\"") + fieldName + "\"";
    const std::size_t fieldPosition = objectText.find(fieldToken);
    if (fieldPosition == std::string::npos)
    {
        return false;
    }

    const std::size_t colonPosition = objectText.find(':', fieldPosition + fieldToken.size());
    if (colonPosition == std::string::npos)
    {
        return false;
    }

    const std::size_t openingQuotePosition = objectText.find('"', colonPosition + 1);
    if (openingQuotePosition == std::string::npos)
    {
        return false;
    }

    std::string value;
    bool escaping = false;
    for (std::size_t index = openingQuotePosition + 1; index < objectText.size(); ++index)
    {
      const char ch = objectText[index];
      if (escaping)
      {
          value.push_back(ch);
          escaping = false;
          continue;
      }
      if (ch == '\\')
      {
          escaping = true;
          continue;
      }
      if (ch == '"')
      {
          destination = value;
          return true;
      }
      value.push_back(ch);
    }

    return false;
}

bool FindJsonUnsignedShortField(const std::string& objectText, const char* fieldName, UInt16& destination)
{
    const std::string fieldToken = std::string("\"") + fieldName + "\"";
    const std::size_t fieldPosition = objectText.find(fieldToken);
    if (fieldPosition == std::string::npos)
    {
        return false;
    }

    const std::size_t colonPosition = objectText.find(':', fieldPosition + fieldToken.size());
    if (colonPosition == std::string::npos)
    {
        return false;
    }

    std::size_t cursor = colonPosition + 1;
    while (cursor < objectText.size() && (objectText[cursor] == ' ' || objectText[cursor] == '\t' || objectText[cursor] == '\n' || objectText[cursor] == '\r'))
    {
        cursor++;
    }

    std::size_t digitEnd = cursor;
    while (digitEnd < objectText.size() && objectText[digitEnd] >= '0' && objectText[digitEnd] <= '9')
    {
        digitEnd++;
    }

    if (digitEnd == cursor)
    {
        return false;
    }

    const long parsedValue = std::strtol(objectText.substr(cursor, digitEnd - cursor).c_str(), nullptr, 10);
    if (parsedValue < 1 || parsedValue > 65535)
    {
        return false;
    }

    destination = static_cast<UInt16>(parsedValue);
    return true;
}

bool SplitTopLevelObjectTexts(const std::string& arrayText, std::vector<std::string>& objectTexts)
{
    objectTexts.clear();

    bool insideString = false;
    bool escaping = false;
    int depth = 0;
    std::size_t objectStart = std::string::npos;

    for (std::size_t index = 0; index < arrayText.size(); ++index)
    {
        const char ch = arrayText[index];
        if (insideString)
        {
            if (escaping)
            {
                escaping = false;
                continue;
            }
            if (ch == '\\')
            {
                escaping = true;
                continue;
            }
            if (ch == '"')
            {
                insideString = false;
            }
            continue;
        }

        if (ch == '"')
        {
            insideString = true;
            continue;
        }

        if (ch == '{')
        {
            if (depth == 0)
            {
                objectStart = index;
            }
            depth++;
            continue;
        }

        if (ch == '}')
        {
            depth--;
            if (depth < 0)
            {
                return false;
            }
            if (depth == 0 && objectStart != std::string::npos)
            {
                objectTexts.emplace_back(arrayText.substr(objectStart, index - objectStart + 1));
                objectStart = std::string::npos;
            }
        }
    }

    return depth == 0 && !objectTexts.empty();
}

bool ParseArrayRecordsForKey(const std::string& jsonText,
                             const char* arrayKey,
                             std::vector<std::string>& objectTexts)
{
    objectTexts.clear();

    const std::size_t serversKeyPosition = jsonText.find(std::string("\"") + arrayKey + "\"");
    if (serversKeyPosition == std::string::npos)
    {
        return false;
    }

    const std::size_t arrayStart = jsonText.find('[', serversKeyPosition);
    if (arrayStart == std::string::npos)
    {
        return false;
    }

    bool insideString = false;
    bool escaping = false;
    int bracketDepth = 0;
    std::size_t arrayEnd = std::string::npos;
    for (std::size_t index = arrayStart; index < jsonText.size(); ++index)
    {
        const char ch = jsonText[index];
        if (insideString)
        {
            if (escaping)
            {
                escaping = false;
                continue;
            }
            if (ch == '\\')
            {
                escaping = true;
                continue;
            }
            if (ch == '"')
            {
                insideString = false;
            }
            continue;
        }

        if (ch == '"')
        {
            insideString = true;
            continue;
        }

        if (ch == '[')
        {
            bracketDepth++;
            continue;
        }

        if (ch == ']')
        {
            bracketDepth--;
            if (bracketDepth == 0)
            {
                arrayEnd = index;
                break;
            }
        }
    }

    if (arrayEnd == std::string::npos || arrayEnd <= arrayStart)
    {
        return false;
    }

    const std::string arrayPayload = jsonText.substr(arrayStart + 1, arrayEnd - arrayStart - 1);
    if (TrimAsciiWhitespace(arrayPayload).empty())
    {
        return true;
    }

    return SplitTopLevelObjectTexts(arrayPayload, objectTexts);
}

#ifdef end
#pragma push_macro("end")
#undef end
#define OBERIN_RESTORE_MACRO_end_PARSE 1
#endif

bool ParseBootstrapRecordsFromJson(const std::string& jsonText, std::vector<BootstrapServerRecord>& records)
{
    records.clear();
    try
    {
        const json parsed = json::parse(jsonText);
        if (!parsed.is_object())
        {
            return false;
        }

        const json::const_iterator serversIt = parsed.find("servers");
        if (serversIt == parsed.end() || !serversIt->is_array())
        {
            return false;
        }

        for (const json& serverValue : *serversIt)
        {
            if (!serverValue.is_object())
            {
                return false;
            }

            const json::const_iterator idIt = serverValue.find("id");
            const json::const_iterator labelIt = serverValue.find("label");
            if (idIt == serverValue.end() || !idIt->is_string() ||
                labelIt == serverValue.end() || !labelIt->is_string())
            {
                return false;
            }

            BootstrapServerRecord record;
            record.id = idIt->get<std::string>();
            record.label = labelIt->get<std::string>();
            const json::const_iterator regionLabelIt = serverValue.find("regionLabel");
            if (regionLabelIt != serverValue.end())
            {
                if (!regionLabelIt->is_string())
                {
                    return false;
                }
                record.regionLabel = regionLabelIt->get<std::string>();
            }


            const json::const_iterator nativeIt = serverValue.find("native");
            if (nativeIt != serverValue.end() && nativeIt->is_object())
            {
                const json::const_iterator tcpHostIt = nativeIt->find("tcpHost");
                const json::const_iterator tcpPortIt = nativeIt->find("tcpPort");
                if (tcpHostIt == nativeIt->end() || !tcpHostIt->is_string() ||
                    tcpPortIt == nativeIt->end() || !tcpPortIt->is_number_unsigned())
                {
                    return false;
                }

                const unsigned int parsedPort = tcpPortIt->get<unsigned int>();
                if (parsedPort < 1 || parsedPort > 65535)
                {
                    return false;
                }

                record.tcpHost = tcpHostIt->get<std::string>();
                record.tcpPort = static_cast<UInt16>(parsedPort);
            }
            else
            {
                const json::const_iterator tcpHostIt = serverValue.find("tcpHost");
                const json::const_iterator tcpPortIt = serverValue.find("tcpPort");
                if (tcpHostIt == serverValue.end() || !tcpHostIt->is_string() ||
                    tcpPortIt == serverValue.end() || !tcpPortIt->is_number_unsigned())
                {
                    return false;
                }

                const unsigned int parsedPort = tcpPortIt->get<unsigned int>();
                if (parsedPort < 1 || parsedPort > 65535)
                {
                    return false;
                }

                record.tcpHost = tcpHostIt->get<std::string>();
                record.tcpPort = static_cast<UInt16>(parsedPort);
            }
            records.push_back(record);
        }

        return true;
    }
    catch (const json::exception&)
    {
        return false;
    }
}

#ifdef OBERIN_RESTORE_MACRO_end_PARSE
#pragma pop_macro("end")
#undef OBERIN_RESTORE_MACRO_end_PARSE
#endif

bool LoadBootstrapRecordsFromCache(std::vector<BootstrapServerRecord>& records)
{
    std::string cachedJson;
    if (!ReadTextFile(kServerDirectoryCachePath, cachedJson))
    {
        return false;
    }

    return ParseBootstrapRecordsFromJson(cachedJson, records);
}

bool ResolveServerDirectoryUrlForRuntime(std::string& resolvedUrl)
{
    resolvedUrl.clear();

    const std::string configuredUrl = ReadEnvironmentString("OBERIN_SERVER_DIRECTORY_URL");
    resolvedUrl = configuredUrl.empty()
        ? std::string(kDefaultNativeBootstrapDirectoryUrl)
        : configuredUrl;
    return !resolvedUrl.empty();
}

void PublishLoadedBootstrapRecordsLocked(const std::vector<BootstrapServerRecord>& records,
                                         const std::string* liveJson,
                                         std::time_t nowSeconds)
{
    gBootstrapServerRecords = records;
    gBootstrapDirectoryLoaded = true;
    gLastSuccessfulLiveFetchAt = nowSeconds;
    gBootstrapDirectoryVersion++;
    if (liveJson != nullptr)
    {
        WriteTextFile(kServerDirectoryCachePath, *liveJson);
    }
}

void LoadCacheFallbackLocked(std::time_t nowSeconds)
{
    std::vector<BootstrapServerRecord> cachedRecords;
    if (LoadBootstrapRecordsFromCache(cachedRecords))
    {
        PublishLoadedBootstrapRecordsLocked(cachedRecords, nullptr, nowSeconds);
        return;
    }

    if (gBootstrapDirectoryLoaded || !gBootstrapServerRecords.empty())
    {
        gBootstrapDirectoryVersion++;
    }
    gBootstrapServerRecords.clear();
    gBootstrapDirectoryLoaded = false;
}


void RefreshBootstrapRecordsIfNeeded(bool forceRefresh)
{
    // A cached directory is only a fallback for an explicitly configured
    // source. Keep old cache files intact without opting an installation back
    // into a previously used directory after its configuration is removed.
    if (ReadEnvironmentString("OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH").empty()
        && ReadEnvironmentString("OBERIN_SERVER_DIRECTORY_URL").empty())
    {
        if (gBootstrapDirectoryLoaded || !gBootstrapServerRecords.empty())
        {
            gBootstrapDirectoryVersion++;
        }
        gBootstrapServerRecords.clear();
        gBootstrapDirectoryLoaded = false;
        gLastSuccessfulLiveFetchAt = 0;
        return;
    }

    const std::time_t nowSeconds = std::time(nullptr);
    const bool hasFreshLiveData = gBootstrapDirectoryLoaded &&
                                  gLastSuccessfulLiveFetchAt != 0 &&
                                  nowSeconds >= gLastSuccessfulLiveFetchAt &&
                                  (nowSeconds - gLastSuccessfulLiveFetchAt) < (kOnlineFreshnessWindowMs / 1000L);

    if (!forceRefresh && hasFreshLiveData)
    {
        return;
    }

    std::string liveJson;
    std::vector<BootstrapServerRecord> parsedRecords;
    if (FetchServerDirectoryText(liveJson) && ParseBootstrapRecordsFromJson(liveJson, parsedRecords))
    {
        PublishLoadedBootstrapRecordsLocked(parsedRecords, &liveJson, nowSeconds);
        return;
    }

    if (!gBootstrapDirectoryLoaded)
    {
        LoadCacheFallbackLocked(nowSeconds);
    }
}

} // namespace

extern "C" void sdbsvc_RefreshIfStaleForSplash(void)
{
    std::lock_guard<std::mutex> lock(gBootstrapDirectoryMutex);
    RefreshBootstrapRecordsIfNeeded(false);
}

extern "C" int sdbsvc_GetVersion(void)
{
    std::lock_guard<std::mutex> lock(gBootstrapDirectoryMutex);
    return gBootstrapDirectoryVersion;
}

extern "C" int sdbsvc_CopySplashServerOptions(sdbsvcSplashServerOption* destination, int capacity)
{
    int copiedCount = 0;

    if (destination == nullptr || capacity <= 0)
    {
        return 0;
    }

    std::lock_guard<std::mutex> lock(gBootstrapDirectoryMutex);
    RefreshBootstrapRecordsIfNeeded(false);
    if (!gBootstrapDirectoryLoaded)
    {
        return 0;
    }

    for (const BootstrapServerRecord& record : gBootstrapServerRecords)
    {
        if (copiedCount >= capacity)
        {
            break;
        }

        snprintf(destination[copiedCount].label, sizeof(destination[copiedCount].label), "%s", record.label.c_str());
        snprintf(destination[copiedCount].regionLabel, sizeof(destination[copiedCount].regionLabel), "%s", record.regionLabel.c_str());
        snprintf(destination[copiedCount].serverId, sizeof(destination[copiedCount].serverId), "%s", record.id.c_str());
        snprintf(destination[copiedCount].host, sizeof(destination[copiedCount].host), "%s", record.tcpHost.c_str());
        destination[copiedCount].tcpPort = record.tcpPort;
        copiedCount++;
    }

    return copiedCount;
}

extern "C" TBoolean sdbsvc_ResolveNativeServerId(const char* serverId,
                                          char* outTcpHost,
                                          size_t tcpHostSize,


                                          UInt16* resolvedTcpPort)
{
    if (serverId == nullptr)
    {
        return false;
    }

    if (outTcpHost != nullptr && tcpHostSize > 0)
    {
        outTcpHost[0] = '\0';
    }


    const std::string requestedServerId = serverId;
    if (requestedServerId.empty())
    {
        return false;
    }

    std::lock_guard<std::mutex> lock(gBootstrapDirectoryMutex);
    RefreshBootstrapRecordsIfNeeded(false);

    for (const BootstrapServerRecord& record : gBootstrapServerRecords)
    {
        if (record.id != requestedServerId)
        {
            continue;
        }

        if (outTcpHost != nullptr
            && tcpHostSize > 0
            && snprintf(outTcpHost, tcpHostSize, "%s", record.tcpHost.c_str()) >= (int) tcpHostSize)
        {
            return false;
        }


        if (resolvedTcpPort != nullptr)
        {
            *resolvedTcpPort = record.tcpPort;
        }
        return true;
    }

    return false;
}

namespace OberinServerDirectoryBootstrapInternal
{

void ResetStateForTests()
{
    std::lock_guard<std::mutex> lock(gBootstrapDirectoryMutex);
    gBootstrapServerRecords.clear();
    gLastSuccessfulLiveFetchAt = 0;
    gBootstrapDirectoryLoaded = false;
    gBootstrapDirectoryVersion = 0;
}

} // namespace OberinServerDirectoryBootstrapInternal
