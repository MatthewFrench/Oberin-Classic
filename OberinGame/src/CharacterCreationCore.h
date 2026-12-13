// Character creation core owned by Oberin server runtime.
// This isolates validation, stat/skill derivation, and account-file writing
// from any particular HTTP/UI transport so native client/server flows share one
// production path instead of drifting copies.

#ifndef OBERIN_CHARACTER_CREATION_CORE_H
#define OBERIN_CHARACTER_CREATION_CORE_H

#include <string>

namespace OberinCharacterCreation
{

struct CreateCharacterResult
{
    bool success = false;
    std::string errorMessage;
    std::string characterName;
    std::string characterClass;
};

CreateCharacterResult CreateCharacterFromJson(const std::string& requestBodyJson);

// Read-only public choices derived from the same tables used by validation.
// Availability belongs to the transport; this does not access account files.
std::string BuildCharacterCreationOptionsJson();

} // namespace OberinCharacterCreation

#endif // OBERIN_CHARACTER_CREATION_CORE_H
