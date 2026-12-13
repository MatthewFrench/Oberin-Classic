#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstring>
#include <string>

#include "OberinPasswordInput.h"
#include "OberinPasswordPolicy.h"

TEST_CASE("Password text input preserves complete UTF-8 text events and clipboard bytes", "[oberin][password_input]")
{
    char password[128] = {};
    const std::string text = "A\xC3\xA9\xE4\xBD\xA0\xF0\x9F\x8C\xB2";
    const auto result = opi_AppendUtf8(password, sizeof(password), text.c_str());
    CHECK(result.changed);
    CHECK_FALSE(result.truncated);
    CHECK_FALSE(result.invalidUtf8);
    CHECK(std::string(password) == text);
    CHECK(std::strlen(password) == 10);
    CHECK(opi_CountCodepoints(password, sizeof(password)) == 4);

    const auto appended = opi_AppendUtf8(password, sizeof(password), "!? ");
    CHECK(appended.changed);
    CHECK(std::string(password) == text + "!? ");
    CHECK(opi_CountCodepoints(password, sizeof(password)) == 7);
}

TEST_CASE("Password editing keeps the twenty-byte contract without splitting codepoints", "[oberin][password_input]")
{
    char password[kOberinAuthPasswordFieldBytes] = {};
    const std::string twoBytes = "\xC3\xA9";
    const std::string threeBytes = "\xE4\xBD\xA0";
    const std::string fourBytes = "\xF0\x9F\x8C\xB2";
    for (const auto& codepoint : {twoBytes, threeBytes, fourBytes})
    {
        const std::string prefix(kOberinPasswordMaxLength - codepoint.size(), 'x');
        std::strcpy(password, prefix.c_str());
        const auto result = opi_AppendUtf8(password, sizeof(password), codepoint.c_str());
        CHECK(result.changed);
        CHECK_FALSE(result.truncated);
        CHECK(std::strlen(password) == kOberinPasswordMaxLength);
        CHECK(std::string(password) == prefix + codepoint);
        CHECK(opi_BackspaceUtf8(password, sizeof(password)));
        CHECK(std::string(password) == prefix);

        const std::string tooFullPrefix(prefix + "x");
        std::strcpy(password, tooFullPrefix.c_str());
        const auto tooFull = opi_AppendUtf8(password, sizeof(password), (codepoint + "z").c_str());
        CHECK_FALSE(tooFull.changed);
        CHECK(tooFull.truncated);
        CHECK(std::string(password) == tooFullPrefix);
    }

    std::memset(password, 0, sizeof(password));
    std::string fiveTrees;
    for (int index = 0; index < 5; ++index)
    {
        fiveTrees += fourBytes;
    }
    CHECK(opi_AppendUtf8(password, sizeof(password), fiveTrees.c_str()).changed);
    CHECK(std::strlen(password) == 20);
    CHECK(opi_CountCodepoints(password, sizeof(password)) == 5);
    CHECK(opi_AppendUtf8(password, sizeof(password), "x").truncated);
    CHECK(std::string(password) == fiveTrees);
}

TEST_CASE("Password backspace removes one full UTF-8 codepoint at a time", "[oberin][password_input]")
{
    const std::array<std::string, 5> prefixes = {
        "", "a", "a\xC3\xA9", "a\xC3\xA9\xE4\xBD\xA0", "a\xC3\xA9\xE4\xBD\xA0\xF0\x9F\x8C\xB2",
    };
    char password[128] = {};
    std::strcpy(password, prefixes.back().c_str());
    for (size_t index = prefixes.size() - 1; index > 0; --index)
    {
        CHECK(opi_BackspaceUtf8(password, sizeof(password)));
        CHECK(std::string(password) == prefixes[index - 1]);
        CHECK(opi_CountCodepoints(password, sizeof(password)) == index - 1);
    }
    CHECK_FALSE(opi_BackspaceUtf8(password, sizeof(password)));
}

TEST_CASE("Password paste keeps historical ASCII control filtering and printable characters", "[oberin][password_input]")
{
    char password[128] = {};
    const auto result = opi_AppendUtf8(password, sizeof(password), "\t pa\r\nss\x7F\x01! ");
    CHECK(result.changed);
    CHECK_FALSE(result.invalidUtf8);
    CHECK(std::string(password) == " pass! ");
    CHECK_FALSE(opi_AppendUtf8(password, sizeof(password), "\t\n").changed);
    CHECK(std::string(password) == " pass! ");
}

TEST_CASE("Malformed UTF-8 is rejected without partially changing a password", "[oberin][password_input]")
{
    const std::array<std::string, 11> malformed = {
        "\x80", "\xC0\xAF", "\xC1\xBF", "\xC3", "\xE0\x80\x80", "\xED\xA0\x80",
        "\xF0\x80\x80\x80", "\xF4\x90\x80\x80", "\xF5\x80\x80\x80", "\xF0\x9F\x8C", "\xE4\x41\xA0",
    };
    for (const auto& invalid : malformed)
    {
        char password[128] = "valid";
        const auto result = opi_AppendUtf8(password, sizeof(password), ("prefix" + invalid).c_str());
        CHECK_FALSE(result.changed);
        CHECK(result.invalidUtf8);
        CHECK(std::string(password) == "valid");
    }
}

TEST_CASE("Password input honors small buffer bounds and harmless empty input", "[oberin][password_input]")
{
    char password[6] = {};
    const auto result = opi_AppendUtf8(password, sizeof(password), "abc\xC3\xA9" "z");
    CHECK(result.changed);
    CHECK(result.truncated);
    CHECK(std::string(password) == "abc\xC3\xA9");
    CHECK_FALSE(opi_AppendUtf8(password, sizeof(password), "").changed);
    CHECK_FALSE(opi_AppendUtf8(password, sizeof(password), nullptr).changed);
    CHECK_FALSE(opi_AppendUtf8(nullptr, 0, "anything").changed);
    CHECK_FALSE(opi_BackspaceUtf8(nullptr, 0));
    CHECK(opi_CountCodepoints(nullptr, 0) == 0);

    char unterminated[3] = {'a', 'b', 'c'};
    CHECK(opi_AppendUtf8(unterminated, sizeof(unterminated), "x").invalidUtf8);
    CHECK_FALSE(opi_BackspaceUtf8(unterminated, sizeof(unterminated)));
    CHECK(unterminated[2] == 'c');
}
