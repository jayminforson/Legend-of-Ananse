// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseFeedback.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 *  Placeholder game feel: synthesised sound cues (no audio assets), floating damage/Composure
 *  numbers drawn by the HUD (toggle with Ananse.ShowNumbers 0/1), and slip afterimages.
 */
namespace AnanseFeedback
{
	enum class ESfx : uint8
	{
		Swing,      // staff swing / throw whoosh
		Hit,        // something struck
		Hurt,       // Ananse struck
		Pin,        // staff pins
		Slip,       // dodge
		PerfectSlip,
		Explosion,
		Twist,
		Broken,     // an enemy's Composure breaks
		LockOn,
		Denied,     // a dull thud: nothing to do that to
	};

	ANANSE_API void PlaySfx(const UObject* WorldContext, ESfx Sound, float Volume = 1.f);

	struct FFloatingNumber
	{
		FVector Location = FVector::ZeroVector;
		FString Text;
		FLinearColor Color = FLinearColor::White;
		double SpawnTime = 0.0;
		float Scale = 1.f;
	};

	/** Seconds a floating number stays up */
	constexpr float NumberLifetime = 1.0f;

	ANANSE_API void AddNumber(const UWorld* World, const FVector& Location, const FString& Text, const FLinearColor& Color, float Scale = 1.f);

	/** Live numbers (the HUD reads them and drops expired ones) */
	ANANSE_API TArray<FFloatingNumber>& GetNumbers();

	ANANSE_API bool AreNumbersShown();
}

/** An echo of Ananse's own body, frozen in the pose of the moment, left behind by a slip; it fades out */
UCLASS(NotPlaceable)
class ANANSE_API AAnanseAfterimage : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UPoseableMeshComponent> Body;

public:

	AAnanseAfterimage();

	/** Copy the body and pose of Source (Ananse's mesh) */
	void CopyFrom(class USkeletalMeshComponent* Source);

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category="Afterimage", meta=(Units="s"))
	float Lifetime = 0.35f;

protected:

	virtual void BeginPlay() override;

private:

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	float Age = 0.f;
	FVector StartScale = FVector::OneVector;
};
