// The module: loads the native library at start (Windows and the Mac delay-load it), and the console commands that
// are the plugin's sample, since a plugin's Blueprints can't be written by hand: Uplink.Connect, Uplink.Create,
// Uplink.Join, Uplink.Say, Uplink.Members, Uplink.Call, Uplink.Hangup, Uplink.Mute, Uplink.PushToTalk, Uplink.Talk,
// Uplink.Loopback, Uplink.Block, Uplink.Link. What happens is shown on screen and in the log.

#include "Modules/ModuleManager.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformProcess.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "UplinkLib.h"
#include "UplinkSubsystem.h"
#include "UplinkVoiceComponent.h"

class FUplinkModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
#if UPLINK_HAS_LIBRARY && (PLATFORM_WINDOWS || PLATFORM_MAC || PLATFORM_LINUX)
#if PLATFORM_WINDOWS
		const TCHAR* File = TEXT("uplink.dll");
		const TCHAR* Folder = TEXT("Win64");
#elif PLATFORM_MAC
		const TCHAR* File = TEXT("libuplink.dylib");
		const TCHAR* Folder = TEXT("Mac");
#else
		const TCHAR* File = TEXT("libuplink.so");
		const TCHAR* Folder = TEXT("Linux");
#endif
		// Where RuntimeDependencies copied it (next to the binaries), else the plugin's own copy.
		TArray<FString> Tries;
		Tries.Add(FPaths::Combine(FPlatformProcess::GetModulesDirectory(), File));
		if (TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("Uplink")))
			Tries.Add(FPaths::Combine(Plugin->GetBaseDir(), TEXT("Source/ThirdParty/UplinkLibrary"), Folder, File));
		for (const FString& Path : Tries)
		{
			if (!FPaths::FileExists(Path)) continue;
			Library = FPlatformProcess::GetDllHandle(*Path);
			if (Library)
			{
				UE_LOG(LogUplink, Log, TEXT("Uplink: loaded %s (ABI %u)"), *Path, uplink_abi_version());
				break;
			}
		}
		if (!Library) UE_LOG(LogUplink, Error, TEXT("Uplink: %s wasn't found or didn't load (looked beside the binaries and in the plugin)."), File);
#endif
	}

	virtual void ShutdownModule() override
	{
		if (Library) FPlatformProcess::FreeDllHandle(Library);
		Library = nullptr;
	}

private:
	void* Library = nullptr;
};

IMPLEMENT_MODULE(FUplinkModule, Uplink)

// --- the console sample ------------------------------------------------------------------------------------------------

namespace UplinkConsole
{
	int64 Space = 0;
	TWeakObjectPtr<UUplinkSubsystem> Bound;

	void Say(const FString& Line, const FColor& Color = FColor::Cyan)
	{
		UE_LOG(LogUplink, Display, TEXT("%s"), *Line);
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 12.f, Color, Line);
	}

	FString Short(const FString& Id)
	{
		return Id.Left(8);
	}

	void Shown(const FUplinkEvent& E)
	{
		switch (E.Type)
		{
		case EUplinkEventType::Connected: Say(TEXT("Uplink: connected")); break;
		case EUplinkEventType::Disconnected: Say(FString::Printf(TEXT("Uplink: disconnected: %s (%d)"), *E.Text, E.Code), FColor::Red); Space = 0; break;
		case EUplinkEventType::SpaceJoined: Say(FString::Printf(TEXT("Uplink: in the space. Its link (Uplink.Link copies it): %s"), *E.Link)); break;
		case EUplinkEventType::SpaceFailed:
		case EUplinkEventType::SpaceLeft: Say(FString::Printf(TEXT("Uplink: out of the space: %s"), *E.Text), FColor::Red); if (E.Space == Space) Space = 0; break;
		case EUplinkEventType::Message:
			Say(FString::Printf(TEXT("%s: %s%s"), *E.Name, *E.Text, E.bHeld ? *FString::Printf(TEXT("   [held by the automod: %s]"), *E.AutomodCategory) : TEXT("")),
				E.bMine ? FColor::White : FColor::Green);
			break;
		case EUplinkEventType::Held:
			Say(FString::Printf(TEXT("held: %s: %s [%s %s]   (Uplink.Approve %s)"), *E.Name, *E.Text, *E.AutomodCategory, *E.AutomodMatched, *E.MessageId), FColor::Orange);
			break;
		case EUplinkEventType::SendFailed:
			Say(E.AutomodAction == EUplinkAutomodAction::Block ? FString::Printf(TEXT("not sent: the automod blocked it (%s)"), *E.AutomodCategory)
															  : FString::Printf(TEXT("not sent: %s"), *E.Text), FColor::Red);
			break;
		case EUplinkEventType::Edited: Say(FString::Printf(TEXT("(edited) %s: %s"), *Short(E.MemberId), *E.Text)); break;
		case EUplinkEventType::Deleted: Say(FString::Printf(TEXT("(deleted a message by %s)"), *Short(E.MemberId))); break;
		case EUplinkEventType::MemberJoined: Say(FString::Printf(TEXT("%s (%s) is here"), *E.Name, *Short(E.MemberId))); break;
		case EUplinkEventType::MemberLeft: Say(FString::Printf(TEXT("%s left"), *Short(E.MemberId))); break;
		case EUplinkEventType::CallJoined: Say(TEXT("Uplink: in the call")); break;
		case EUplinkEventType::CallLeft: Say(FString::Printf(TEXT("Uplink: out of the call: %s"), *E.Text)); break;
		case EUplinkEventType::CallMemberJoined: Say(FString::Printf(TEXT("%s came into the call"), *Short(E.MemberId))); break;
		case EUplinkEventType::CallMemberLeft: Say(FString::Printf(TEXT("%s left the call"), *Short(E.MemberId))); break;
		case EUplinkEventType::Talking: Say(FString::Printf(TEXT("%s %s"), *Short(E.MemberId), E.bTalking ? TEXT("is talking") : TEXT("stopped")), FColor::Silver); break;
		case EUplinkEventType::CallMuted: Say(FString::Printf(TEXT("your microphone: %s%s"), E.bMuted ? TEXT("muted") : TEXT("on"), E.bSilenced ? TEXT(" (silenced by a moderator)") : TEXT(""))); break;
		default: break;
		}
	}

	UUplinkSubsystem* Get()
	{
		UUplinkSubsystem* S = UUplinkSubsystem::Find();
		if (!S)
		{
			Say(TEXT("Uplink: no game instance: press Play first"), FColor::Red);
			return nullptr;
		}
		if (Bound.Get() != S)
		{
			Bound = S;
			S->OnNativeEvent.AddStatic(&Shown);
		}
		return S;
	}

	bool InSpace()
	{
		if (Space) return true;
		Say(TEXT("Uplink: not in a space: Uplink.Create or Uplink.Join first"), FColor::Red);
		return false;
	}

	void Failed(UUplinkSubsystem* S, bool bOk)
	{
		if (!bOk) Say(FString::Printf(TEXT("Uplink: %s"), *S->GetLastError()), FColor::Red);
	}

	/** The voice component on the first local player's pawn, put there where it isn't. */
	UUplinkVoiceComponent* Voice(UUplinkSubsystem* S)
	{
		UGameInstance* GI = S->GetGameInstance();
		APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		AActor* Owner = Pawn ? static_cast<AActor*>(Pawn) : static_cast<AActor*>(PC);
		if (!Owner) return nullptr;
		UUplinkVoiceComponent* V = Owner->FindComponentByClass<UUplinkVoiceComponent>();
		if (!V)
		{
			V = NewObject<UUplinkVoiceComponent>(Owner, TEXT("UplinkVoice"));
			V->RegisterComponent();
		}
		return V;
	}

	FString Joined(const TArray<FString>& Args, int32 From = 0)
	{
		FString Out;
		for (int32 i = From; i < Args.Num(); ++i) Out += (i > From ? TEXT(" ") : TEXT("")) + Args[i];
		return Out;
	}

	FAutoConsoleCommand ConnectCmd(TEXT("Uplink.Connect"), TEXT("Uplink.Connect [hub]: connect (wss://satellite.im/hub, or ws://127.0.0.1:8811/hub)"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			if (UUplinkSubsystem* S = Get()) Failed(S, S->Connect(Args.Num() ? Args[0] : FString(UUplinkSubsystem::DefaultHub)));
		}));

	FAutoConsoleCommand CreateCmd(TEXT("Uplink.Create"), TEXT("Uplink.Create [title]: make a voice space and join it"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			UUplinkSubsystem* S = Get();
			if (!S) return;
			Space = S->CreateSpace(Args.Num() ? Joined(Args) : TEXT("Unreal sample"), EUplinkSpaceKind::Voice, TEXT("Unreal player"));
			Failed(S, Space != 0);
		}));

	FAutoConsoleCommand JoinCmd(TEXT("Uplink.Join"), TEXT("Uplink.Join <link> [name]: join a space by its link"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			UUplinkSubsystem* S = Get();
			if (!S || !Args.Num()) return;
			Space = S->JoinSpace(Args[0], Args.Num() > 1 ? Joined(Args, 1) : TEXT("Unreal player"));
			Failed(S, Space != 0);
		}));

	FAutoConsoleCommand SayCmd(TEXT("Uplink.Say"), TEXT("Uplink.Say <text>: send a message"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			UUplinkSubsystem* S = Get();
			if (S && InSpace()) Failed(S, S->SendChatMessage(Space, Joined(Args)));
		}));

	FAutoConsoleCommand ApproveCmd(TEXT("Uplink.Approve"), TEXT("Uplink.Approve <message id>: let a held message through"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			UUplinkSubsystem* S = Get();
			if (S && InSpace() && Args.Num()) Failed(S, S->ApproveMessage(Space, Args[0]));
		}));

	FAutoConsoleCommand LinkCmd(TEXT("Uplink.Link"), TEXT("Uplink.Link: show the space's link and copy it"),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			UUplinkSubsystem* S = Get();
			if (!S || !InSpace()) return;
			const FString Link = S->GetSpaceLink(Space);
			FPlatformApplicationMisc::ClipboardCopy(*Link);
			Say(FString::Printf(TEXT("Uplink: %s (copied)"), *Link));
		}));

	FAutoConsoleCommand MembersCmd(TEXT("Uplink.Members"), TEXT("Uplink.Members: who is in the space"),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			UUplinkSubsystem* S = Get();
			if (!S || !InSpace()) return;
			for (const FUplinkMember& M : S->GetMembers(Space))
				Say(FString::Printf(TEXT("%s %s · %s%s%s%s"), *M.Id, *M.Name, *M.Role, M.bInCall ? TEXT(" [in call]") : TEXT(""),
					M.bSilenced ? TEXT(" [silenced]") : TEXT(""), M.bBlocked ? TEXT(" [blocked]") : TEXT("")), FColor::Yellow);
		}));

	FAutoConsoleCommand BlockCmd(TEXT("Uplink.Block"), TEXT("Uplink.Block <member id> [0]: block (or unblock) someone"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			UUplinkSubsystem* S = Get();
			if (S && Args.Num()) Failed(S, S->Block(Args[0], Args.Num() < 2 || Args[1] != TEXT("0")));
		}));

	FAutoConsoleCommand MuteAllCmd(TEXT("Uplink.MuteAll"), TEXT("Uplink.MuteAll <member id> [0]: mute (or unmute) someone for everyone"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			UUplinkSubsystem* S = Get();
			if (S && InSpace() && Args.Num()) Failed(S, S->MuteForEveryone(Space, Args[0], Args.Num() < 2 || Args[1] != TEXT("0")));
		}));

	FAutoConsoleCommand CallCmd(TEXT("Uplink.Call"), TEXT("Uplink.Call: come into the space's call, with a voice component on your pawn"),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			UUplinkSubsystem* S = Get();
			if (!S || !InSpace()) return;
			if (!Voice(S)) Say(TEXT("Uplink: no player pawn or controller to put the voice on"), FColor::Red);
			Failed(S, S->JoinCall(Space, false));
		}));

	FAutoConsoleCommand HangupCmd(TEXT("Uplink.Hangup"), TEXT("Uplink.Hangup: leave the call"),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			UUplinkSubsystem* S = Get();
			if (S && InSpace()) Failed(S, S->LeaveCall(Space));
		}));

	FAutoConsoleCommand MuteCmd(TEXT("Uplink.Mute"), TEXT("Uplink.Mute [0]: mute (or unmute) your microphone"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			UUplinkSubsystem* S = Get();
			if (S && InSpace()) Failed(S, S->SetMuted(Space, !Args.Num() || Args[0] != TEXT("0")));
		}));

	FAutoConsoleCommand PttCmd(TEXT("Uplink.PushToTalk"), TEXT("Uplink.PushToTalk [0]: push-to-talk on (or off); Uplink.Talk 1/0 holds the key"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			UUplinkSubsystem* S = Get();
			if (S && InSpace()) Failed(S, S->SetPushToTalk(Space, !Args.Num() || Args[0] != TEXT("0")));
		}));

	FAutoConsoleCommand TalkCmd(TEXT("Uplink.Talk"), TEXT("Uplink.Talk 1|0: hold (or let go of) push-to-talk's key"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			UUplinkSubsystem* S = Get();
			if (!S || !InSpace()) return;
			if (UUplinkVoiceComponent* V = Voice(S)) V->SetTalkKeyDown(!Args.Num() || Args[0] != TEXT("0"));
		}));

	FAutoConsoleCommand LoopbackCmd(TEXT("Uplink.Loopback"), TEXT("Uplink.Loopback [0]: hear your own microphone from in front of you"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			UUplinkSubsystem* S = Get();
			if (!S || !InSpace()) return;
			if (UUplinkVoiceComponent* V = Voice(S)) V->SetLoopback(!Args.Num() || Args[0] != TEXT("0"));
		}));
}
