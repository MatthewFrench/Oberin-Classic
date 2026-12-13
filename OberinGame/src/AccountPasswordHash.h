// Server-owned password hashing wrapper.
// Keeps Argon2 details behind one small API so account persistence code can
// hash/verify credentials without spreading third-party calls throughout the
// runtime.

#ifndef OBERIN_ACCOUNT_PASSWORD_HASH_H
#define OBERIN_ACCOUNT_PASSWORD_HASH_H

#include <cstdint>
#include <string>
#include <string_view>

namespace OberinAccountPasswordHash
{

inline constexpr std::uint32_t kArgon2TimeCost = 3;
inline constexpr std::uint32_t kArgon2MemoryCostKiB = 64U * 1024U;
inline constexpr std::uint32_t kArgon2Parallelism = 1;
inline constexpr std::uint32_t kArgon2SaltLengthBytes = 16;
inline constexpr std::uint32_t kArgon2HashLengthBytes = 32;

struct HashPasswordResult
{
    bool success = false;
    std::string encodedHash;
    std::string errorMessage;
};

struct VerifyPasswordResult
{
    bool success = false;
    bool matches = false;
    std::string errorMessage;
};

HashPasswordResult HashPasswordArgon2id(std::string_view plaintextPassword);
VerifyPasswordResult VerifyPasswordArgon2id(std::string_view plaintextPassword, std::string_view encodedHash);
bool LooksLikeArgon2idPhcString(std::string_view encodedHash);

} // namespace OberinAccountPasswordHash

#endif // OBERIN_ACCOUNT_PASSWORD_HASH_H
