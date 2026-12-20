// Exercise the production identity policy offline, without the engine or native library.
#include "UplinkPlayerIdentity.h"
#include <cassert>
#include <map>

class FStore : public IUplinkPlayerKeyStore
{
public:
    std::map<FString, FString> Keys;
    bool Offline = false, FailSave = false, LoseSave = false;
    EUplinkKeyRead Load(const FString& Player, FString& Value) override
    {
        if (Offline) return EUplinkKeyRead::Unavailable;
        if (!Keys.count(Player)) return EUplinkKeyRead::Missing;
        Value = Keys.at(Player);
        return EUplinkKeyRead::Found;
    }
    bool TryCreate(const FString& Player, const FString& Secret) override
    {
        return !FailSave && (LoseSave || Keys.emplace(Player, Secret).second);
    }
};

int main()
{
    FStore Store;
    FUplinkPlayerIdentity First, Restart;
    auto Generate = [] { static int Id = 0; return "player" + std::to_string(++Id); };
    auto Valid = [](const FString& Value) { return Value.find("player") == 0; };
    FString Selected;
    assert(First.CanStartGuest(false) && !First.CanStartGuest(true));
    assert(First.Select(Store, "a", nullptr, false, Generate, Valid, Selected));
    const FString A = Selected;
    First.SignOut();
    assert(!First.CanStartGuest(false));
    assert(First.Select(Store, "b", nullptr, false, Generate, Valid, Selected) && Selected != A);
    assert(Restart.Select(Store, "a", nullptr, false, Generate, Valid, Selected) && Selected == A);
    Store.Offline = true;
    assert(!Restart.Select(Store, "a", nullptr, false, Generate, Valid, Selected));
    assert(!Restart.CanStartGuest(false) && Store.Keys.at("a") == A);
    Store.Offline = false;
    Store.Keys["bad"] = "corrupt";
    assert(!Restart.Select(Store, "bad", nullptr, false, Generate, Valid, Selected));
    assert(Store.Keys.at("bad") == "corrupt");
    const FString Legacy = "playerOld";
    assert(!Restart.Select(Store, "a", &Legacy, true, Generate, Valid, Selected));
    assert(!Restart.Select(Store, "old", nullptr, true, Generate, Valid, Selected));
    Store.FailSave = true;
    assert(!Restart.Select(Store, "old", &Legacy, true, Generate, Valid, Selected));
    Store.FailSave = false;
    Store.LoseSave = true;
    assert(!Restart.Select(Store, "old", &Legacy, true, Generate, Valid, Selected));
    Store.LoseSave = false;
    assert(Restart.Select(Store, "old", &Legacy, true, Generate, Valid, Selected));
    assert(Selected == Legacy && Store.Keys.at("old") == Legacy);
    // Crash after durable save, before removal of the previous key.
    assert(Restart.Select(Store, "old", &Legacy, true, Generate, Valid, Selected) && Selected == Legacy);
}
