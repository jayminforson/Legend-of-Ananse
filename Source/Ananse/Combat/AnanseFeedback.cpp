// Legend of Ananse

#include "AnanseFeedback.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "AnanseArt.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<int32> CVarAnanseShowNumbers(TEXT("Ananse.ShowNumbers"), 1, TEXT("1 = show floating damage and Composure numbers"));
static TAutoConsoleVariable<float> CVarAnanseSfxVolume(TEXT("Ananse.SfxVolume"), 0.6f, TEXT("Volume of the placeholder sound cues (0-1)"));

namespace AnanseFeedback
{
	static constexpr int32 SampleRate = 24000;

	/** Generate a short mono 16-bit clip for a cue */
	static TArray<uint8> Synthesise(ESfx Sound)
	{
		float Duration = 0.15f;
		switch (Sound)
		{
		case ESfx::Explosion: Duration = 0.7f; break;
		case ESfx::Twist: Duration = 0.45f; break;
		case ESfx::Broken: Duration = 0.4f; break;
		case ESfx::PerfectSlip: Duration = 0.35f; break;
		case ESfx::Slip: Duration = 0.2f; break;
		case ESfx::Hurt: Duration = 0.2f; break;
		case ESfx::Denied: Duration = 0.18f; break;
		default: break;
		}
		const int32 Samples = FMath::CeilToInt(Duration * SampleRate);
		TArray<uint8> Bytes;
		Bytes.SetNumUninitialized(Samples * 2);
		int16* Out = reinterpret_cast<int16*>(Bytes.GetData());

		FRandomStream Noise(1234 + (int32)Sound);
		float Phase = 0.f, Phase2 = 0.f, Low = 0.f;
		for (int32 i = 0; i < Samples; ++i)
		{
			const float T = (float)i / SampleRate;
			const float U = T / Duration;                       // 0..1 through the clip
			const float Attack = FMath::Min(1.f, T / 0.005f);   // avoid clicks
			float V = 0.f;
			auto Sine = [&Phase](float Freq) { Phase += 2.f * PI * Freq / SampleRate; return FMath::Sin(Phase); };
			switch (Sound)
			{
			case ESfx::Swing:       // filtered noise, a quick whoosh
				Low += 0.25f * (Noise.FRandRange(-1.f, 1.f) - Low);
				V = Low * FMath::Sin(PI * U) * 1.6f;
				break;
			case ESfx::Hit:         // low thump with a crack
				V = Sine(140.f - 60.f * U) * (1.f - U) * 0.9f + Noise.FRandRange(-1.f, 1.f) * FMath::Max(0.f, 1.f - U * 6.f) * 0.4f;
				break;
			case ESfx::Hurt:
				V = Sine(90.f) * (1.f - U) * 0.9f + Noise.FRandRange(-1.f, 1.f) * (1.f - U) * 0.25f;
				break;
			case ESfx::Pin:         // woody knock
				V = Sine(420.f - 200.f * U) * FMath::Exp(-U * 9.f);
				break;
			case ESfx::Slip:        // rising airy sweep
				Low += 0.4f * (Noise.FRandRange(-1.f, 1.f) - Low);
				V = (Low * 0.7f + Sine(300.f + 500.f * U) * 0.2f) * FMath::Sin(PI * U);
				break;
			case ESfx::PerfectSlip: // bright chime
				V = (Sine(880.f) * 0.5f + FMath::Sin(Phase2 += 2.f * PI * 1320.f / SampleRate) * 0.35f) * FMath::Exp(-U * 4.f);
				break;
			case ESfx::Explosion:   // noise burst through a falling low-pass
				Low += (0.35f * (1.f - U) + 0.02f) * (Noise.FRandRange(-1.f, 1.f) - Low);
				V = Low * FMath::Exp(-U * 4.f) * 2.2f + Sine(55.f) * FMath::Exp(-U * 6.f) * 0.6f;
				break;
			case ESfx::Twist:       // two falling tones
				V = (Sine(330.f - 120.f * U) * 0.5f + FMath::Sin(Phase2 += 2.f * PI * (495.f - 180.f * U) / SampleRate) * 0.4f) * (1.f - U);
				break;
			case ESfx::Broken:      // high ding
				V = Sine(1046.f) * FMath::Exp(-U * 5.f) * 0.6f;
				break;
			case ESfx::LockOn:      // short click
				V = Sine(1800.f) * FMath::Exp(-U * 25.f) * 0.5f;
				break;
			case ESfx::Denied:      // dull, muffled double thud
				V = Sine(110.f - 30.f * U) * FMath::Exp(-U * 7.f) * (U < 0.45f || U > 0.55f ? 0.7f : 0.f);
				break;
			}
			Out[i] = (int16)FMath::Clamp(V * Attack * 26000.f, -32767.f, 32767.f);
		}
		return Bytes;
	}

	void PlaySfx(const UObject* WorldContext, ESfx Sound, float Volume)
	{
		UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		if (!World || World->GetNetMode() == NM_DedicatedServer)
		{
			return;
		}
		static TMap<uint8, TArray<uint8>> Cache;
		const TArray<uint8>& Pcm = Cache.FindOrAdd((uint8)Sound, Synthesise(Sound));

		USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(GetTransientPackage());
		Wave->SetSampleRate(SampleRate);
		Wave->NumChannels = 1;
		Wave->Duration = (float)Pcm.Num() / 2.f / SampleRate;
		Wave->SoundGroup = SOUNDGROUP_Default;
		Wave->bLooping = false;
		Wave->QueueAudio(Pcm.GetData(), Pcm.Num());
		UGameplayStatics::PlaySound2D(World, Wave, Volume * CVarAnanseSfxVolume.GetValueOnGameThread());
	}

	TArray<FFloatingNumber>& GetNumbers()
	{
		static TArray<FFloatingNumber> Numbers;
		return Numbers;
	}

	void AddNumber(const UWorld* World, const FVector& Location, const FString& Text, const FLinearColor& Color, float Scale)
	{
		if (!World || !AreNumbersShown())
		{
			return;
		}
		FFloatingNumber& N = GetNumbers().AddDefaulted_GetRef();
		N.Location = Location + FVector(FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(-25.f, 25.f), 0.f);
		N.Text = Text;
		N.Color = Color;
		N.SpawnTime = World->GetRealTimeSeconds();
		N.Scale = Scale;
		if (GetNumbers().Num() > 64)
		{
			GetNumbers().RemoveAt(0);
		}
	}

	bool AreNumbersShown()
	{
		return CVarAnanseShowNumbers.GetValueOnGameThread() > 0;
	}
}

AAnanseAfterimage::AAnanseAfterimage()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCastShadow(false);
}

void AAnanseAfterimage::CopyFrom(USkeletalMeshComponent* Source)
{
	if (!Source || !Source->GetSkeletalMeshAsset())
	{
		Destroy();
		return;
	}
	Body->SetSkinnedAssetAndUpdate(Source->GetSkeletalMeshAsset());
	Body->SetWorldTransform(Source->GetComponentTransform());
	Body->CopyPoseFromSkeletalComponent(Source);
	// A faint, cool echo: the rim material on every slot (no primitive shapes)
	UMaterialInterface* Rim = Cast<UMaterialInterface>(AnanseArt::LoadIfPresent(TEXT("/Game/Ananse/Materials/M_AnanseRim.M_AnanseRim")));
	if (!Rim)
	{
		Destroy();
		return;
	}
	for (int32 i = 0; i < Body->GetNumMaterials(); ++i)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Rim, this);
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.55f, 0.75f, 1.f));
		MID->SetScalarParameterValue(TEXT("Strength"), 1.2f);
		Body->SetMaterial(i, MID);
		Materials.Add(MID);
	}
}

void AAnanseAfterimage::BeginPlay()
{
	Super::BeginPlay();
}

void AAnanseAfterimage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Alpha = FMath::Clamp(Age / Lifetime, 0.f, 1.f);
	for (UMaterialInstanceDynamic* MID : Materials)
	{
		MID->SetScalarParameterValue(TEXT("Strength"), 1.2f * (1.f - Alpha) * (1.f - Alpha));
	}
	if (Alpha >= 1.f)
	{
		Destroy();
	}
}
