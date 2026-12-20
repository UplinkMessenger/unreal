#include "UplinkSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UplinkLib.h"
#include "UplinkPlayerIdentity.h"

DEFINE_LOG_CATEGORY(LogUplink);

const TCHAR* UUplinkSubsystem::DefaultHub = TEXT("wss://satellite.im/hub");

namespace
{
	FString Str(const char* P)
	{
		return P ? FString(UTF8_TO_TCHAR(P)) : FString();
	}

	FString KeyPath()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Uplink"), TEXT("key.txt"));
	}

	FUplinkEvent EventOf(const uplink_event& N)
	{
		FUplinkEvent E;
		E.Type = static_cast<EUplinkEventType>(N.type);
		E.Flags = static_cast<int32>(N.flags);
		E.Space = static_cast<int64>(N.space);
		E.MemberId = Str(N.member_id);
		E.Name = Str(N.name);
		E.MessageId = Str(N.message_id);
		E.Text = Str(N.text);
		E.ReplyTo = Str(N.reply_to);
		E.Link = Str(N.link);
		E.At = static_cast<int64>(N.at);
		E.EditedAt = static_cast<int64>(N.edited_at);
		E.Code = N.code;
		E.AutomodAction = static_cast<EUplinkAutomodAction>(N.automod_action);
		E.AutomodSeverity = static_cast<int32>(N.automod_severity);
		E.AutomodCategory = Str(N.automod_category);
		E.AutomodMatched = Str(N.automod_matched);
		E.bMine = (N.flags & UPLINK_FLAG_MINE) != 0;
		E.bSigned = (N.flags & UPLINK_FLAG_SIGNED) != 0;
		E.bEdited = (N.flags & UPLINK_FLAG_EDITED) != 0;
		E.bHeld = (N.flags & UPLINK_FLAG_HELD) != 0;
		E.bBanned = (N.flags & UPLINK_FLAG_BANNED) != 0;
		E.bTyping = (N.flags & UPLINK_FLAG_TYPING) != 0;
		E.bTalking = (N.flags & UPLINK_FLAG_TALKING) != 0;
		E.bMuted = (N.flags & UPLINK_FLAG_MUTED) != 0;
		E.bSilenced = (N.flags & UPLINK_FLAG_SILENCED) != 0;
		return E;
	}
}

// --- the shared handle -------------------------------------------------------------------------------------------------

FUplinkClientHandle::~FUplinkClientHandle()
{
	Free();
}

void FUplinkClientHandle::Set(uplink_client* InClient)
{
	FScopeLock L(&Lock);
	if (Client) uplink_client_free(Client);
	Client = InClient;
}

void FUplinkClientHandle::Free()
{
	FScopeLock L(&Lock);
	if (Client) uplink_client_free(Client);
	Client = nullptr;
}

void FUplinkClientHandle::PushMicrophone(uint64 Space, const float* Samples, int32 Frames, int32 Rate)
{
	FScopeLock L(&Lock);
	if (Client && Frames > 0) uplink_call_push_microphone(Client, Space, Samples, static_cast<size_t>(Frames), static_cast<uint32>(Rate));
}

int32 FUplinkClientHandle::PullSpeaker(uint64 Space, const char* MemberIdUtf8, float* Out, int32 Frames, int32 Rate)
{
	FScopeLock L(&Lock);
	if (!Client)
	{
		FMemory::Memzero(Out, sizeof(float) * Frames);
		return 0;
	}
	return static_cast<int32>(uplink_call_pull_speaker(Client, Space, MemberIdUtf8, Out, static_cast<size_t>(Frames), static_cast<uint32>(Rate)));
}

float FUplinkClientHandle::SpeakerLevel(uint64 Space, const char* MemberIdUtf8)
{
	FScopeLock L(&Lock);
	return Client ? uplink_call_speaker_level(Client, Space, MemberIdUtf8) : 0.f;
}

// --- the subsystem -----------------------------------------------------------------------------------------------------

void UUplinkSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Native = MakeShared<FUplinkClientHandle, ESPMode::ThreadSafe>();
	Identity = MakeShared<FUplinkPlayerIdentity>();
	bInitialized = true;
#if !UPLINK_HAS_LIBRARY
	UE_LOG(LogUplink, Error, TEXT("Uplink was built without its native library: put it in the plugin's Source/ThirdParty/UplinkLibrary/<platform> and rebuild (TESTING.md)."));
#else
	if (uplink_abi_version() != UPLINK_ABI_VERSION)
		UE_LOG(LogUplink, Error, TEXT("Uplink's native library is ABI %u; this plugin wants %d."), uplink_abi_version(), UPLINK_ABI_VERSION);
#endif
}

void UUplinkSubsystem::Deinitialize()
{
	bInitialized = false;
	if (Native) Native->Free();
	Super::Deinitialize();
}

TStatId UUplinkSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUplinkSubsystem, STATGROUP_Tickables);
}

UUplinkSubsystem* UUplinkSubsystem::Find()
{
	if (!GEngine) return nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (UGameInstance* GI = Context.OwningGameInstance)
			if (UUplinkSubsystem* S = GI->GetSubsystem<UUplinkSubsystem>()) return S;
	}
	return nullptr;
}

bool UUplinkSubsystem::Ok(int32 Result)
{
	if (Result == UPLINK_OK) return true;
	LastError = Str(uplink_last_error());
	UE_LOG(LogUplink, Warning, TEXT("Uplink: %s (%d)"), *LastError, Result);
	return false;
}

FString UUplinkSubsystem::GenerateKey()
{
	char Buf[65] = {};
	if (uplink_keys_generate(Buf, sizeof Buf) != UPLINK_OK) return FString();
	return Str(Buf);
}

bool UUplinkSubsystem::SetKey(const FString& SecretHex, const FString& InDevice)
{
	SignOut();
	uplink_client* C = nullptr;
	if (!Ok(uplink_client_new(TCHAR_TO_UTF8(*SecretHex), TCHAR_TO_UTF8(*InDevice), &C))) return false;
	Device = InDevice;
	Native->Set(C);
	return true;
}

void UUplinkSubsystem::SignOut()
{
	if (Identity) Identity->SignOut();
	if (Native) Native->Free();
}

bool UUplinkSubsystem::StartSession()
{
	SignOut();
	const FString Secret = GenerateKey();
	if (Secret.IsEmpty())
	{
		LastError = TEXT("Could not create an Uplink session.");
		return false;
	}
	return SetKey(Secret, Device);
}

bool UUplinkSubsystem::SelectPlayer(const FString& Player, IUplinkPlayerKeyStore& Store, bool bMigrateLegacy)
{
	SignOut();
	const FString Path = KeyPath();
	const bool bHasLegacy = IFileManager::Get().FileExists(*Path);
	FString Legacy;
	if (bMigrateLegacy)
	{
		if (!bHasLegacy || !FFileHelper::LoadFileToString(Legacy, *Path))
		{
			LastError = TEXT("Could not read the prior Uplink identity.");
			return false;
		}
		Legacy.TrimStartAndEndInline();
	}
	auto Valid = [](const FString& Value)
	{
		char Id[33] = {};
		return Value.Len() == 64 && uplink_keys_id(TCHAR_TO_UTF8(*Value), Id, sizeof Id) == UPLINK_OK;
	};
	FString Secret;
	if (Player.TrimStartAndEnd().IsEmpty() || !Identity->Select(Store, Player, bMigrateLegacy ? &Legacy : nullptr,
		bHasLegacy, [] { return UUplinkSubsystem::GenerateKey(); }, Valid, Secret))
	{
		LastError = TEXT("Check the protected store, player id and prior Uplink identity. No guest session was started.");
		return false;
	}
	if (!SetKey(Secret, Device)) return false;
	if (bMigrateLegacy && !IFileManager::Get().Delete(*Path, true))
	{
		SignOut();
		LastError = TEXT("The protected key was saved. Retry migration to remove the prior key file.");
		return false;
	}
	return true;
}

bool UUplinkSubsystem::EnsureClient()
{
	if (Native->Get()) return true;
	if (Identity->CanStartGuest(IFileManager::Get().FileExists(*KeyPath()))) return StartSession();
	LastError = TEXT("Select an Uplink player, migrate the prior key or explicitly start a session.");
	return false;
}

bool UUplinkSubsystem::Connect(const FString& HubUrl)
{
	if (!EnsureClient()) return false;
	return Ok(uplink_connect(Native->Get(), TCHAR_TO_UTF8(*HubUrl)));
}

bool UUplinkSubsystem::IsConnected() const
{
	return Native && Native->Get() && uplink_connected(Native->Get()) != 0;
}

FString UUplinkSubsystem::GetId() const
{
	return Native && Native->Get() ? Str(uplink_client_id(Native->Get())) : FString();
}

void UUplinkSubsystem::Tick(float DeltaTime)
{
	uplink_client* C = Native ? Native->Get() : nullptr;
	if (!C) return;
	uplink_event N;
	// At most so many a frame, so a flood of catching up doesn't stall one.
	for (int32 i = 0; i < 256 && uplink_poll(C, &N); ++i)
	{
		Raise(EventOf(N));
		// A handler may have freed the client (SetKey).
		if (Native->Get() != C) return;
	}
}

void UUplinkSubsystem::Raise(const FUplinkEvent& E)
{
	OnNativeEvent.Broadcast(E);
	OnEvent.Broadcast(E);
	switch (E.Type)
	{
	case EUplinkEventType::Connected: OnConnected.Broadcast(); break;
	case EUplinkEventType::Disconnected: OnDisconnected.Broadcast(E.Text, E.Code); break;
	case EUplinkEventType::SpaceJoined: OnSpaceJoined.Broadcast(E.Space, E.Link); break;
	case EUplinkEventType::SpaceFailed:
	case EUplinkEventType::SpaceLeft: OnSpaceLeft.Broadcast(E.Space, E.Text); break;
	case EUplinkEventType::Message: OnMessage.Broadcast(E); break;
	case EUplinkEventType::Edited: OnMessageEdited.Broadcast(E); break;
	case EUplinkEventType::Deleted: OnMessageDeleted.Broadcast(E); break;
	case EUplinkEventType::Held: OnMessageHeld.Broadcast(E); break;
	case EUplinkEventType::SendFailed: OnSendFailed.Broadcast(E); break;
	case EUplinkEventType::Typing: OnTyping.Broadcast(E); break;
	case EUplinkEventType::MemberJoined: OnMemberJoined.Broadcast(E.Space, E.MemberId, E.Name); break;
	case EUplinkEventType::MemberLeft: OnMemberLeft.Broadcast(E.Space, E.MemberId, E.Name); break;
	case EUplinkEventType::CallJoined: OnCallJoined.Broadcast(E.Space, E.Link); break;
	case EUplinkEventType::CallLeft: OnCallLeft.Broadcast(E.Space, E.Text); break;
	case EUplinkEventType::CallMemberJoined: OnCallMemberJoined.Broadcast(E.Space, E.MemberId, E.Name); break;
	case EUplinkEventType::CallMemberLeft: OnCallMemberLeft.Broadcast(E.Space, E.MemberId, E.Name); break;
	case EUplinkEventType::Talking: OnTalking.Broadcast(E.Space, E.MemberId, E.bTalking); break;
	default: break;
	}
}

// --- spaces and chat ---------------------------------------------------------------------------------------------------

#define UPLINK_CLIENT_OR(Fail) \
	uplink_client* C = Native ? Native->Get() : nullptr; \
	if (!C) { LastError = TEXT("not connected: call Connect first"); return Fail; }

int64 UUplinkSubsystem::CreateSpace(const FString& Title, EUplinkSpaceKind Kind, const FString& Name)
{
	UPLINK_CLIENT_OR(0)
	uplink_space S = 0;
	return Ok(uplink_space_create(C, TCHAR_TO_UTF8(*Title), static_cast<uint32_t>(Kind), TCHAR_TO_UTF8(*Name), &S)) ? static_cast<int64>(S) : 0;
}

int64 UUplinkSubsystem::JoinSpace(const FString& Link, const FString& Name)
{
	UPLINK_CLIENT_OR(0)
	uplink_space S = 0;
	return Ok(uplink_space_join(C, TCHAR_TO_UTF8(*Link), TCHAR_TO_UTF8(*Name), &S)) ? static_cast<int64>(S) : 0;
}

bool UUplinkSubsystem::LeaveSpace(int64 Space)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_space_leave(C, static_cast<uplink_space>(Space)));
}

FString UUplinkSubsystem::GetSpaceLink(int64 Space) const
{
	uplink_client* C = Native ? Native->Get() : nullptr;
	if (!C) return FString();
	size_t Needed = 0;
	uplink_space_link(C, static_cast<uplink_space>(Space), nullptr, 0, &Needed);
	if (Needed == 0) return FString();
	TArray<char> Buf;
	Buf.SetNumZeroed(static_cast<int32>(Needed));
	if (uplink_space_link(C, static_cast<uplink_space>(Space), Buf.GetData(), Needed, &Needed) != UPLINK_OK) return FString();
	return Str(Buf.GetData());
}

bool UUplinkSubsystem::SetName(int64 Space, const FString& Name)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_set_name(C, static_cast<uplink_space>(Space), TCHAR_TO_UTF8(*Name)));
}

bool UUplinkSubsystem::SendChatMessage(int64 Space, const FString& Text, const FString& ReplyTo)
{
	UPLINK_CLIENT_OR(false)
	FTCHARToUTF8 T(*Text);
	FTCHARToUTF8 R(*ReplyTo);
	return Ok(uplink_send(C, static_cast<uplink_space>(Space), T.Get(), ReplyTo.IsEmpty() ? nullptr : R.Get()));
}

bool UUplinkSubsystem::EditMessage(int64 Space, const FString& MessageId, const FString& Text)
{
	UPLINK_CLIENT_OR(false)
	FTCHARToUTF8 Id(*MessageId);
	FTCHARToUTF8 T(*Text);
	return Ok(uplink_edit(C, static_cast<uplink_space>(Space), Id.Get(), T.Get()));
}

bool UUplinkSubsystem::DeleteMessage(int64 Space, const FString& MessageId)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_delete(C, static_cast<uplink_space>(Space), TCHAR_TO_UTF8(*MessageId)));
}

bool UUplinkSubsystem::SetTyping(int64 Space, bool bTyping)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_typing(C, static_cast<uplink_space>(Space), bTyping ? 1 : 0));
}

bool UUplinkSubsystem::MayReview(int64 Space) const
{
	uplink_client* C = Native ? Native->Get() : nullptr;
	return C && uplink_may_review(C, static_cast<uplink_space>(Space)) != 0;
}

bool UUplinkSubsystem::ApproveMessage(int64 Space, const FString& MessageId)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_approve(C, static_cast<uplink_space>(Space), TCHAR_TO_UTF8(*MessageId)));
}

// --- members -----------------------------------------------------------------------------------------------------------

TArray<FUplinkMember> UUplinkSubsystem::GetMembers(int64 Space)
{
	TArray<FUplinkMember> Out;
	uplink_client* C = Native ? Native->Get() : nullptr;
	if (!C) return Out;
	const size_t N = uplink_member_count(C, static_cast<uplink_space>(Space));
	for (size_t i = 0; i < N; ++i)
	{
		uplink_member M;
		if (uplink_member_at(C, static_cast<uplink_space>(Space), i, &M) != UPLINK_OK) continue;
		FUplinkMember& O = Out.AddDefaulted_GetRef();
		O.Id = Str(M.id);
		O.Name = Str(M.name);
		O.Role = Str(M.role);
		O.bInCall = M.in_call != 0;
		O.bBlocked = M.blocked != 0;
		O.bMutedHere = (M.flags & UPLINK_FLAG_MUTED) != 0;
		O.bSilenced = (M.flags & UPLINK_FLAG_SILENCED) != 0;
		O.bBanned = (M.flags & UPLINK_FLAG_BANNED) != 0;
		O.bTalking = (M.flags & UPLINK_FLAG_TALKING) != 0;
	}
	return Out;
}

bool UUplinkSubsystem::Block(const FString& MemberId, bool bBlock)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_block(C, TCHAR_TO_UTF8(*MemberId), bBlock ? 1 : 0));
}

bool UUplinkSubsystem::MuteMember(int64 Space, const FString& MemberId, bool bMute)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_mute_member(C, static_cast<uplink_space>(Space), TCHAR_TO_UTF8(*MemberId), bMute ? 1 : 0));
}

bool UUplinkSubsystem::MuteForEveryone(int64 Space, const FString& MemberId, bool bMute)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_mute_for_everyone(C, static_cast<uplink_space>(Space), TCHAR_TO_UTF8(*MemberId), bMute ? 1 : 0));
}

bool UUplinkSubsystem::Ban(int64 Space, const FString& MemberId, bool bBan)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_ban(C, static_cast<uplink_space>(Space), TCHAR_TO_UTF8(*MemberId), bBan ? 1 : 0));
}

// --- voice -------------------------------------------------------------------------------------------------------------

bool UUplinkSubsystem::JoinCall(int64 Space, bool bMuted)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_call_join(C, static_cast<uplink_space>(Space), bMuted ? 1 : 0));
}

bool UUplinkSubsystem::LeaveCall(int64 Space)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_call_leave(C, static_cast<uplink_space>(Space)));
}

bool UUplinkSubsystem::SetMuted(int64 Space, bool bMuted)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_call_set_muted(C, static_cast<uplink_space>(Space), bMuted ? 1 : 0));
}

bool UUplinkSubsystem::SetPushToTalk(int64 Space, bool bOn)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_call_set_push_to_talk(C, static_cast<uplink_space>(Space), bOn ? 1 : 0));
}

bool UUplinkSubsystem::SetTalkKey(int64 Space, bool bDown)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_call_set_talk_key(C, static_cast<uplink_space>(Space), bDown ? 1 : 0));
}

bool UUplinkSubsystem::IsTalking(int64 Space, const FString& MemberId) const
{
	uplink_client* C = Native ? Native->Get() : nullptr;
	return C && uplink_call_talking(C, static_cast<uplink_space>(Space), TCHAR_TO_UTF8(*MemberId)) != 0;
}

bool UUplinkSubsystem::SetLoopback(int64 Space, bool bOn)
{
	UPLINK_CLIENT_OR(false)
	return Ok(uplink_call_set_loopback(C, static_cast<uplink_space>(Space), bOn ? 1 : 0));
}

#undef UPLINK_CLIENT_OR
