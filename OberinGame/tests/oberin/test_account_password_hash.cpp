#include <catch2/catch_test_macros.hpp>

#include "AccountPasswordHash.h"

TEST_CASE("Argon2id hashing returns a PHC string", "[oberin][account][password_hash]")
{
    const auto result = OberinAccountPasswordHash::HashPasswordArgon2id("secret-pass");

    REQUIRE(result.success);
    CHECK(result.errorMessage.empty());
    CHECK_FALSE(result.encodedHash.empty());
    CHECK(OberinAccountPasswordHash::LooksLikeArgon2idPhcString(result.encodedHash));
}

TEST_CASE("Argon2id verify accepts the original password", "[oberin][account][password_hash]")
{
    const auto hashResult = OberinAccountPasswordHash::HashPasswordArgon2id("secret-pass");
    REQUIRE(hashResult.success);

    const auto verifyResult =
        OberinAccountPasswordHash::VerifyPasswordArgon2id("secret-pass", hashResult.encodedHash);

    REQUIRE(verifyResult.success);
    CHECK(verifyResult.matches);
    CHECK(verifyResult.errorMessage.empty());
}

TEST_CASE("Argon2id verify rejects the wrong password", "[oberin][account][password_hash]")
{
    const auto hashResult = OberinAccountPasswordHash::HashPasswordArgon2id("secret-pass");
    REQUIRE(hashResult.success);

    const auto verifyResult =
        OberinAccountPasswordHash::VerifyPasswordArgon2id("wrong-pass", hashResult.encodedHash);

    REQUIRE(verifyResult.success);
    CHECK_FALSE(verifyResult.matches);
    CHECK(verifyResult.errorMessage.empty());
}

TEST_CASE("Argon2id verify rejects malformed hashes", "[oberin][account][password_hash]")
{
    const auto verifyResult =
        OberinAccountPasswordHash::VerifyPasswordArgon2id("secret-pass", "not-a-phc-string");

    CHECK_FALSE(verifyResult.success);
    CHECK_FALSE(verifyResult.matches);
    CHECK_FALSE(verifyResult.errorMessage.empty());
}
