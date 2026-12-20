// Uplink for a game: one key on one hub, held by the game instance, polled every tick on the game thread.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "UplinkTypes.h"
#include "UplinkSubsystem.generated.h"

struct uplink_client;
class IUplinkPlayerKeyStore;
class FUplinkPlayerIdentity;

/**
 * The native client, shared with the audio thread: speakers pull and the microphone pushes through it, under its lock,
 * so neither reaches a client that has been freed.
 */
class UPLINK_API FUplinkClientHandle
{
public:
	~FUplinkClientHandle();

	/** The client, for the game thread. Null before Create or after Free. */
	uplink_client* Get() const { return Client; }

	void Set(uplink_client* InClient);
	void Free();

	// Any thread.
	void PushMicrophone(uint64 Space, const float* Samples, int32 Frames, int32 Rate);
	int32 PullSpeaker(uint64 Space, const char* MemberIdUtf8, float* Out, int32 Frames, int32 Rate);
	float SpeakerLevel(uint64 Space, const char* MemberIdUtf8);

private:
	FCriticalSection Lock;
	uplink_client* Client = nullptr;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUplinkEventSignature, const FUplinkEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUplinkConnectedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUplinkDisconnectedSignature, const FString&, Reason, int32, Code);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUplinkSpaceJoinedSignature, int64, Space, const FString&, Link);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUplinkSpaceLeftSignature, int64, Space, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUplinkMemberSignature, int64, Space, const FString&, MemberId, const FString&, Name);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUplinkTalkingSignature, int64, Space, const FString&, MemberId, bool, bTalking);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUplinkCallLeftSignature, int64, Space, const FString&, Reason);

/**
 * Uplink's text and voice chat. Get it from any Blueprint with "Get Uplink Subsystem" (Get Game Instance Subsystem),
 * call Connect, then make or join spaces. Every event is broadcast from its tick, on the game thread: the library never
 * calls into the game.
 */
UCLASS()
class UPLINK_API UUplinkSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	/** Uplink's own hub. */
	static const TCHAR* DefaultHub;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	// Never for the class default object, which is made too and must not tick.
	virtual ETickableTickType GetTickableTickType() const override
	{
		return HasAnyFlags(RF_ClassDefaultObject) ? ETickableTickType::Never : ETickableTickType::Conditional;
	}
	virtual bool IsTickable() const override { return bInitialized; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual bool IsTickableInEditor() const override { return false; }
	virtual TStatId GetStatId() const override;

	/** The subsystem of the first game instance there is: for console commands. */
	static UUplinkSubsystem* Find();

	/** The shared handle, for the voice components' audio. */
	TSharedPtr<FUplinkClientHandle, ESPMode::ThreadSafe> Handle() const { return Native; }

	// --- the client ------------------------------------------------------------------------------------------------

	/** Use a key supplied by your protected store. The plugin never writes it to disk. */
	UFUNCTION(BlueprintCallable, Category = "Uplink")
	bool SetKey(const FString& SecretHex, const FString& Device = TEXT("Unreal"));

	/** Default on a new install. Creates a fresh identity for this game instance only. */
	UFUNCTION(BlueprintCallable, Category = "Uplink")
	bool StartSession();

	/** Release the client. Choose a player or call StartSession before connecting again. */
	UFUNCTION(BlueprintCallable, Category = "Uplink")
	void SignOut();

	/** Use the game's protected player store. Migrate only after confirming ownership of the old file. */
	bool SelectPlayer(const FString& Player, IUplinkPlayerKeyStore& Store, bool bMigrateLegacy = false);

	/** A new key's secret: the player's identity. */
	UFUNCTION(BlueprintCallable, Category = "Uplink")
	static FString GenerateKey();

	/** Connects to a hub (wss://satellite.im/hub, or ws://127.0.0.1:8811/hub for a relay on this machine). OnConnected or OnDisconnected follows. */
	UFUNCTION(BlueprintCallable, Category = "Uplink")
	bool Connect(const FString& HubUrl = TEXT("wss://satellite.im/hub"));

	UFUNCTION(BlueprintPure, Category = "Uplink")
	bool IsConnected() const;

	/** This player's id on the hub (32 hex digits). */
	UFUNCTION(BlueprintPure, Category = "Uplink")
	FString GetId() const;

	/** What went wrong last, where a call answered false or 0. */
	UFUNCTION(BlueprintPure, Category = "Uplink")
	FString GetLastError() const { return LastError; }

	// --- spaces and chat -------------------------------------------------------------------------------------------

	/** Makes a space owned by this key and joins it, writing as Name. 0 where it couldn't; OnSpaceJoined follows with its link. */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Chat")
	int64 CreateSpace(const FString& Title, EUplinkSpaceKind Kind, const FString& Name);

	/** Joins a space by its link. OnSpaceJoined, or OnSpaceLeft with why, follows. */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Chat")
	int64 JoinSpace(const FString& Link, const FString& Name);

	UFUNCTION(BlueprintCallable, Category = "Uplink|Chat")
	bool LeaveSpace(int64 Space);

	UFUNCTION(BlueprintPure, Category = "Uplink|Chat")
	FString GetSpaceLink(int64 Space) const;

	UFUNCTION(BlueprintCallable, Category = "Uplink|Chat")
	bool SetName(int64 Space, const FString& Name);

	/** Sends a message; it comes back through OnMessage (bMine), or OnSendFailed. ReplyTo: a message id, or empty. */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Chat")
	bool SendChatMessage(int64 Space, const FString& Text, const FString& ReplyTo = TEXT(""));

	/** Edits one of this player's own messages. False (and why in GetLastError) where the automod would block the new words. */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Chat")
	bool EditMessage(int64 Space, const FString& MessageId, const FString& Text);

	UFUNCTION(BlueprintCallable, Category = "Uplink|Chat")
	bool DeleteMessage(int64 Space, const FString& MessageId);

	UFUNCTION(BlueprintCallable, Category = "Uplink|Chat")
	bool SetTyping(int64 Space, bool bTyping);

	/** Whether this player may review what the automod holds (the space's owner, and whoever may manage messages). */
	UFUNCTION(BlueprintPure, Category = "Uplink|Chat")
	bool MayReview(int64 Space) const;

	/** Lets a message the automod held through. */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Chat")
	bool ApproveMessage(int64 Space, const FString& MessageId);

	// --- members ---------------------------------------------------------------------------------------------------

	UFUNCTION(BlueprintCallable, Category = "Uplink|Members")
	TArray<FUplinkMember> GetMembers(int64 Space);

	/** Blocks someone for this player in every space: their messages and sound. Kept only while the game runs. */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Members")
	bool Block(const FString& MemberId, bool bBlock = true);

	/** Mutes someone's sound for this player alone. */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Members")
	bool MuteMember(int64 Space, const FString& MemberId, bool bMute = true);

	/** Mutes someone in the space's call for everyone (the owner and admins). */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Members")
	bool MuteForEveryone(int64 Space, const FString& MemberId, bool bMute = true);

	UFUNCTION(BlueprintCallable, Category = "Uplink|Members")
	bool Ban(int64 Space, const FString& MemberId, bool bBan = true);

	// --- voice -----------------------------------------------------------------------------------------------------

	/** Comes into the space's call. OnCallJoined, or OnCallLeft with why, follows. */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Voice")
	bool JoinCall(int64 Space, bool bMuted = false);

	UFUNCTION(BlueprintCallable, Category = "Uplink|Voice")
	bool LeaveCall(int64 Space);

	UFUNCTION(BlueprintCallable, Category = "Uplink|Voice")
	bool SetMuted(int64 Space, bool bMuted);

	/** With push-to-talk on, the microphone goes only while SetTalkKey holds it down. */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Voice")
	bool SetPushToTalk(int64 Space, bool bOn);

	UFUNCTION(BlueprintCallable, Category = "Uplink|Voice")
	bool SetTalkKey(int64 Space, bool bDown);

	/** Whether someone (this player's own id too) is talking now. */
	UFUNCTION(BlueprintPure, Category = "Uplink|Voice")
	bool IsTalking(int64 Space, const FString& MemberId) const;

	/** Testing: plays this player's own microphone back as a speaker under their own id. */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Voice")
	bool SetLoopback(int64 Space, bool bOn);

	// --- events ----------------------------------------------------------------------------------------------------

	/** Every event, as it is polled. */
	UPROPERTY(BlueprintAssignable, Category = "Uplink") FUplinkEventSignature OnEvent;
	UPROPERTY(BlueprintAssignable, Category = "Uplink") FUplinkConnectedSignature OnConnected;
	/** The connection failed or closed. Every space was left with it: join them again after Connect. */
	UPROPERTY(BlueprintAssignable, Category = "Uplink") FUplinkDisconnectedSignature OnDisconnected;
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Chat") FUplinkSpaceJoinedSignature OnSpaceJoined;
	/** A space couldn't be joined, or was left: put out, banned, or the connection closed. */
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Chat") FUplinkSpaceLeftSignature OnSpaceLeft;
	/** A message, new or caught up on; this player's own too (bMine). bHeld where the automod holds it. */
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Chat") FUplinkEventSignature OnMessage;
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Chat") FUplinkEventSignature OnMessageEdited;
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Chat") FUplinkEventSignature OnMessageDeleted;
	/** The automod held someone's message: only moderators see it, and may ApproveMessage it. */
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Chat") FUplinkEventSignature OnMessageHeld;
	/** A send failed; AutomodAction is Block, with AutomodCategory, where the automod blocked it. */
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Chat") FUplinkEventSignature OnSendFailed;
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Chat") FUplinkEventSignature OnTyping;
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Members") FUplinkMemberSignature OnMemberJoined;
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Members") FUplinkMemberSignature OnMemberLeft;
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Voice") FUplinkSpaceJoinedSignature OnCallJoined;
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Voice") FUplinkCallLeftSignature OnCallLeft;
	/** Someone came into a call: a speaker to place (UUplinkVoiceComponent does it). */
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Voice") FUplinkMemberSignature OnCallMemberJoined;
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Voice") FUplinkMemberSignature OnCallMemberLeft;
	UPROPERTY(BlueprintAssignable, Category = "Uplink|Voice") FUplinkTalkingSignature OnTalking;

	/** The same events, for C++ that isn't a UObject (no Blueprint binding). */
	DECLARE_MULTICAST_DELEGATE_OneParam(FNativeEvent, const FUplinkEvent&);
	FNativeEvent OnNativeEvent;

private:
	bool Ok(int32 Result);
	bool EnsureClient();
	void Raise(const FUplinkEvent& Event);

	TSharedPtr<FUplinkClientHandle, ESPMode::ThreadSafe> Native;
	TSharedPtr<FUplinkPlayerIdentity> Identity;
	FString LastError;
	FString Device = TEXT("Unreal");
	bool bInitialized = false;
};
