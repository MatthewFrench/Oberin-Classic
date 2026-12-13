// Character creation server core.
// Owns the create-character contract validation and account-file materialization
// so native client/server transport layers can stay thin and consistent.

#include "CharacterCreationCore.h"

#include "AccountPasswordHash.h"
#include "AccountPersistence.h"
#include "Globals.h"
#include "PommeTypes.h"
#include "Items.h"
#include "OberinPasswordPolicy.h"
#include "RuntimePaths.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <limits>
#include <functional>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#if defined(_WIN32)
#include <direct.h>
#endif

namespace OberinCharacterCreation
{
namespace
{

struct SkillDefinition
{
    const char* name;
    int maxLevel;
    bool hasExplicitMax;
    bool levelImpacting;
};

struct ClassDefinition
{
    const char* name;
    int classNumber;
    double strengthPercent;
    double dexterityPercent;
    double intelligencePercent;
    const SkillDefinition* skills;
    size_t skillCount;
};

struct CharacterCreationPayload
{
    std::string characterName;
    std::string characterSex;
    std::string password;
    std::string email;
    std::string characterClass;
    std::unordered_map<std::string, int> skillLevels;
};

constexpr int kSkillPointBudget = 10;
constexpr int kMaximumStartingSkillLevel = 4;
constexpr int kSpawnRowLocation = 1932;
constexpr int kSpawnColLocation = 1715;
const char* const kCharacterSexes[] = {"Male", "Female"};

const SkillDefinition kFighterSkills[] = {
    {"Anatomy", 0, false, false},
    {"Blacksmithing", 0, false, false},
    {"Cooking", 0, false, false},
    {"Detecting Hidden", 1, true, false},
    {"Fishing", 0, false, false},
    {"Healing", 5, true, false},
    {"Hiding", 1, true, false},
    {"Lockpicking", 0, false, false},
    {"Lumberjacking", 0, false, false},
    {"Melee", 0, false, true},
    {"Mining", 0, false, false},
    {"Parrying", 0, false, true},
    {"Resisting Magic", 4, true, false},
    {"Special/Fighter", 0, false, true},
    {"Tailoring", 0, false, false},
    {"Tinkering", 0, false, false},
    {"Woodworking", 0, false, false},
    {"Wrestling", 0, false, false},
};

const SkillDefinition kRangerSkills[] = {
    {"Anatomy", 6, true, false},
    {"Archery", 0, false, true},
    {"Blacksmithing", 0, false, false},
    {"Cooking", 0, false, false},
    {"Detecting Hidden", 2, true, false},
    {"Fishing", 0, false, false},
    {"Healing", 5, true, false},
    {"Hiding", 4, true, false},
    {"Lockpicking", 2, true, false},
    {"Lumberjacking", 0, false, false},
    {"Melee", 0, false, false},
    {"Mining", 0, false, false},
    {"Parrying", 5, true, false},
    {"Resisting Magic", 5, true, false},
    {"Special/Ranger", 0, false, true},
    {"Tailoring", 0, false, false},
    {"Taming", 3, true, false},
    {"Tinkering", 0, false, false},
    {"Tracking", 0, false, true},
    {"Woodworking", 0, false, false},
    {"Wrestling", 0, false, false},
};

const SkillDefinition kRogueSkills[] = {
    {"Anatomy", 0, false, true},
    {"Blacksmithing", 0, false, false},
    {"Cooking", 0, false, false},
    {"Detecting Hidden", 0, false, false},
    {"Fishing", 0, false, false},
    {"Healing", 5, true, false},
    {"Hiding", 0, false, false},
    {"Lockpicking", 0, false, false},
    {"Lumberjacking", 0, false, false},
    {"Melee", 0, false, false},
    {"Mining", 0, false, false},
    {"Poisoning", 0, false, false},
    {"Removing Traps", 0, false, false},
    {"Resisting Magic", 5, true, false},
    {"Special/Rogue", 0, false, true},
    {"Stealth", 0, false, true},
    {"Tailoring", 0, false, false},
    {"Tinkering", 0, false, false},
    {"Tracking", 2, true, false},
    {"Woodworking", 0, false, false},
    {"Wrestling", 0, false, false},
};

const SkillDefinition kWizardSkills[] = {
    {"Blacksmithing", 0, false, false},
    {"Cooking", 0, false, false},
    {"Detecting Hidden", 1, true, false},
    {"Enchanting", 0, false, true},
    {"Fishing", 0, false, false},
    {"Healing", 3, true, false},
    {"Hiding", 3, true, false},
    {"Lockpicking", 1, true, false},
    {"Lumberjacking", 0, false, false},
    {"Magery/Wizard", 0, false, true},
    {"Meditation", 0, false, true},
    {"Mining", 0, false, false},
    {"Resisting Magic", 0, false, false},
    {"Tailoring", 0, false, false},
    {"Taming", 2, true, false},
    {"Tinkering", 0, false, false},
    {"Woodworking", 0, false, false},
    {"Wrestling", 0, false, false},
};

const SkillDefinition kClericSkills[] = {
    {"Alchemy/Cleric", 0, false, true},
    {"Blacksmithing", 0, false, false},
    {"Cooking", 0, false, false},
    {"Detecting Hidden", 1, true, false},
    {"Fishing", 0, false, false},
    {"Healing", 0, false, true},
    {"Hiding", 3, true, false},
    {"Lockpicking", 1, true, false},
    {"Lumberjacking", 0, false, false},
    {"Margery/Cleric", 0, false, true},
    {"Meditation", 0, false, false},
    {"Mining", 0, false, false},
    {"Resisting Magic", 0, false, false},
    {"Tailoring", 0, false, false},
    {"Taming", 2, true, false},
    {"Tinkering", 0, false, false},
    {"Woodworking", 0, false, false},
    {"Wrestling", 0, false, false},
};

const SkillDefinition kDruidSkills[] = {
    {"Alchemy/Druid", 0, false, true},
    {"Blacksmithing", 0, false, false},
    {"Cooking", 0, false, false},
    {"Detecting Hidden", 1, true, false},
    {"Fishing", 0, false, false},
    {"Healing", 3, true, false},
    {"Hiding", 3, true, false},
    {"Lockpicking", 1, true, false},
    {"Lumberjacking", 0, false, false},
    {"Magery/Druid", 0, false, true},
    {"Meditation", 0, false, false},
    {"Mining", 0, false, false},
    {"Resisting Magic", 0, false, false},
    {"Tailoring", 0, false, false},
    {"Taming", 0, false, true},
    {"Tinkering", 0, false, false},
    {"Woodworking", 0, false, false},
    {"Wrestling", 0, false, false},
};

const ClassDefinition kClassDefinitions[] = {
    {"Fighter", 3, 0.4, 0.4, 0.2, kFighterSkills, sizeof(kFighterSkills) / sizeof(kFighterSkills[0])},
    {"Ranger", 4, 0.4, 0.3, 0.3, kRangerSkills, sizeof(kRangerSkills) / sizeof(kRangerSkills[0])},
    {"Rogue", 5, 0.3, 0.35, 0.35, kRogueSkills, sizeof(kRogueSkills) / sizeof(kRogueSkills[0])},
    {"Wizard", 6, 0.3, 0.3, 0.4, kWizardSkills, sizeof(kWizardSkills) / sizeof(kWizardSkills[0])},
    {"Cleric", 1, 0.2, 0.4, 0.4, kClericSkills, sizeof(kClericSkills) / sizeof(kClericSkills[0])},
    {"Druid", 2, 0.35, 0.25, 0.4, kDruidSkills, sizeof(kDruidSkills) / sizeof(kDruidSkills[0])},
};

const char* kStoredSkillNames[] = {
    "Alchemy/Cleric",
    "Alchemy/Druid",
    "Anatomy",
    "Archery",
    "Blacksmithing",
    "Cooking",
    "Detecting Hidden",
    "Enchanting",
    "Fishing",
    "Healing",
    "Hiding",
    "Lockpicking",
    "Lumberjacking",
    "Margery/Cleric",
    "Magery/Druid",
    "Magery/Wizard",
    "Meditation",
    "Melee",
    "Mining",
    "Parrying",
    "Poisoning",
    "Removing Traps",
    "Resisting Magic",
    "Special/Fighter",
    "Special/Ranger",
    "Special/Rogue",
    "Stealth",
    "Tailoring",
    "Taming",
    "Tinkering",
    "Tracking",
    "Woodworking",
    "Wrestling",
};

const int kStatBudgetByLevel[] = {0, 100, 113, 126, 140};

class JsonParser
{
public:
    explicit JsonParser(const std::string& input)
    : input_(input), position_(0)
    {
    }

    bool ParseCreatePayload(CharacterCreationPayload& payload, std::string& errorMessage)
    {
        bool hasCharacterName = false;
        bool hasCharacterSex = false;
        bool hasPassword = false;
        bool hasEmail = false;
        bool hasCharacterClass = false;
        bool hasSkillSheet = false;

        SkipWhitespace();
        if (!Consume('{'))
        {
            errorMessage = "Expected JSON object.";
            return false;
        }

        SkipWhitespace();
        if (Peek('}'))
        {
            errorMessage = "Character creation JSON must not be empty.";
            return false;
        }

        while (true)
        {
            std::string key;
            if (!ParseString(key, errorMessage))
            {
                return false;
            }

            SkipWhitespace();
            if (!Consume(':'))
            {
                errorMessage = "Expected ':' after JSON key.";
                return false;
            }

            SkipWhitespace();
            if (key == "characterName")
            {
                if (!ParseString(payload.characterName, errorMessage))
                {
                    return false;
                }
                hasCharacterName = true;
            }
            else if (key == "characterSex")
            {
                if (!ParseString(payload.characterSex, errorMessage))
                {
                    return false;
                }
                hasCharacterSex = true;
            }
            else if (key == "password")
            {
                if (!ParseString(payload.password, errorMessage))
                {
                    return false;
                }
                hasPassword = true;
            }
            else if (key == "email")
            {
                if (!ParseString(payload.email, errorMessage))
                {
                    return false;
                }
                hasEmail = true;
            }
            else if (key == "characterClass")
            {
                if (!ParseString(payload.characterClass, errorMessage))
                {
                    return false;
                }
                hasCharacterClass = true;
            }
            else if (key == "skillSheet")
            {
                if (!ParseSkillSheet(payload.skillLevels, errorMessage))
                {
                    return false;
                }
                hasSkillSheet = true;
            }
            else
            {
                errorMessage = "Unexpected JSON key: " + key;
                return false;
            }

            SkipWhitespace();
            if (Consume('}'))
            {
                break;
            }

            if (!Consume(','))
            {
                errorMessage = "Expected ',' between JSON object entries.";
                return false;
            }

            SkipWhitespace();
        }

        SkipWhitespace();
        if (!AtEnd())
        {
            errorMessage = "Unexpected trailing JSON content.";
            return false;
        }

        if (!hasCharacterName || !hasCharacterSex || !hasPassword || !hasEmail || !hasCharacterClass || !hasSkillSheet)
        {
            errorMessage = "Character creation JSON is missing required fields.";
            return false;
        }

        return true;
    }

private:
    bool AtEnd() const
    {
        return position_ >= input_.size();
    }

    bool Peek(char expected) const
    {
        return !AtEnd() && input_[position_] == expected;
    }

    void SkipWhitespace()
    {
        while (!AtEnd() && std::isspace(static_cast<unsigned char>(input_[position_])) != 0)
        {
            ++position_;
        }
    }

    bool Consume(char expected)
    {
        if (AtEnd() || input_[position_] != expected)
        {
            return false;
        }
        ++position_;
        return true;
    }

    bool ParseHexCodepoint(char& output, std::string& errorMessage)
    {
        int codepoint = 0;
        if (position_ + 4 > input_.size())
        {
            errorMessage = "Invalid unicode escape sequence.";
            return false;
        }

        for (int i = 0; i < 4; ++i)
        {
            const char c = input_[position_++];
            codepoint <<= 4;
            if (c >= '0' && c <= '9')
            {
                codepoint |= (c - '0');
            }
            else if (c >= 'a' && c <= 'f')
            {
                codepoint |= (c - 'a' + 10);
            }
            else if (c >= 'A' && c <= 'F')
            {
                codepoint |= (c - 'A' + 10);
            }
            else
            {
                errorMessage = "Invalid unicode escape sequence.";
                return false;
            }
        }

        if (codepoint < 0 || codepoint > 0x7f)
        {
            errorMessage = "Only ASCII unicode escapes are supported in character creation JSON.";
            return false;
        }

        output = static_cast<char>(codepoint);
        return true;
    }

    bool ParseString(std::string& output, std::string& errorMessage)
    {
        output.clear();
        if (!Consume('"'))
        {
            errorMessage = "Expected JSON string.";
            return false;
        }

        while (!AtEnd())
        {
            const char c = input_[position_++];
            if (c == '"')
            {
                return true;
            }

            if (c == '\\')
            {
                if (AtEnd())
                {
                    errorMessage = "Invalid trailing JSON escape sequence.";
                    return false;
                }

                const char escaped = input_[position_++];
                switch (escaped)
                {
                    case '"': output.push_back('"'); break;
                    case '\\': output.push_back('\\'); break;
                    case '/': output.push_back('/'); break;
                    case 'b': output.push_back('\b'); break;
                    case 'f': output.push_back('\f'); break;
                    case 'n': output.push_back('\n'); break;
                    case 'r': output.push_back('\r'); break;
                    case 't': output.push_back('\t'); break;
                    case 'u':
                    {
                        char codepoint = '\0';
                        if (!ParseHexCodepoint(codepoint, errorMessage))
                        {
                            return false;
                        }
                        output.push_back(codepoint);
                        break;
                    }
                    default:
                        errorMessage = "Unsupported JSON escape sequence.";
                        return false;
                }
                continue;
            }

            output.push_back(c);
        }

        errorMessage = "Unterminated JSON string.";
        return false;
    }

    bool ParseInt(int& output, std::string& errorMessage)
    {
        const size_t numberStart = position_;

        if (AtEnd())
        {
            errorMessage = "Expected JSON integer.";
            return false;
        }

        if (Peek('-'))
        {
            ++position_;
        }

        if (AtEnd() || std::isdigit(static_cast<unsigned char>(input_[position_])) == 0)
        {
            errorMessage = "Expected JSON integer.";
            return false;
        }

        while (!AtEnd() && std::isdigit(static_cast<unsigned char>(input_[position_])) != 0)
        {
            ++position_;
        }

        errno = 0;
        char* parseEnd = nullptr;
        const std::string integerToken = input_.substr(numberStart, position_ - numberStart);
        const long parsedValue = strtol(integerToken.c_str(), &parseEnd, 10);
        if (errno == ERANGE ||
            parseEnd == nullptr ||
            *parseEnd != '\0' ||
            parsedValue < static_cast<long>(std::numeric_limits<int>::min()) ||
            parsedValue > static_cast<long>(std::numeric_limits<int>::max()))
        {
            errorMessage = "JSON integer is out of range.";
            return false;
        }

        output = static_cast<int>(parsedValue);
        return true;
    }

    bool ParseSkillSheet(std::unordered_map<std::string, int>& skillLevels, std::string& errorMessage)
    {
        skillLevels.clear();

        if (!Consume('{'))
        {
            errorMessage = "Expected skillSheet JSON object.";
            return false;
        }

        SkipWhitespace();
        if (Consume('}'))
        {
            return true;
        }

        while (true)
        {
            std::string skillName;
            int skillLevel = 0;

            if (!ParseString(skillName, errorMessage))
            {
                return false;
            }

            SkipWhitespace();
            if (!Consume(':'))
            {
                errorMessage = "Expected ':' after skillSheet key.";
                return false;
            }

            SkipWhitespace();
            if (!ParseInt(skillLevel, errorMessage))
            {
                return false;
            }

            if (skillLevels.find(skillName) != skillLevels.end())
            {
                errorMessage = "Duplicate skill entry: " + skillName;
                return false;
            }
            skillLevels[skillName] = skillLevel;

            SkipWhitespace();
            if (Consume('}'))
            {
                break;
            }

            if (!Consume(','))
            {
                errorMessage = "Expected ',' between skillSheet entries.";
                return false;
            }

            SkipWhitespace();
        }

        return true;
    }

    const std::string& input_;
    size_t position_;
};

bool IsLettersOnly(const std::string& value)
{
    if (value.empty())
    {
        return false;
    }

    for (char c : value)
    {
        if (std::isalpha(static_cast<unsigned char>(c)) == 0)
        {
            return false;
        }
    }

    return true;
}

bool ContainsWhitespace(const std::string& value)
{
    for (char c : value)
    {
        if (std::isspace(static_cast<unsigned char>(c)) != 0)
        {
            return true;
        }
    }

    return false;
}

bool ContainsControlCharacter(const std::string& value)
{
    for (char c : value)
    {
        if (std::iscntrl(static_cast<unsigned char>(c)) != 0)
        {
            return true;
        }
    }

    return false;
}

const ClassDefinition* FindClassDefinition(const std::string& className)
{
    for (const ClassDefinition& definition : kClassDefinitions)
    {
        if (className == definition.name)
        {
            return &definition;
        }
    }

    return nullptr;
}

const SkillDefinition* FindSkillDefinition(const ClassDefinition& classDefinition, const std::string& skillName)
{
    for (size_t i = 0; i < classDefinition.skillCount; ++i)
    {
        if (skillName == classDefinition.skills[i].name)
        {
            return &classDefinition.skills[i];
        }
    }

    return nullptr;
}

bool ValidatePayload(const CharacterCreationPayload& payload, const ClassDefinition*& classDefinitionOut, std::string& errorMessage)
{
    int usedPoints = 0;

    classDefinitionOut = nullptr;

    if (payload.characterName.size() < 3 || payload.characterName.size() > 14 || !IsLettersOnly(payload.characterName))
    {
        errorMessage = "Invalid character name.";
        return false;
    }

    if (payload.password.size() < kOberinPasswordMinLength
        || payload.password.size() > kOberinPasswordMaxLength
        || ContainsControlCharacter(payload.password))
    {
        errorMessage = "Invalid password.";
        return false;
    }

    if (std::none_of(std::begin(kCharacterSexes), std::end(kCharacterSexes),
            [&payload](const char* sex) { return payload.characterSex == sex; }))
    {
        errorMessage = "Invalid character sex.";
        return false;
    }

    if (payload.email.find('@') == std::string::npos || ContainsWhitespace(payload.email))
    {
        errorMessage = "Invalid email.";
        return false;
    }

    classDefinitionOut = FindClassDefinition(payload.characterClass);
    if (classDefinitionOut == nullptr)
    {
        errorMessage = "Invalid character class.";
        return false;
    }

    if (payload.skillLevels.size() != classDefinitionOut->skillCount)
    {
        errorMessage = "Invalid level values for class.";
        return false;
    }

    for (size_t i = 0; i < classDefinitionOut->skillCount; ++i)
    {
        const SkillDefinition& skillDefinition = classDefinitionOut->skills[i];
        const auto it = payload.skillLevels.find(skillDefinition.name);
        if (it == payload.skillLevels.end())
        {
            errorMessage = "Invalid level values for class.";
            return false;
        }

        if (it->second < 1 || it->second > kMaximumStartingSkillLevel)
        {
            errorMessage = "Invalid level values for class.";
            return false;
        }

        if (skillDefinition.hasExplicitMax && it->second > skillDefinition.maxLevel)
        {
            errorMessage = "Invalid level values for class.";
            return false;
        }

        usedPoints += (it->second - 1);
    }

    if (usedPoints != kSkillPointBudget)
    {
        errorMessage = "Invalid number of points used.";
        return false;
    }

    return true;
}

int CalculateExperienceForDisplayedLevel(int displayedLevel)
{
    int experience = 0;
    int nextExperience = 100;

    for (int level = 1; level < displayedLevel; ++level)
    {
        experience += nextExperience;
        nextExperience *= 2;
    }

    return experience;
}

int CalculateCharacterLevel(const CharacterCreationPayload& payload, const ClassDefinition& classDefinition)
{
    int impactingPoints = 0;
    int impactingSkillCount = 0;

    for (size_t i = 0; i < classDefinition.skillCount; ++i)
    {
        const SkillDefinition& skillDefinition = classDefinition.skills[i];
        if (!skillDefinition.levelImpacting)
        {
            continue;
        }

        const auto it = payload.skillLevels.find(skillDefinition.name);
        if (it != payload.skillLevels.end())
        {
            impactingPoints += std::max(0, it->second - 1);
            ++impactingSkillCount;
        }
    }

    if (impactingSkillCount == 0)
    {
        return 1;
    }

    const int level = (impactingPoints / impactingSkillCount) + 1;
    return std::clamp(level, 1, 4);
}

int GetStatBudgetForLevel(int level)
{
    return kStatBudgetByLevel[std::clamp(level, 1, 4)];
}

std::string ResolveAccountFilePath(const std::string& characterName, std::string& errorMessage)
{
    char requestedPath[256];
    char resolvedPath[4096];
    RuntimePathResolutionInfo resolutionInfo = {};

    if (snprintf(requestedPath, sizeof(requestedPath), "Accounts/%s", characterName.c_str()) >= static_cast<int>(sizeof(requestedPath)))
    {
        errorMessage = "Character name path is too long.";
        return {};
    }

    if (rp_ResolvePathForOpen(requestedPath, "w", resolvedPath, sizeof(resolvedPath), &resolutionInfo) == 0)
    {
        errorMessage = "Unable to resolve account file path.";
        return {};
    }

    return std::string(resolvedPath);
}

bool PathExists(const std::string& path)
{
    struct stat fileStat;
    return stat(path.c_str(), &fileStat) == 0;
}

std::mutex& AccountCreationLock(std::string name)
{
    // Case variants can share the same account and temporary file. Fold only
    // the lock key so case-sensitive volumes retain their existing behavior.
    // Bound the lock storage independently of the number of requested names.
    static std::array<std::mutex, 64> locks;
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return locks[std::hash<std::string>{}(name) % locks.size()];
}

bool EnsureDirectoryExists(const std::string& path)
{
#if defined(_WIN32)
    const int result = _mkdir(path.c_str());
#else
    const int result = mkdir(path.c_str(), 0755);
#endif
    return result == 0 || errno == EEXIST;
}

bool EnsureParentDirectoryExists(const std::string& filePath)
{
    std::string scratch = filePath;
    size_t slashIndex = std::string::npos;

    std::replace(scratch.begin(), scratch.end(), '\\', '/');
    slashIndex = scratch.rfind('/');
    if (slashIndex == std::string::npos)
    {
        return true;
    }

    scratch.resize(slashIndex);
    if (scratch.empty())
    {
        return true;
    }

    size_t startIndex = 0;
    if (scratch[0] == '/')
    {
        startIndex = 1;
    }
    else if (scratch.size() >= 3 && std::isalpha(static_cast<unsigned char>(scratch[0])) != 0 && scratch[1] == ':' && scratch[2] == '/')
    {
        startIndex = 3;
    }

    for (size_t index = startIndex; index < scratch.size(); ++index)
    {
        if (scratch[index] != '/')
        {
            continue;
        }

        const std::string partialPath = scratch.substr(0, index);
        if (!partialPath.empty() && !EnsureDirectoryExists(partialPath))
        {
            return false;
        }
    }

    return EnsureDirectoryExists(scratch);
}

OberinAccountPersistence::AccountRecord BuildAccountRecord(
    const CharacterCreationPayload& payload,
    const ClassDefinition& classDefinition,
    std::string_view encodedPasswordPhc)
{
    const int level = CalculateCharacterLevel(payload, classDefinition);
    const int statBudget = GetStatBudgetForLevel(level);

    OberinAccountPersistence::AccountRecord account;
    account.kind = "oberin-account";
    account.schemaVersion = OberinAccountPersistence::kJsonAccountSchemaVersion;
    account.userName = payload.characterName;
    account.email = payload.email;
    account.passwordPhc = std::string(encodedPasswordPhc);
    account.playerName = payload.characterName;
    account.playerNameTemp = "None";
    account.guildName = "None";
    account.titleCustom = "None";
    account.characterClass = classDefinition.classNumber;
    account.gender = payload.characterSex == "Male" ? 0 : 1;
    account.category = 3;
    account.sharing = false;
    account.retaliate = true;
    account.demo = 0;
    account.newPlayer = true;
    account.isDead = false;
    account.cursed = 0;
    account.mute = false;
    account.poison = 0;
    account.orbOfSeeing = true;
    account.row = kSpawnRowLocation;
    account.col = kSpawnColLocation;
    account.skinTone = 1;
    account.thiefUntil = 0;
    account.title = 4999;
    account.hairColor = 0;
    account.hairStyle = 0;
    account.hunger = 7000;
    account.strength = static_cast<int>(std::floor(statBudget * classDefinition.strengthPercent));
    account.dexterity = static_cast<int>(std::floor(statBudget * classDefinition.dexterityPercent));
    account.intelligence = static_cast<int>(std::floor(statBudget * classDefinition.intelligencePercent));
    account.hitPoints = account.strength;
    account.magicPoints = account.intelligence;
    account.stamina = account.dexterity;

    // Preserve the shared kit and slot order from the archived OS9 creator's
    // main.c, using the current account schema. Slot zero remains empty gold.
    account.inventory = {{
        {0, 0},
        {kHandAxe, 1},
        {kMiningAxe, 1},
        {kWoodworkingTools, 1},
        {kTinkeringTools, 1},
        {kBlacksmithHammer, 1},
        {kFishingPole, 1},
        {kNightVisionPotion, 3},
        {kLightBlueRobe, 1},
        {kLoafOfBread, 20},
        {kKnife, 127}, // One knife: count stores its original full condition.
        {kLesserHealPotion, 5},
        {kLesserDetoxifyPotion, 5},
        {kGinseng, 7},
        {kCoal, 7},
        {kAmber, 7},
    }};
    account.equipment[kTorso] = 8; // Inventory slot containing the robe.

    const auto& storedSkillNames = OberinAccountPersistence::StoredSkillNames();
    for (std::size_t index = 0; index < storedSkillNames.size(); ++index)
    {
        const auto it = payload.skillLevels.find(storedSkillNames[index]);
        if (it != payload.skillLevels.end())
        {
            account.skillLevels[index] = CalculateExperienceForDisplayedLevel(it->second);
        }
    }

    for (auto& pet : account.pets)
    {
        pet.petName = "None";
    }

    return account;
}

bool WriteAccountFile(const CharacterCreationPayload& payload, const ClassDefinition& classDefinition, std::string& errorMessage)
{
    const std::string resolvedPath = ResolveAccountFilePath(payload.characterName, errorMessage);

    if (resolvedPath.empty())
    {
        return false;
    }

    std::lock_guard<std::mutex> accountGuard(AccountCreationLock(payload.characterName));

    if (PathExists(resolvedPath))
    {
        errorMessage = "Character name already exists.";
        return false;
    }

    if (!EnsureParentDirectoryExists(resolvedPath))
    {
        errorMessage = "Unable to create account directory.";
        return false;
    }

    const auto hashResult = OberinAccountPasswordHash::HashPasswordArgon2id(payload.password);
    if (!hashResult.success)
    {
        errorMessage = hashResult.errorMessage.empty()
            ? "Unable to hash account password."
            : hashResult.errorMessage;
        return false;
    }

    const OberinAccountPersistence::AccountRecord account =
        BuildAccountRecord(payload, classDefinition, hashResult.encodedHash);
    if (!OberinAccountPersistence::WriteAccountJsonFile(resolvedPath, account, errorMessage))
    {
        return false;
    }

    return true;
}

} // namespace

std::string BuildCharacterCreationOptionsJson()
{
    nlohmann::json options = {
        {"status", "OK"},
        {"skillPointBudget", kSkillPointBudget},
        {"sexes", kCharacterSexes},
        {"classes", nlohmann::json::array()},
    };

    for (const ClassDefinition& definition : kClassDefinitions)
    {
        nlohmann::json skills = nlohmann::json::array();
        for (size_t index = 0; index < definition.skillCount; ++index)
        {
            const SkillDefinition& skill = definition.skills[index];
            const int maximumLevel = skill.hasExplicitMax
                ? std::min(kMaximumStartingSkillLevel, skill.maxLevel)
                : kMaximumStartingSkillLevel;
            skills.push_back({
                {"name", skill.name},
                {"maxLevel", maximumLevel},
                {"levelImpacting", skill.levelImpacting},
            });
        }
        options["classes"].push_back({{"name", definition.name}, {"skills", skills}});
    }

    return options.dump();
}

CreateCharacterResult CreateCharacterFromJson(const std::string& requestBodyJson)
{
    CharacterCreationPayload payload;
    const ClassDefinition* classDefinition = nullptr;
    JsonParser parser(requestBodyJson);
    CreateCharacterResult result;

    try
    {
        if (!parser.ParseCreatePayload(payload, result.errorMessage))
        {
            result.success = false;
            return result;
        }

        if (!ValidatePayload(payload, classDefinition, result.errorMessage))
        {
            result.success = false;
            return result;
        }

        if (!WriteAccountFile(payload, *classDefinition, result.errorMessage))
        {
            result.success = false;
            return result;
        }

        result.success = true;
        result.errorMessage.clear();
        result.characterName = payload.characterName;
        result.characterClass = payload.characterClass;
        return result;
    }
    catch (const std::exception& exception)
    {
        result.success = false;
        result.errorMessage = std::string("Uncaught server error: ") + exception.what();
        return result;
    }
    catch (...)
    {
        result.success = false;
        result.errorMessage = "Uncaught server error: unknown exception";
        return result;
    }
}

} // namespace OberinCharacterCreation
