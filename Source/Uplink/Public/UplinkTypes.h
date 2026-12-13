// What Blueprints see of Uplink: spaces by handle, messages, members, and the automod's verdicts.
#pragma once

#include "CoreMinimal.h"
#include "UplinkTypes.generated.h"

UPLINK_API DECLARE_LOG_CATEGORY_EXTERN(LogUplink, Log, All);

/** What a space is for (uplink.h, uplink_space_kind). */
UENUM(BlueprintType)
enum class EUplinkSpaceKind : uint8
{
	/** Chat and a call. */
	Voice = 0,
	/** Chat only. */
	Text = 1,
	/** A call you walk around in, with chat. */
	Open = 2,
};

/** The automod's verdict, as uplink-core reads it. */
UENUM(BlueprintType)
enum class EUplinkAutomodAction : uint8
{
	Allow = 0,
	Hold = 1,
	Block = 2,
};

/** uplink_event_type. */
UENUM(BlueprintType)
enum class EUplinkEventType : uint8
{
	None = 0,
	Connected = 1,
	Disconnected = 2,
	SpaceJoined = 3,
	SpaceFailed = 4,
	SpaceLeft = 5,
	Message = 6,
	Edited = 7,
	Deleted = 8,
	Held = 9,
	Released = 10,
	SendFailed = 11,
	MemberJoined = 12,
	MemberLeft = 13,
	Typing = 14,
	Roster = 15,
	CallJoined = 16,
	CallLeft = 17,
	CallMemberJoined = 18,
	CallMemberLeft = 19,
	CallMember = 20,
	Talking = 21,
	CallMuted = 22,
};

/** One event, as the library handed it over (uplink_event). */
USTRUCT(BlueprintType)
struct UPLINK_API FUplinkEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Uplink") EUplinkEventType Type = EUplinkEventType::None;
	/** UPLINK_FLAG_*: the booleans below say the same. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") int32 Flags = 0;
	/** The space it happened in; 0 for the client's own. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") int64 Space = 0;
	/** Who: a message's writer, a member, a speaker. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") FString MemberId;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") FString MessageId;
	/** A message's words, or what went wrong. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") FString Text;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") FString ReplyTo;
	/** On SpaceJoined: the space's link, to hand to others. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") FString Link;
	/** Milliseconds since 1970: when a message was written. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") int64 At = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") int64 EditedAt = 0;
	/** On Disconnected: the hub's close code, or 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") int32 Code = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") EUplinkAutomodAction AutomodAction = EUplinkAutomodAction::Allow;
	/** 0 to 4. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") int32 AutomodSeverity = 0;
	/** The worst reason's: slur, hate, threat, selfharm, harassment, sexual, profanity, spam, custom. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") FString AutomodCategory;
	/** The word found, its middle letters hidden. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") FString AutomodMatched;

	/** This client wrote it. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bMine = false;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bSigned = false;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bEdited = false;
	/** The automod holds it: the others don't see it until a moderator lets it through. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bHeld = false;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bBanned = false;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bTyping = false;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bTalking = false;
	/** They said they are muted (on CallMuted: this client is). */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bMuted = false;
	/** Muted for everyone by a moderator, or their role may not speak. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bSilenced = false;
};

/** Someone in a space, as of UUplinkSubsystem::GetMembers. */
USTRUCT(BlueprintType)
struct UPLINK_API FUplinkMember
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Uplink") FString Id;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") FString Name;
	/** The roster's role id: owner, admin, moderator, member, listener… */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") FString Role;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bInCall = false;
	/** Blocked by this client. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bBlocked = false;
	/** Muted by this client alone. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bMutedHere = false;
	/** Muted for everyone, or their role may not speak. */
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bSilenced = false;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bBanned = false;
	UPROPERTY(BlueprintReadOnly, Category = "Uplink") bool bTalking = false;
};
