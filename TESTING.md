# Testing on Windows

Nothing here has been compiled by Unreal yet: no engine was installed where it was written. The stand-in for a missing
library (`UplinkStubs.cpp`, generated from `uplink.h`) passed `clang++ -fsyntax-only`; the native library under the
plugin passed a two-client test in C against a local relay on a Mac (2026-12-12). This is the order to try it in, and
what should happen at each step.

## 1. What to have

- **Unreal Engine 5.3 or later** (5.4 or 5.5 is best). 5.0 to 5.2 may build (the microphone has a path for their older
  capture call) but weren't aimed at.
- **Visual Studio 2022** with "Game development with C++" and the Windows SDK, as Unreal asks for.
- **Rust** from rustup.rs (`x86_64-pc-windows-msvc`, the default), for the native library.
- A **C++ project** (Third Person template, C++), so the plugin's code is built with it.

## 2. Build the native library

```powershell
cd uplink-sdk
git checkout game-engines
cargo build -p uplink-ffi --release
```

From an "x64 Native Tools Command Prompt for VS 2022" if `ring` complains about a missing C compiler. It gives
`target\release\uplink.dll` and `target\release\uplink.dll.lib`. `TESTING.md` in uplink-unity has a two-client check of
the DLL on its own (`ffi\examples\smoke.c`), worth running first.

## 3. Put the plugin in a project

1. Copy this repo to `<Project>\Plugins\Uplink\` (so `<Project>\Plugins\Uplink\Uplink.uplugin`).
2. Copy `uplink.dll` and `uplink.dll.lib` into `<Project>\Plugins\Uplink\Source\ThirdParty\UplinkLibrary\Win64\`.
3. Right-click the `.uproject` › Generate Visual Studio project files. Open the `.sln`, build **Development Editor /
   Win64**, and run.
   - The first things to break, if any: `SetSampleRate` on the sound (an older engine: set `SampleRate` instead), the
     audio capture call's name (`OpenAudioCaptureStream` from 5.3, `OpenCaptureStream` before), and
     `GetGeneratedPCMDataFormat`'s namespace. All three are in `UplinkVoiceComponent.cpp`.
4. In the editor, Edit › Plugins: **Uplink** and **Audio Capture** on.
5. The Output Log (filter `LogUplink`) should say `Uplink: loaded …\uplink.dll (ABI 1)`. If it says "built without its
   native library", the two files weren't in `Win64\` when the project was built: put them there and build again.

## 4. The sample (console commands)

Press Play (in the editor, or New Editor Window). Open the console with the backquote key (`` ` ``):

1. `Uplink.Connect` (or `Uplink.Connect ws://127.0.0.1:8811/hub` for a local relay): "Uplink: connected".
2. `Uplink.Create Lobby`: "in the space", with its link. `Uplink.Link` copies it.
3. A second player: the Uplink app (paste the link), or a second Play window. Each game instance now gets its own session key.
   Use the app or a second packaged build to exercise the console sample independently.
   There: `Uplink.Join <link>`.
4. `Uplink.Say hello`: shown on both sides. A word on the automod's block list: "not sent: the automod blocked it". A
   held one shows "[held …]" to the space's maker, who can `Uplink.Approve <id>`.
5. `Uplink.Members`: the other player with their role. `Uplink.Block <id>` hides their messages.
6. `Uplink.Call` on both: "in the call", and "xxxxxxxx came into the call" for the other. A voice component is put on
   your pawn, with a speaker for them. No sound comes from it: voice is stubbed.
7. `Uplink.Loopback`: speak, and hear yourself from in front of your pawn; turn the camera and the voice moves round you.
   "xxxxxxxx is talking" shows while you speak. `Uplink.PushToTalk` then `Uplink.Talk 1` / `Uplink.Talk 0` holds and
   lets go of the key.
8. Windows asks for the microphone the first time (Settings › Privacy › Microphone › desktop apps, if nothing is heard).

## 5. Blueprints

On a Blueprint (the Level Blueprint will do): Event BeginPlay › Get Game Instance Subsystem (Uplink Subsystem) ›
Bind Event to On Message (print Name and Text) › Connect. Bind On Connected to Create Space (kind Voice); On Space
Joined to Join Call. Add an Uplink Voice component to the player's pawn Blueprint, and call Set Talk Key Down from an
input action for push-to-talk.

## What is stubbed or unknown

- **Voice sound (stubbed in the native library):** nothing is sent to or heard from anyone else. Call presence is real:
  who is in the call, their names, mute flags, a moderator's mute. In the Uplink app a game player in the call shows as
  connecting, then stuck. Real sound needs WebRTC and Opus in the Rust core (`ffi/README.md` in uplink-sdk); the plugin's
  code doesn't change for it.
- **Unknown: the procedural sound.** `UUplinkVoiceSound` asks for float PCM as `USynthSound` does; if the mixer won't
  take it, return `Int16` and convert in `OnGeneratePCMAudio`.
- **Unknown: the capture rate.** Whatever rate the device gives is passed on; the library resamples.
- **Unknown: the console sample's voice component** on a pawn made by the game mode: if `Uplink.Call` says there is no
  pawn, possess one first (Play in the Third Person map).
- **Not written:** Android packaging (an UPL file to copy `libuplink.so` into the APK) and iOS signing of the static
  library; macOS's dylib may need its install name set (`install_name_tool -id @rpath/libuplink.dylib`).
- **Keys** are session-only by default. See the [player identity guide](README.md#player-identity) for upgrades.
- **Blocks** are kept only while the game runs.

## Identity regression checks

Compile the identity policy with a stand-in for Unreal's string type from the plugin directory.

```sh
clang++ -std=c++17 -ITests/Fixtures -ISource/Uplink/Public -ISource/Uplink/Private Tests/PlayerIdentityTest.cpp -o /tmp/uplink-identity
/tmp/uplink-identity
```

Repeat in the engine using the platform's actual protected store. Verify a new id on each guest restart, the same id
after a named player restarts, and a distinct id after switching players. Unavailable storage, a corrupt entry or
a failed save must leave the client signed out. With a disposable legacy file, verify that migration preserves the
file on failure and removes it only after reading back the saved key. Check sign-out blocks automatic reconnect.
