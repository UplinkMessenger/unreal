# Uplink for Unreal Engine 5

In-game text and voice chat over [Uplink](https://satellite.im): messages and calls sealed end to end, through Uplink's
relays, with the space's automod and roles. A player in the game and a person in the Uplink app can be in the same space.

**Untested.** Written before any Unreal was run on it: [TESTING.md](TESTING.md) is what to try first. Voice's sound is
stubbed in the native library for now (see below).

## Install

Copy this folder to your project's `Plugins/Uplink/`, and the native library (built from `ffi/` in
[uplink-sdk](https://github.com/UplinkMessenger/uplink-sdk), `cargo build -p uplink-ffi --release`) into
`Source/ThirdParty/UplinkLibrary/<platform>/`:

| Platform | Files |
|---|---|
| Win64 | `Win64/uplink.dll`, `Win64/uplink.dll.lib` |
| Mac | `Mac/libuplink.dylib` |
| Linux | `Linux/libuplink.so` |
| IOS | `IOS/libuplink.a` |
| Android | `Android/arm64-v8a/libuplink.so` |

Without a platform's library the plugin still builds, and logs that it can't connect. It turns on the engine's
**AudioCapture** plugin for the microphone.

## Use

- **`UUplinkSubsystem`** (a game instance subsystem: "Get Game Instance Subsystem" › Uplink Subsystem in Blueprints):
  `Connect`, `CreateSpace` / `JoinSpace` (by link), `SendChatMessage`, `EditMessage`, `DeleteMessage`, `SetTyping`,
  `ApproveMessage` for what the automod holds, `GetMembers`, `Block`, `MuteMember`, `MuteForEveryone`, `Ban`,
  `JoinCall`, `SetMuted`, `SetPushToTalk`, `SetTalkKey`, `IsTalking`. Its events (`OnMessage`, `OnMessageHeld`,
  `OnSendFailed`, `OnMemberJoined`, `OnCallMemberJoined`, `OnTalking`…) are broadcast from its tick, on the game thread.
  Each game instance starts with a session-only key by default.
- **`UUplinkVoiceComponent`**: put it on the local player's pawn. For everyone in the call it makes a
  **`UUplinkSpeakerComponent`** (an audio component, spatialised) attached where `GetSpeakerParent` answers (their pawn),
  and it opens the microphone through Unreal's audio capture, with push-to-talk (`SetTalkKeyDown`).
- **Console commands** are the sample: `Uplink.Connect`, `Uplink.Create`, `Uplink.Join <link>`, `Uplink.Say <text>`,
  `Uplink.Members`, `Uplink.Call`, `Uplink.Loopback`, `Uplink.Mute`, `Uplink.PushToTalk`, `Uplink.Talk`,
  `Uplink.Block`, `Uplink.MuteAll`, `Uplink.Approve`, `Uplink.Link`. Events are shown on screen.

```cpp
UUplinkSubsystem* Uplink = GetGameInstance()->GetSubsystem<UUplinkSubsystem>();
Uplink->OnMessage.AddDynamic(this, &AMyHUD::ShowMessage);      // void ShowMessage(const FUplinkEvent& E)
Uplink->OnConnected.AddDynamic(this, &AMyHUD::JoinLobby);
Uplink->Connect();
// in JoinLobby: Space = Uplink->JoinSpace(LobbyLink, PlayerName); Uplink->JoinCall(Space) once OnSpaceJoined says so
```

## Player identity

On a fresh install, `Connect` creates a temporary identity for this game instance. A restart gets a different id.
For a persistent identity, implement `IUplinkPlayerKeyStore` in your game with platform-protected storage per player.
Call `SelectPlayer(PlayerId, Store)` before connecting. Report unavailable storage separately from a missing player.
The plugin validates the key and verifies a new protected entry by reading it back. A game that already manages
protected credentials can supply one directly with `SetKey`. Call `SignOut` on a profile change.

If `Saved/Uplink/key.txt` exists from an older build, automatic guest sign-in stops. Confirm which player owns the
old file and call `SelectPlayer(PlayerId, Store, true)` to migrate it. The old file is removed after the protected
entry is verified and the client is created. Retry migration if removal fails. `StartSession()` explicitly chooses
a guest session and leaves the old file intact. Avoid temporary identities for owners or moderators.

## What works and what is stubbed

The native library's chat, members, automod and call presence are real (uplink-core). Its **voice sound is stubbed**:
nothing is sent or heard from anyone else yet, as WebRTC and Opus are not in the Rust core. The microphone drives the
talking flag and push-to-talk, and **loopback** plays your own microphone back on a speaker under your own id, so
capture, playback and spatialisation can be tried.

MIT.
