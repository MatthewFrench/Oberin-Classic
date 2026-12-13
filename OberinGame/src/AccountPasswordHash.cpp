// Server-owned Argon2id wrapper.
// Uses checked-in upstream Argon2 source in portable non-threaded mode and an
// OS-backed random salt so callers only deal with encoded PHC strings.

#include "AccountPasswordHash.h"

#include <argon2.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#endif

#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
#include <stdlib.h>
#endif

#if !defined(_WIN32)
#include <fcntl.h>
#include <unistd.h>
#endif

namespace OberinAccountPasswordHash
{
namespace
{

bool FillRandomBytes(unsigned char* destination, std::size_t length, std::string& errorMessage)
{
    if (destination == nullptr)
    {
        errorMessage = "Salt destination buffer was null.";
        return false;
    }

    if (length == 0)
    {
        return true;
    }

#if defined(_WIN32)
    if (length > static_cast<std::size_t>(std::numeric_limits<unsigned long>::max()))
    {
        errorMessage = "Salt length exceeded Windows RNG bounds.";
        return false;
    }

    const NTSTATUS status = BCryptGenRandom(
        nullptr,
        destination,
        static_cast<unsigned long>(length),
        BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (status < 0)
    {
        errorMessage = "BCryptGenRandom failed.";
        return false;
    }
    return true;
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
    arc4random_buf(destination, length);
    return true;
#elif defined(__linux__)
    std::size_t offset = 0;
    while (offset < length)
    {
        const std::size_t chunk = std::min<std::size_t>(length - offset, 256);
        if (getentropy(destination + offset, chunk) != 0)
        {
            errorMessage = "getentropy failed.";
            return false;
        }
        offset += chunk;
    }
    return true;
#else
    const int descriptor = open("/dev/urandom", O_RDONLY);
    if (descriptor < 0)
    {
        errorMessage = "Unable to open /dev/urandom.";
        return false;
    }

    std::size_t offset = 0;
    while (offset < length)
    {
        const ssize_t bytesRead = read(descriptor, destination + offset, length - offset);
        if (bytesRead <= 0)
        {
            close(descriptor);
            errorMessage = "Reading /dev/urandom failed.";
            return false;
        }
        offset += static_cast<std::size_t>(bytesRead);
    }

    close(descriptor);
    return true;
#endif
}

std::string Argon2ErrorMessage(int errorCode)
{
    const char* message = argon2_error_message(errorCode);
    return message != nullptr ? std::string(message) : std::string("Unknown Argon2 error.");
}

} // namespace

HashPasswordResult HashPasswordArgon2id(std::string_view plaintextPassword)
{
    HashPasswordResult result;

    std::array<unsigned char, kArgon2SaltLengthBytes> salt = {};
    if (!FillRandomBytes(salt.data(), salt.size(), result.errorMessage))
    {
        return result;
    }

    const std::size_t encodedLength = argon2_encodedlen(
        kArgon2TimeCost,
        kArgon2MemoryCostKiB,
        kArgon2Parallelism,
        kArgon2SaltLengthBytes,
        kArgon2HashLengthBytes,
        Argon2_id);
    if (encodedLength == 0)
    {
        result.errorMessage = "Argon2 encoded length calculation failed.";
        return result;
    }

    std::vector<char> encodedHash(encodedLength, '\0');
    const int status = argon2id_hash_encoded(
        kArgon2TimeCost,
        kArgon2MemoryCostKiB,
        kArgon2Parallelism,
        plaintextPassword.data(),
        plaintextPassword.size(),
        salt.data(),
        salt.size(),
        kArgon2HashLengthBytes,
        encodedHash.data(),
        encodedHash.size());
    if (status != ARGON2_OK)
    {
        result.errorMessage = Argon2ErrorMessage(status);
        return result;
    }

    result.success = true;
    result.encodedHash = encodedHash.data();
    return result;
}

VerifyPasswordResult VerifyPasswordArgon2id(std::string_view plaintextPassword, std::string_view encodedHash)
{
    VerifyPasswordResult result;
    if (encodedHash.empty())
    {
        result.errorMessage = "Encoded hash was empty.";
        return result;
    }

    if (!LooksLikeArgon2idPhcString(encodedHash))
    {
        result.errorMessage = "Encoded hash is not an Argon2id PHC string.";
        return result;
    }

    const std::string encodedCopy(encodedHash);
    const int status = argon2id_verify(
        encodedCopy.c_str(),
        plaintextPassword.data(),
        plaintextPassword.size());

    if (status == ARGON2_OK)
    {
        result.success = true;
        result.matches = true;
        return result;
    }

    if (status == ARGON2_VERIFY_MISMATCH)
    {
        result.success = true;
        result.matches = false;
        return result;
    }

    result.errorMessage = Argon2ErrorMessage(status);
    return result;
}

bool LooksLikeArgon2idPhcString(std::string_view encodedHash)
{
    return encodedHash.rfind("$argon2id$", 0) == 0;
}

} // namespace OberinAccountPasswordHash
