// Voice: each player in a call as a spatialised sound, and the microphone from Unreal's audio capture.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "UplinkTypes.h"
#include "UplinkVoiceComponent.generated.h"

class FUplinkClientHandle;
class UUplinkSubsystem;
struct FUplinkMicrophone;

/**
 * One player's voice as a sound: float PCM pulled from the library on the audio render thread, as USynthSound does.
 * Made by UUplinkSpeakerComponent; not for use on its own.
 */
UCLASS()
class UPLINK_API UUplinkVoiceSound : public USoundWaveProcedural
{
	GENERATED_BODY()

public:
	void Setup(TSharedPtr<FUplinkClientHandle, ESPMode::ThreadSafe> InHandle, uint64 InSpace, const FString& InMemberId);

	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;
	virtual Audio::EAudioMixerStreamDataFormat::Type GetGeneratedPCMDataFormat() const override;

	static constexpr int32 Rate = 48000;

private:
	// Set before the sound plays, read on the audio thread after.
	TSharedPtr<FUplinkClientHandle, ESPMode::ThreadSafe> Handle;
	uint64 Space = 0;
	TArray<char> MemberIdUtf8;
};

/**
 * One player's voice, placed where this component is: attach it to their pawn. Spatialised with its attenuation
 * settings (a default falloff where none is given), as any sound.
 */
UCLASS(ClassGroup = (Uplink), meta = (BlueprintSpawnableComponent))
class UPLINK_API UUplinkSpeakerComponent : public UAudioComponent
{
	GENERATED_BODY()

public:
	UUplinkSpeakerComponent();

	/** Plays MemberId's voice in Space's call from here. */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Voice")
	void BindSpeaker(int64 InSpace, const FString& InMemberId);

	UFUNCTION(BlueprintCallable, Category = "Uplink|Voice")
	void UnbindSpeaker();

	/** How loud they were lately, 0 to 1. */
	UFUNCTION(BlueprintPure, Category = "Uplink|Voice")
	float GetVoiceLevel() const;

	UPROPERTY(BlueprintReadOnly, Category = "Uplink|Voice")
	int64 Space = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Uplink|Voice")
	FString MemberId;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UUplinkVoiceSound> VoiceSound;

	TSharedPtr<FUplinkClientHandle, ESPMode::ThreadSafe> Handle;
	TArray<char> MemberIdUtf8;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUplinkSpeakerSignature, UUplinkSpeakerComponent*, Speaker, const FString&, MemberId);

/**
 * A call's voice for this player: put it on the local player's pawn (or any actor). For everyone who comes into a call
 * it makes a UUplinkSpeakerComponent, attached where GetSpeakerParent answers (their pawn, say), and takes it away when
 * they go. It also opens the microphone (Unreal's audio capture) while this player is in a call, with push-to-talk.
 */
UCLASS(ClassGroup = (Uplink), meta = (BlueprintSpawnableComponent))
class UPLINK_API UUplinkVoiceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUplinkVoiceComponent();

	/** Open the microphone while in a call. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Uplink|Voice")
	bool bUseMicrophone = true;

	/** Send the microphone only while the talk key is held (SetTalkKeyDown). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Uplink|Voice")
	bool bPushToTalk = false;

	/** Where GetSpeakerParent gives no place: speakers are spread round the owner this far away, to hear each apart. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Uplink|Voice")
	float SpreadRadius = 300.f;

	/** The attenuation every speaker takes; none: a default falloff, spatialised. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Uplink|Voice")
	TObjectPtr<class USoundAttenuation> Attenuation;

	/** Where a player's voice comes from: their pawn's root, say. Null: round this component's owner. */
	UFUNCTION(BlueprintNativeEvent, Category = "Uplink|Voice")
	USceneComponent* GetSpeakerParent(int64 Space, const FString& MemberId);

	/** Push-to-talk's key: held down or let go, from the game's own input. */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Voice")
	void SetTalkKeyDown(bool bDown);

	/** Testing: hear this player's own microphone from a speaker in front of them (voice's sound is stubbed for now). */
	UFUNCTION(BlueprintCallable, Category = "Uplink|Voice")
	void SetLoopback(bool bOn);

	UFUNCTION(BlueprintPure, Category = "Uplink|Voice")
	UUplinkSpeakerComponent* GetSpeaker(const FString& MemberId) const;

	/** The space whose call this player is in (0: none). */
	UFUNCTION(BlueprintPure, Category = "Uplink|Voice")
	int64 GetCallSpace() const { return CallSpace; }

	UPROPERTY(BlueprintAssignable, Category = "Uplink|Voice")
	FUplinkSpeakerSignature OnSpeakerAdded;

	UPROPERTY(BlueprintAssignable, Category = "Uplink|Voice")
	FUplinkSpeakerSignature OnSpeakerRemoved;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void OnUplinkEvent(const FUplinkEvent& Event);
	UUplinkSpeakerComponent* AddSpeaker(int64 Space, const FString& MemberId);
	void RemoveSpeaker(const FString& MemberId);
	void RemoveAll();
	void StartMicrophone();
	void StopMicrophone();

	UUplinkSubsystem* Subsystem() const;

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UUplinkSpeakerComponent>> Speakers;

	int64 CallSpace = 0;
	bool bLoopback = false;
	bool bTalkKeyDown = false;
	FDelegateHandle EventHandle;
	TSharedPtr<FUplinkMicrophone, ESPMode::ThreadSafe> Microphone;
};
