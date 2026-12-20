#pragma once

#include "Containers/UnrealString.h"

enum class EUplinkKeyRead { Found, Missing, Unavailable };

/** Implement in the game using a platform-protected, per-player credential store.
 * Missing means the player has no prior record. TryCreate must commit durably without replacing one. */
class IUplinkPlayerKeyStore
{
public:
    virtual ~IUplinkPlayerKeyStore() = default;
    virtual EUplinkKeyRead Load(const FString& Player, FString& Secret) = 0;
    virtual bool TryCreate(const FString& Player, const FString& Secret) = 0;
};
