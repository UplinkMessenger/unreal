[![Uplink for Unreal Engine · View the latest CI results](https://raw.githubusercontent.com/UplinkMessenger/Uplink/project-status/unreal.svg)](https://uplinkmessenger.com/tests/?repo=unreal)

[![Unreal CI](https://uplinkmessenger.com/ci-badges/unreal.svg)](https://github.com/UplinkMessenger/unreal/actions/workflows/ci.yml?query=branch%3Amain)

Connect players to a Uplink space from Unreal Engine 5.3+.

**[SDK docs](https://uplinkmessenger.com/docs/sdk/)  ·  [Unreal setup](GUIDE.md)  ·  [Testing](TESTING.md)**

Copy this checkout to `Plugins/Uplink/` in your project. Put the matching native library in `Source/ThirdParty/UplinkLibrary/<platform>/` inside the plugin.

**Experimental** — Engine testing is pending. The required `uplink-ffi` library is missing from the current SDK checkout. Native voice supports loopback only.
