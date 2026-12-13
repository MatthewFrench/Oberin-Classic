// Native creator model and bounded, cancellable HTTP transport. No account files.
#ifndef OBERIN_CHARACTER_CREATION_CLIENT_H
#define OBERIN_CHARACTER_CREATION_CLIENT_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace OberinCharacterCreationClient
{
struct SkillOption
{
    std::string name;
    int maxLevel = 1;
    bool levelImpacting = false;
};
struct ClassOption
{
    std::string name;
    std::vector<SkillOption> skills;
};
struct Options
{
    int skillPointBudget = 0;
    std::vector<std::string> sexes;
    std::vector<ClassOption> classes;
};
struct Form
{
    std::string name;
    std::string email;
    std::string password;
    std::string confirmation;
    size_t classIndex = 0;
    size_t sexIndex = 0;
    std::vector<int> levels;
    ~Form();
};

void EraseSecret(std::string& value);
bool NormalizeEndpoint(const std::string& input, std::string& origin, std::string& error);
std::string DefaultEndpointForHost(const std::string& host);
bool ParseResponse(long httpStatus, const std::string& body, std::string& error);
bool ParseOptions(const std::string& body, Options& options, std::string& error);
std::vector<int> RecommendedLevels(const Options& options, size_t classIndex);
std::string ValidateIdentity(const Form& form);
std::string ValidateForm(const Options& options, const Form& form);
bool BuildPayload(const Options& options, const Form& form, std::string& payload, std::string& error);

// Transient, one-shot bridge into the existing native login path. Never persisted.
class PendingLogin
{
public:
    ~PendingLogin();
    void Stage(const std::string& name, const std::string& password);
    bool Take(char* name, size_t nameCapacity, char* password, size_t passwordCapacity);
    void Clear();
private:
    std::string name_;
    std::string password_;
};

enum class Operation { Options, Create };
struct Response
{
    std::uint64_t generation = 0;
    Operation operation = Operation::Options;
    bool success = false;
    bool outcomeUncertain = false;
    std::string error;
    Options options;
};

// One request at a time; Cancel never waits and canceled results are discarded.
// Poll joins only a completed worker. Destruction waits for the bounded timeout.
class Request
{
public:
    Request();
    ~Request();
    Request(const Request&) = delete;
    Request& operator=(const Request&) = delete;
    static bool Available();
    bool Start(Operation operation, const std::string& endpoint, std::string payload = {});
    void Cancel();
    bool Busy() const;
    bool Poll(Response& response);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
#endif
