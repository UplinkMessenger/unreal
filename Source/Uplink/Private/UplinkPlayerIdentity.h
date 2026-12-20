#pragma once

#include "UplinkPlayerKeyStore.h"

/** No automatic guest fallback after a named profile was selected or signed out. */
class FUplinkPlayerIdentity
{
public:
    bool CanStartGuest(bool HasLegacy) const { return bInitial && !HasLegacy; }
    void SignOut() { bInitial = false; }

    // Validate both new and existing keys with the SDK. The caller removes the legacy file only after
    // successful selection and client construction. Retrying after a crash requires an exact match.
    template <typename Generate, typename Validate>
    bool Select(IUplinkPlayerKeyStore& Store, const FString& Player, const FString* Legacy,
                bool HasLegacy, Generate GenerateKey, Validate Valid, FString& Selected)
    {
        SignOut();
        FString Secret;
        const EUplinkKeyRead State = Store.Load(Player, Secret);
        if (State == EUplinkKeyRead::Found)
        {
            if (Legacy && Secret != *Legacy) return false;
            if (!Valid(Secret)) return false;
        }
        else
        {
            if (State != EUplinkKeyRead::Missing || (HasLegacy && !Legacy)) return false;
            Secret = Legacy ? *Legacy : GenerateKey();
            if (!Valid(Secret) || !Store.TryCreate(Player, Secret)) return false;
            FString Saved;
            if (Store.Load(Player, Saved) != EUplinkKeyRead::Found || Saved != Secret) return false;
        }
        Selected = Secret;
        return true;
    }

private:
    bool bInitial = true;
};
