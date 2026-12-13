// The prebuilt native library (uplink-sdk's ffi/, built with `cargo build -p uplink-ffi --release`), one folder per
// platform. Where a platform's library isn't there yet, UPLINK_HAS_LIBRARY is 0 and the plugin builds without it, logging
// that it can't connect: so a project opens before the library is put in.

using System.IO;
using UnrealBuildTool;

public class UplinkLibrary : ModuleRules
{
	public UplinkLibrary(ReadOnlyTargetRules Target) : base(Target)
	{
		Type = ModuleType.External;
		PublicSystemIncludePaths.Add(Path.Combine(ModuleDirectory, "include"));

		bool Has = false;
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			string Dir = Path.Combine(ModuleDirectory, "Win64");
			string Lib = Path.Combine(Dir, "uplink.dll.lib");
			string Dll = Path.Combine(Dir, "uplink.dll");
			Has = File.Exists(Lib) && File.Exists(Dll);
			if (Has)
			{
				PublicAdditionalLibraries.Add(Lib);
				// Loaded by FUplinkModule::StartupModule from the binaries folder, where it is copied.
				PublicDelayLoadDLLs.Add("uplink.dll");
				RuntimeDependencies.Add("$(BinaryOutputDir)/uplink.dll", Dll);
			}
		}
		else if (Target.Platform == UnrealTargetPlatform.Mac)
		{
			string Dylib = Path.Combine(ModuleDirectory, "Mac", "libuplink.dylib");
			Has = File.Exists(Dylib);
			if (Has)
			{
				PublicAdditionalLibraries.Add(Dylib);
				RuntimeDependencies.Add("$(BinaryOutputDir)/libuplink.dylib", Dylib);
			}
		}
		else if (Target.Platform == UnrealTargetPlatform.Linux)
		{
			string So = Path.Combine(ModuleDirectory, "Linux", "libuplink.so");
			Has = File.Exists(So);
			if (Has)
			{
				PublicAdditionalLibraries.Add(So);
				RuntimeDependencies.Add("$(BinaryOutputDir)/libuplink.so", So);
			}
		}
		else if (Target.Platform == UnrealTargetPlatform.IOS)
		{
			string A = Path.Combine(ModuleDirectory, "IOS", "libuplink.a");
			Has = File.Exists(A);
			if (Has)
			{
				PublicAdditionalLibraries.Add(A);
				PublicFrameworks.AddRange(new string[] { "Security", "SystemConfiguration" });
			}
		}
		else if (Target.Platform == UnrealTargetPlatform.Android)
		{
			// Packaging the .so into the APK needs an UPL file too: not written yet (TESTING.md).
			string So = Path.Combine(ModuleDirectory, "Android", "arm64-v8a", "libuplink.so");
			Has = File.Exists(So);
			if (Has)
			{
				PublicAdditionalLibraries.Add(So);
			}
		}
		PublicDefinitions.Add("UPLINK_HAS_LIBRARY=" + (Has ? "1" : "0"));
	}
}
