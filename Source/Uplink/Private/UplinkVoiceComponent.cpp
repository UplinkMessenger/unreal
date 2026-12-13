#include "UplinkVoiceComponent.h"

#include "AudioCaptureCore.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Runtime/Launch/Resources/Version.h"
#include "Sound/SoundAttenuation.h"
#include "UplinkLib.h"
#include "UplinkSubsystem.h"

#include <atomic>

namespace
{
	TArray<char> Utf8Of(const FString& S)
	{
		FTCHARToUTF8 Conv(*S);
		TArray<char> Out;
		Out.Append(Conv.Get(), Conv.Length());
		Out.Add('\0');
		return Out;
	}
}

// --- the sound ---------------------------------------------------------------------------------------------------------

void UUplinkVoiceSound::Setup(TSharedPtr<FUplinkClientHandle, ESPMode::ThreadSafe> InHandle, uint64 InSpace, const FString& InMemberId)
{
	Handle = InHandle;
	Space = InSpace;
	MemberIdUtf8 = Utf8Of(InMemberId);
	NumChannels = 1;
	SetSampleRate(Rate);
	Duration = INDEFINITELY_LOOPING_DURATION;
	bLooping = false;
	bCanProcessAsync = true;
	SoundGroup = SOUNDGROUP_Voice;
}

int32 UUplinkVoiceSound::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	OutAudio.Reset();
	OutAudio.AddZeroed(NumSamples * sizeof(float));
	if (Handle.IsValid() && MemberIdUtf8.Num() > 0)
	{
		Handle->PullSpeaker(Space, MemberIdUtf8.GetData(), reinterpret_cast<float*>(OutAudio.GetData()), NumSamples, Rate);
	}
	// Always a full buffer: silence where nothing came, so the voice never ends.
	return NumSamples;
}

Audio::EAudioMixerStreamDataFormat::Type UUplinkVoiceSound::GetGeneratedPCMDataFormat() const
{
	return Audio::EAudioMixerStreamDataFormat::Float;
}

// --- a speaker ---------------------------------------------------------------------------------------------------------

UUplinkSpeakerComponent::UUplinkSpeakerComponent()
{
	bAutoActivate = false;
	bAllowSpatialization = true;
	bOverrideAttenuation = true;
	AttenuationOverrides.bAttenuate = true;
	AttenuationOverrides.bSpatialize = true;
	AttenuationOverrides.FalloffDistance = 2000.f;
	bIsUISound = false;
}

void UUplinkSpeakerComponent::BindSpeaker(int64 InSpace, const FString& InMemberId)
{
	UnbindSpeaker();
	UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	UUplinkSubsystem* S = GI ? GI->GetSubsystem<UUplinkSubsystem>() : nullptr;
	if (!S)
	{
		UE_LOG(LogUplink, Error, TEXT("Uplink: a speaker needs the game instance's Uplink subsystem."));
		return;
	}
	Space = InSpace;
	MemberId = InMemberId;
	Handle = S->Handle();
	MemberIdUtf8 = Utf8Of(InMemberId);
	VoiceSound = NewObject<UUplinkVoiceSound>(this);
	VoiceSound->Setup(Handle, static_cast<uint64>(Space), MemberId);
	SetSound(VoiceSound);
	Play();
}

void UUplinkSpeakerComponent::UnbindSpeaker()
{
	if (VoiceSound)
	{
		Stop();
		SetSound(nullptr);
		VoiceSound = nullptr;
	}
	Handle.Reset();
}

float UUplinkSpeakerComponent::GetVoiceLevel() const
{
	return Handle.IsValid() && MemberIdUtf8.Num() > 0 ? Handle->SpeakerLevel(static_cast<uint64>(Space), MemberIdUtf8.GetData()) : 0.f;
}

void UUplinkSpeakerComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	UnbindSpeaker();
	Super::EndPlay(Reason);
}

// --- the microphone ----------------------------------------------------------------------------------------------------

/** The capture stream and what its thread needs: no UObject is reached from there. */
struct FUplinkMicrophone
{
	Audio::FAudioCapture Capture;
	TSharedPtr<FUplinkClientHandle, ESPMode::ThreadSafe> Handle;
	std::atomic<uint64> Space{0};
	TArray<float> Mono;

	void Heard(const float* In, int32 Frames, int32 Channels, int32 Rate)
	{
		const uint64 S = Space.load();
		if (!S || !Handle.IsValid() || Frames <= 0) return;
		Mono.SetNumUninitialized(Frames, false);
		for (int32 f = 0; f < Frames; ++f)
		{
			float Sum = 0.f;
			for (int32 c = 0; c < Channels; ++c) Sum += In[f * Channels + c];
			Mono[f] = Sum / FMath::Max(Channels, 1);
		}
		Handle->PushMicrophone(S, Mono.GetData(), Frames, Rate);
	}
};

// --- the voice component -----------------------------------------------------------------------------------------------

UUplinkVoiceComponent::UUplinkVoiceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UUplinkSubsystem* UUplinkVoiceComponent::Subsystem() const
{
	UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UUplinkSubsystem>() : nullptr;
}

void UUplinkVoiceComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UUplinkSubsystem* S = Subsystem())
	{
		EventHandle = S->OnNativeEvent.AddUObject(this, &UUplinkVoiceComponent::OnUplinkEvent);
	}
	else
	{
		UE_LOG(LogUplink, Error, TEXT("Uplink: the voice component found no Uplink subsystem."));
	}
}

void UUplinkVoiceComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	StopMicrophone();
	RemoveAll();
	if (UUplinkSubsystem* S = Subsystem()) S->OnNativeEvent.Remove(EventHandle);
	Super::EndPlay(Reason);
}

USceneComponent* UUplinkVoiceComponent::GetSpeakerParent_Implementation(int64 Space, const FString& MemberId)
{
	return nullptr;
}

void UUplinkVoiceComponent::OnUplinkEvent(const FUplinkEvent& E)
{
	switch (E.Type)
	{
	case EUplinkEventType::CallJoined:
		CallSpace = E.Space;
		if (UUplinkSubsystem* S = Subsystem())
		{
			S->SetPushToTalk(CallSpace, bPushToTalk);
			S->SetTalkKey(CallSpace, bTalkKeyDown);
			if (bLoopback) S->SetLoopback(CallSpace, true);
		}
		if (bUseMicrophone) StartMicrophone();
		if (bLoopback) AddSpeaker(CallSpace, Subsystem() ? Subsystem()->GetId() : FString());
		break;
	case EUplinkEventType::CallLeft:
	case EUplinkEventType::SpaceLeft:
		if (E.Space != CallSpace) break;
		StopMicrophone();
		RemoveAll();
		CallSpace = 0;
		break;
	case EUplinkEventType::CallMemberJoined:
		if (E.Space == CallSpace) AddSpeaker(E.Space, E.MemberId);
		break;
	case EUplinkEventType::CallMemberLeft:
		if (E.Space == CallSpace) RemoveSpeaker(E.MemberId);
		break;
	default:
		break;
	}
}

UUplinkSpeakerComponent* UUplinkVoiceComponent::AddSpeaker(int64 Space, const FString& MemberId)
{
	if (MemberId.IsEmpty()) return nullptr;
	if (TObjectPtr<UUplinkSpeakerComponent>* Had = Speakers.Find(MemberId))
		if (*Had) return *Had;
	AActor* Owner = GetOwner();
	if (!Owner) return nullptr;

	USceneComponent* Parent = GetSpeakerParent(Space, MemberId);
	const bool bSpread = Parent == nullptr;
	if (!Parent) Parent = Owner->GetRootComponent();

	UUplinkSpeakerComponent* Speaker = NewObject<UUplinkSpeakerComponent>(Owner);
	if (Attenuation)
	{
		Speaker->AttenuationSettings = Attenuation;
		Speaker->bOverrideAttenuation = false;
	}
	Speaker->RegisterComponent();
	if (Parent) Speaker->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform);
	if (bSpread)
	{
		// Round the owner, each newcomer at another angle; this player's own (loopback) straight ahead.
		const bool bMine = Subsystem() && MemberId == Subsystem()->GetId();
		const float Angle = bMine ? 0.f : PI * (0.25f + 0.5f * (Speakers.Num() % 4)) + (Speakers.Num() / 4) * 0.3f;
		Speaker->SetRelativeLocation(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * SpreadRadius);
	}
	Speaker->BindSpeaker(Space, MemberId);
	Speakers.Add(MemberId, Speaker);
	OnSpeakerAdded.Broadcast(Speaker, MemberId);
	return Speaker;
}

void UUplinkVoiceComponent::RemoveSpeaker(const FString& MemberId)
{
	TObjectPtr<UUplinkSpeakerComponent> Speaker;
	if (!Speakers.RemoveAndCopyValue(MemberId, Speaker) || !Speaker) return;
	OnSpeakerRemoved.Broadcast(Speaker, MemberId);
	Speaker->UnbindSpeaker();
	Speaker->DestroyComponent();
}

void UUplinkVoiceComponent::RemoveAll()
{
	TArray<FString> Ids;
	Speakers.GetKeys(Ids);
	for (const FString& Id : Ids) RemoveSpeaker(Id);
}

UUplinkSpeakerComponent* UUplinkVoiceComponent::GetSpeaker(const FString& MemberId) const
{
	const TObjectPtr<UUplinkSpeakerComponent>* S = Speakers.Find(MemberId);
	return S ? S->Get() : nullptr;
}

void UUplinkVoiceComponent::SetTalkKeyDown(bool bDown)
{
	bTalkKeyDown = bDown;
	if (CallSpace)
		if (UUplinkSubsystem* S = Subsystem()) S->SetTalkKey(CallSpace, bDown);
}

void UUplinkVoiceComponent::SetLoopback(bool bOn)
{
	bLoopback = bOn;
	if (!CallSpace) return;
	UUplinkSubsystem* S = Subsystem();
	if (!S) return;
	S->SetLoopback(CallSpace, bOn);
	if (bOn) AddSpeaker(CallSpace, S->GetId());
	else RemoveSpeaker(S->GetId());
}

void UUplinkVoiceComponent::StartMicrophone()
{
	StopMicrophone();
	UUplinkSubsystem* S = Subsystem();
	if (!S || !CallSpace) return;
	Microphone = MakeShared<FUplinkMicrophone, ESPMode::ThreadSafe>();
	Microphone->Handle = S->Handle();
	Microphone->Space.store(static_cast<uint64>(CallSpace));

	Audio::FAudioCaptureDeviceParams Params;
	// The system's default microphone.
	Params.DeviceIndex = INDEX_NONE;
	TWeakPtr<FUplinkMicrophone, ESPMode::ThreadSafe> Weak = Microphone;
	bool bOpened;
#if ENGINE_MAJOR_VERSION > 5 || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 3)
	bOpened = Microphone->Capture.OpenAudioCaptureStream(Params,
		[Weak](const void* Audio, int32 Frames, int32 Channels, int32 Rate, double, bool)
		{
			if (TSharedPtr<FUplinkMicrophone, ESPMode::ThreadSafe> M = Weak.Pin()) M->Heard(static_cast<const float*>(Audio), Frames, Channels, Rate);
		},
		1024);
#else
	bOpened = Microphone->Capture.OpenCaptureStream(Params,
		[Weak](const float* Audio, int32 Frames, int32 Channels, int32 Rate, double, bool)
		{
			if (TSharedPtr<FUplinkMicrophone, ESPMode::ThreadSafe> M = Weak.Pin()) M->Heard(Audio, Frames, Channels, Rate);
		},
		1024);
#endif
	if (!bOpened || !Microphone->Capture.StartStream())
	{
		UE_LOG(LogUplink, Error, TEXT("Uplink: the microphone didn't open (none, or not allowed). Is the AudioCapture plugin on?"));
		Microphone.Reset();
	}
}

void UUplinkVoiceComponent::StopMicrophone()
{
	if (!Microphone) return;
	Microphone->Space.store(0);
	Microphone->Capture.StopStream();
	Microphone->Capture.CloseStream();
	Microphone.Reset();
}
