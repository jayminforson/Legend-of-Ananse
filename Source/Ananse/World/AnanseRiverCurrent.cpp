// Legend of Ananse

#include "AnanseRiverCurrent.h"
#include "AnanseCharacter.h"
#include "AnanseGameMode.h"
#include "Ananse.h"
#include "AbilitySystemComponent.h"
#include "AnanseAttributeSet.h"
#include "AnanseFeedback.h"
#include "AnanseSettings.h"
#include "AnanseGameplayEffects.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

AAnanseRiverCurrent::AAnanseRiverCurrent()
{
	PrimaryActorTick.bCanEverTick = true;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(FVector(400.f, 2000.f, 200.f));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Box->ShapeColor = FColor::Blue;
}

void AAnanseRiverCurrent::SetExtent(const FVector& HalfExtent)
{
	Box->SetBoxExtent(HalfExtent);
}

void AAnanseRiverCurrent::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TArray<AActor*> Inside;
	Box->GetOverlappingActors(Inside, ACharacter::StaticClass());
	// Carry everything inside downstream at DriftSpeed. A force would be eaten by walking friction and
	// braking; a swept offset can't be, and at more than walking speed nobody wades across.
	const FVector Drift = GetActorForwardVector() * DriftSpeed * DeltaSeconds;
	for (AActor* Actor : Inside)
	{
		const ACharacter* Character = Cast<ACharacter>(Actor);
		const UCharacterMovementComponent* Move = Character->GetCharacterMovement();
		// Only what is in the water: feet below the surface (not someone on the bridge above it)
		const float FeetZ = Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		if (Move && Move->MovementMode != MOVE_None && FeetZ < GetActorLocation().Z + SurfaceOffset)
		{
			// Never stuck in the water: Ananse wedged somewhere (under the bridge, against a bank) for 4 s
			// is taken by the river, like going over the falls, and comes back at the last shrine
			if (AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(Actor))
			{
				FVector& Last = StuckFrom.FindOrAdd(Ananse);
				float& Still = StuckTime.FindOrAdd(Ananse);
				if (FVector::Dist2D(Last, Ananse->GetActorLocation()) < 30.f) { Still += DeltaSeconds; }
				else { Still = 0.f; Last = Ananse->GetActorLocation(); }
				if (Still > 4.f)
				{
					Still = 0.f;
					WashAshore(Ananse, TEXT("stuck in the water"));
					continue;
				}
				// Swept to the brink of the falls: the river throws him back onto the bank instead. Falling in
				// mid-fight (a slip, a knock-back) costs a little Health and the fight's footing, not a life
				const FVector Local = GetActorTransform().InverseTransformPosition(Ananse->GetActorLocation());
				if (Local.X > Box->GetUnscaledBoxExtent().X - WashAshoreMargin)
				{
					WashAshore(Ananse, TEXT("at the falls"));
					continue;
				}
			}
			FHitResult Hit;
			Actor->AddActorWorldOffset(Drift, true, &Hit);
			if (Hit.bBlockingHit && Hit.ImpactNormal.Z < 0.7f)
			{
				// Wedged against the bank or under the bridge: the water still carries you on (never stuck)
				Actor->AddActorWorldOffset(Drift * (1.f - Hit.Time), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}
}

void AAnanseRiverCurrent::WashAshore(AAnanseCharacter* Ananse, const TCHAR* Why)
{
	if (!Ananse)
	{
		return;
	}
	if (!Ananse->HasBankLocation())
	{
		// Never stood on dry ground since arriving (dropped straight into the water): back to the last shrine
		if (AAnanseGameMode* GM = GetWorld()->GetAuthGameMode<AAnanseGameMode>())
		{
			UE_LOG(LogAnanse, Log, TEXT("The river throws Ananse back to the last shrine (%s)"), Why);
			GM->RespawnAtCheckpoint(Ananse->GetController());
		}
		return;
	}
	const FVector Bank = Ananse->GetBankLocation();
	UE_LOG(LogAnanse, Log, TEXT("The river throws Ananse onto the bank (%s): %s -> %s"), Why, *Ananse->GetActorLocation().ToCompactString(), *Bank.ToCompactString());
	Ananse->GetCharacterMovement()->StopMovementImmediately();
	Ananse->TeleportTo(Bank, Ananse->GetActorRotation(), false, true);
	StuckTime.Remove(Ananse);
	if (!Ananse->IsGodMode())
	{
		// Never the blow that kills him: the river leaves Ananse at least 1 Health (the whole point is no river deaths)
		UAbilitySystemComponent* ASC = Ananse->GetAbilitySystemComponent();
		const float Health = ASC ? ASC->GetNumericAttribute(UAnanseAttributeSet::GetHealthAttribute()) : 0.f;
		const float Cost = FMath::Min(WashAshoreDamage * AnanseSettings::DamageTakenScale(), Health - 1.f);
		if (Cost > 0.f)
		{
			AnanseEffects::ApplyHealthDamage(nullptr, ASC, Cost);
		}
	}
	Ananse->AddCameraShake(8.f);
	AnanseFeedback::AddNumber(GetWorld(), Bank + FVector(0.f, 0.f, 150.f), TEXT("THE TANO THROWS YOU BACK"), FLinearColor(0.55f, 0.8f, 1.f), 1.6f);
}
