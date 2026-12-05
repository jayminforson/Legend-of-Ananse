// Legend of Ananse

#include "AnanseOnini.h"
#include "AnanseArt.h"
#include "AnanseAttributeSet.h"
#include "AnanseFeedback.h"
#include "AnansePalmBranch.h"
#include "AnansePlayerController.h"
#include "Ananse.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AAnanseOnini::AAnanseOnini()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	GetCapsuleComponent()->InitCapsuleSize(70.f, 80.f);
	DisplayName = NSLOCTEXT("Ananse", "Onini", "Onini the Python");
	bIsBoss = true;
	bTwistable = false;
	ArtMesh.Reset(); // no Blender body yet: keep the python's own segments
	KnockbackScale = 0.f; // far too heavy to shove
	PaleColor = FLinearColor(0.22f, 0.3f, 0.1f);
	TelegraphColor = FLinearColor(0.75f, 0.55f, 0.05f);
	ChaseSpeed = 280.f;
	SightRange = 2200.f;
	LoseInterestRange = 4000.f;
	AttackStartRange = 520.f;
	RecoverTime = 1.1f;
	LockOnHeightOffset = 20.f;

	// A long python body: segments trailing behind the head, tapering
	for (int32 i = 0; i < 12; ++i)
	{
		UStaticMeshComponent* Seg = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Segment%d"), i));
		Seg->SetupAttachment(GetCapsuleComponent());
		Seg->SetStaticMesh(SphereMesh.Object);
		const float Size = FMath::Lerp(1.3f, 0.5f, i / 11.f);
		Seg->SetRelativeLocation(FVector(60.f - i * 75.f, 0.f, -40.f + Size * 15.f));
		Seg->SetRelativeScale3D(FVector(Size * 1.2f, Size, Size * 0.8f));
		Seg->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Segments.Add(Seg);
	}
}

void AAnanseOnini::BeginPlay()
{
	Super::BeginPlay();
	// Hide the ghost parts; the segments are the body
	for (UStaticMeshComponent* Part : { BodyMesh.Get(), HeadMesh.Get(), WispMesh.Get(), ClawMesh.Get() })
	{
		Part->SetVisibility(false);
	}
	for (UStaticMeshComponent* Seg : Segments)
	{
		if (UMaterialInstanceDynamic* MID = AnanseArt::FlatMID(Seg))
		{
			Materials.Add(MID);
		}
	}
	RefreshColor();

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxHealthAttribute(), MaxHealthValue);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), MaxHealthValue);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxComposureAttribute(), MaxComposureValue);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), MaxComposureValue);
	}
	if (!PalmBranch)
	{
		float Best = TNumericLimits<float>::Max();
		for (TActorIterator<AAnansePalmBranch> It(GetWorld()); It; ++It)
		{
			const float D = FVector::Dist(It->GetActorLocation(), GetActorLocation());
			if (D < Best) { Best = D; PalmBranch = *It; }
		}
	}
	if (PalmBranch)
	{
		PalmBranch->OnProvoked.AddUniqueDynamic(this, &AAnanseOnini::HandleProvoked);
	}
	OnComposureBrokenChanged.AddUniqueDynamic(this, &AAnanseOnini::HandleOniniBroken);
	SetActorTickEnabled(true);
}

void AAnanseOnini::Say(const FString& Title, const FString& Body, float Duration)
{
	if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (Title.IsEmpty())
		{
			PC->ShowPrompt(FText::FromString(Body), Duration);
		}
		else
		{
			PC->ShowTextCard(FText::FromString(Title), FText::FromString(Body), Duration);
		}
	}
}

void AAnanseOnini::EnterPhase(EAnanseOniniPhase NewPhase)
{
	if (Phase == NewPhase)
	{
		return;
	}
	Phase = NewPhase;
	UE_LOG(LogAnanse, Log, TEXT("Onini phase: %s"), *UEnum::GetValueAsString(NewPhase));
	switch (NewPhase)
	{
	case EAnanseOniniPhase::Composure:
		AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 220.f), TEXT("ONINI IS ANGRY"), FLinearColor(1.f, 0.4f, 0.1f), 1.4f);
		Say(TEXT(""), TEXT("Onini grows careless in his anger. Tricks will shake him: pins, pulls, binds, pots."), 7.f);
		break;
	case EAnanseOniniPhase::Trick:
		Say(TEXT(""), TEXT("Onini is reeling! Silk Bind him (L2 / G) to the fallen palm branch - he will stretch along it to prove his length, and the silk ties him there."), 12.f);
		if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
		{
			PC->SetObjective(NSLOCTEXT("Ananse", "OniniTrickObjective", "Onini is reeling: Silk Bind him (L2 / G) to the fallen palm branch"));
		}
		AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 220.f), TEXT("SILK BIND HIM! (L2 / G)"), FLinearColor(1.f, 0.85f, 0.2f), 2.f);
		break;
	case EAnanseOniniPhase::Defeated:
		Say(TEXT("Onini is bound"), TEXT("[TODO story] Stretched along the palm branch to prove his length, Onini is tied fast.\nAnanse has the python for Nyame."), 6.f);
		{
			FTimerHandle EndHandle;
			GetWorldTimerManager().SetTimer(EndHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				Say(TEXT("End of the Act I slice"), TEXT("Thank you for playing. More of Ananse's tale is coming.\nPress Esc for the menu."), 0.f);
			}), 6.f, false);
		}
		break;
	default:
		break;
	}
}

void AAnanseOnini::ForcePhase(EAnanseOniniPhase NewPhase)
{
	EnterPhase(NewPhase);
	if (NewPhase == EAnanseOniniPhase::Trick && !IsOpenToTwist())
	{
		GetAbilitySystemComponent()->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), 0.f);
	}
}

bool AAnanseOnini::PerformAttack()
{
	const bool bCoil = ((AttackCount + 1) % 3) == 0;
	if (bCoil)
	{
		// Coil: wraps around - too wide to walk out of, slip it
		TelegraphTime = 1.1f;
		AttackReach = 400.f;
		AttackHalfAngle = 180.f;
		AttackDamage = 22.f;
	}
	else
	{
		// Lunge: long, narrow strike - sidestep or slip
		TelegraphTime = 0.8f;
		AttackReach = 680.f;
		AttackHalfAngle = 22.f;
		AttackDamage = 18.f;
	}
	if (!Super::PerformAttack())
	{
		return false;
	}
	AttackCount++;
	UE_LOG(LogAnanse, Log, TEXT("Onini winds up a %s"), bCoil ? TEXT("COIL") : TEXT("LUNGE"));
	return true;
}

void AAnanseOnini::OnAttackPhaseChanged(EAnanseEnemyAttackPhase NewPhase)
{
	Super::OnAttackPhaseChanged(NewPhase);
	SetActorTickEnabled(true); // the base class turns tick off between attacks; Onini needs it for the trick
	if (NewPhase == EAnanseEnemyAttackPhase::Idle && Phase == EAnanseOniniPhase::Patterns && GetLastAttackOutcome() != EAnanseAttackOutcome::Hit && AttackCount > 0)
	{
		Avoided++;
		UE_LOG(LogAnanse, Log, TEXT("Onini attack avoided (%d of %d)"), Avoided, AvoidsToEndPhase1);
		if (Avoided >= AvoidsToEndPhase1)
		{
			EnterPhase(EAnanseOniniPhase::Composure);
		}
	}
}

void AAnanseOnini::OnHealthLost(float Amount)
{
	if (Phase == EAnanseOniniPhase::Patterns && Amount > 0.f)
	{
		// Blows barely mark his scales
		UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), ASC->GetNumericAttribute(UAnanseAttributeSet::GetHealthAttribute()) + Amount * Phase1DamageResist);
	}
}

void AAnanseOnini::OnComposureLost(float Amount)
{
	if (Phase == EAnanseOniniPhase::Patterns && Amount > 0.f)
	{
		// Calm and watchful: tricks don't rattle him yet
		UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), ASC->GetNumericAttribute(UAnanseAttributeSet::GetComposureAttribute()) + Amount);
	}
}

void AAnanseOnini::HandleOniniBroken(AAnanseEnemyBase* Enemy, bool bBroken)
{
	if (bBroken && Phase == EAnanseOniniPhase::Composure)
	{
		EnterPhase(EAnanseOniniPhase::Trick);
	}
}

void AAnanseOnini::HandleProvoked(AAnansePalmBranch* Branch)
{
	if (Phase != EAnanseOniniPhase::Trick || bStretched || !Branch)
	{
		return;
	}
	// "I am longer than that branch!" - he slides over and stretches out along it
	MoveFrom = GetActorLocation();
	MoveTo = (Branch->GetStart() + Branch->GetEnd()) * 0.5f + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	MoveRot = FRotator(0.f, (Branch->GetEnd() - Branch->GetStart()).Rotation().Yaw + 180.f, 0.f);
	MoveAlpha = 0.f;
	SetActorEnableCollision(false);
	GetCharacterMovement()->DisableMovement();
	SetActorTickEnabled(true);
	Say(TEXT(""), TEXT("Onini stretches out along the branch to prove his length - bind him to it now!"), 6.f);
	UE_LOG(LogAnanse, Log, TEXT("Onini takes the bait and stretches along the palm branch"));
}

void AAnanseOnini::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (MoveAlpha >= 0.f)
	{
		MoveAlpha = FMath::Min(1.f, MoveAlpha + DeltaSeconds / 1.0f);
		SetActorLocationAndRotation(FMath::Lerp(MoveFrom, MoveTo, FMath::InterpEaseInOut(0.f, 1.f, MoveAlpha, 2.f)), MoveRot);
		if (MoveAlpha >= 1.f)
		{
			MoveAlpha = -1.f;
			bStretched = true;
			if (bTieOnArrival)
			{
				bTieOnArrival = false;
				OnSilkBound(PalmBranch, nullptr);
				return;
			}
			UE_LOG(LogAnanse, Log, TEXT("Onini lies stretched along the branch"));
			StretchLeft = StretchTime;
			SetActorEnableCollision(true);
			// Lie straight along the branch
			for (int32 i = 0; i < Segments.Num(); ++i)
			{
				Segments[i]->SetRelativeLocation(FVector(500.f - i * 90.f, 0.f, -40.f));
			}
		}
	}
	else if (bStretched && Phase == EAnanseOniniPhase::Trick)
	{
		StretchLeft -= DeltaSeconds;
		if (StretchLeft <= 0.f)
		{
			bStretched = false;
			Say(TEXT(""), TEXT("Onini coils up again. Taunt him once more."), 4.f);
		}
	}
}

AActor* AAnanseOnini::GetBindPartnerOverride() const
{
	// While he is reeling, any bind on him goes to the palm branch
	return Phase == EAnanseOniniPhase::Trick ? PalmBranch.Get() : nullptr;
}

FText AAnanseOnini::GetNotTwistableHint() const
{
	return Phase == EAnanseOniniPhase::Trick
		? NSLOCTEXT("Ananse", "OniniNoTwistTrick", "Onini is too big to Twist. Silk Bind him (L2 / G) to the fallen palm branch!")
		: NSLOCTEXT("Ananse", "OniniNoTwist", "Onini is too big to Twist. Break his Composure, then Silk Bind him (L2 / G) to the palm branch.");
}

void AAnanseOnini::OnSilkBound(AActor* Partner, AActor* Binder)
{
	if (!bStretched && Phase == EAnanseOniniPhase::Trick && Partner == PalmBranch && PalmBranch)
	{
		// Bound before he stretched: the silk draws him along the branch, then ties him
		bTieOnArrival = true;
		HandleProvoked(PalmBranch);
		return;
	}
	if (bStretched && Phase == EAnanseOniniPhase::Trick && Partner == PalmBranch)
	{
		bStretched = false;
		EnterPhase(EAnanseOniniPhase::Defeated);
		Defeat();
		SetActorHiddenInGame(false); // stays visible, tied along the branch
		UE_LOG(LogAnanse, Log, TEXT("Onini is bound to the palm branch"));
	}
}
