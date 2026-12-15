// Legend of Ananse

#include "AnanseOnini.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/SkeletalMesh.h"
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
	CameraPullBack = 330.f;
	CameraRaise = 130.f;
	CameraBodyRadius = 75.f;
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
	AttackStartRange = 660.f; // the lunge's reach
	RecoverTime = 0.9f;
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
	// The art body when it is in this copy of the project (else the sphere segments)
	if (USkeletalMesh* Body = Cast<USkeletalMesh>(AnanseArt::LoadIfPresent(AnanseArt::Onini)))
	{
		USkeletalMeshComponent* MeshComp = GetMesh();
		MeshComp->SetSkeletalMeshAsset(Body);
		MeshComp->EmptyOverrideMaterials();
		MeshComp->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0.f, -90.f, 0.f));
		MeshComp->SetRelativeScale3D(FVector(1.f));
		MeshComp->SetVisibility(true);
		MeshComp->SetHiddenInGame(false);
		MeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
		for (const TCHAR* Name : { TEXT("Idle"), TEXT("Lunge"), TEXT("Bite"), TEXT("Rear"), TEXT("Hit"), TEXT("Stretch"), TEXT("StretchHold") })
		{
			const FString Path = FString::Printf(TEXT("/Game/Ananse/Art/Characters/Onini/SKM_OniniSK_Onini_Onini_%s.SKM_OniniSK_Onini_Onini_%s"), Name, Name);
			if (UAnimSequence* Seq = Cast<UAnimSequence>(AnanseArt::LoadIfPresent(*Path)))
			{
				Clips.Add(FName(Name), Seq);
			}
		}
		for (UStaticMeshComponent* Seg : Segments)
		{
			Seg->SetVisibility(false);
		}
		if (UMaterialInstanceDynamic* Rim = AnanseArt::AddRimOverlay(this, FLinearColor(0.9f, 0.7f, 0.2f), 0.f))
		{
			Materials.Add(Rim);
		}
		bArtBody = true;
		AnanseArt::AttachHandProps(MeshComp, TEXT("Onini")); // his spear (Onini v2 is modelled empty-handed)
		PlayClip(TEXT("Idle"), true);
		UE_LOG(LogAnanse, Log, TEXT("Onini: art body with %d clips"), Clips.Num());
	}
	else
	{
		for (UStaticMeshComponent* Seg : Segments)
		{
			if (UMaterialInstanceDynamic* MID = AnanseArt::FlatMID(Seg))
			{
				Materials.Add(MID);
			}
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
		RecoverTime = 0.7f; // angry: no breathing space
		AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 220.f), TEXT("ONINI IS ANGRY"), FLinearColor(1.f, 0.4f, 0.1f), 1.4f);
		Say(TEXT(""), TEXT("Onini is angry - tricks shake him now"), 4.f);
		break;
	case EAnanseOniniPhase::Trick:
		TrickTime = 0.f;
		ThrashLeft = 2.5f;
		Say(TEXT(""), TEXT("Silk Bind him to the palm branch: L2"), 6.f);
		if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
		{
			PC->SetObjective(NSLOCTEXT("Ananse", "OniniTrickObjective", "Bind Onini to the palm branch"));
		}
		AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 220.f), TEXT("SILK BIND HIM! (L2 / G)"), FLinearColor(1.f, 0.85f, 0.2f), 2.f);
		break;
	case EAnanseOniniPhase::Defeated:
		// [DRAFT story] see Docs/story/act1_cards.md
		Say(TEXT("Onini is bound"), TEXT("[Cutscene] \"Are you longer than this palm branch?\" Onini stretched out to prove it - and Ananse tied him fast."), 8.f);
		{
			FTimerHandle CostHandle;
			GetWorldTimerManager().SetTimer(CostHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				Say(TEXT("The price of a trick"), TEXT("[Cutscene] \"Ananse the cheat,\" the river people call him now."), 8.f);
			}), 8.f, false);
			FTimerHandle EndHandle;
			GetWorldTimerManager().SetTimer(EndHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				Say(TEXT("To be continued"), TEXT("Thank you for playing.   Options: menu"), 0.f);
			}), 16.f, false);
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
	// His set: lunge, bite, coil, tail sweep - and every sixth blow the Constriction, a long, crushing
	// squeeze that takes almost half of Ananse's Health if it lands (slip it!)
	static const TCHAR* const Names[] = { TEXT("LUNGE"), TEXT("BITE"), TEXT("COIL"), TEXT("LUNGE"), TEXT("TAIL SWEEP"), TEXT("CONSTRICTION") };
	// Out of reach of his short blows, he lunges (without moving on through his set): no idle gaps
	const APawn* Target = UGameplayStatics::GetPlayerPawn(this, 0);
	const bool bFar = Target && FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) > 420.f;
	// Far away he lunges in place of his short blows; the Constriction waits until he's close enough for it
	const int32 Next = AttackCount % 6;
	const bool bHoldSignature = bFar && Next == 5;
	const int32 Move = bFar && Next != 0 && Next != 3 ? 0 : Next;
	bSignatureAttack = false;
	switch (Move)
	{
	case 1: // Bite: quick and short
		TelegraphTime = 0.5f; AttackReach = 320.f; AttackHalfAngle = 45.f; AttackDamage = 12.f; break;
	case 2: // Coil: wraps around - too wide to walk out of, slip it
		TelegraphTime = 1.1f; AttackReach = 400.f; AttackHalfAngle = 180.f; AttackDamage = 15.f; break;
	case 4: // Tail sweep: wide arc round his sides
		TelegraphTime = 0.8f; AttackReach = 480.f; AttackHalfAngle = 120.f; AttackDamage = 14.f; break;
	case 5: // Constriction: the signature
		TelegraphTime = 1.7f; AttackReach = 430.f; AttackHalfAngle = 180.f; AttackDamage = ShareOfAnanseHealth(0.45f); bSignatureAttack = true; break;
	default: // Lunge: long, narrow strike - sidestep or slip
		TelegraphTime = 0.9f; AttackReach = 680.f; AttackHalfAngle = 22.f; AttackDamage = 15.f; break;
	}
	if (!Super::PerformAttack())
	{
		bSignatureAttack = false;
		return false;
	}
	if (!bHoldSignature)
	{
		AttackCount++;
	}
	if (bSignatureAttack)
	{
		AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 260.f), TEXT("CONSTRICTION - SLIP IT!"), FLinearColor(1.f, 0.15f, 0.1f), 1.7f);
	}
	UE_LOG(LogAnanse, Log, TEXT("Onini winds up a %s"), Names[Move]);
	return true;
}

void AAnanseOnini::OnAttackPhaseChanged(EAnanseEnemyAttackPhase NewPhase)
{
	Super::OnAttackPhaseChanged(NewPhase);
	SetActorTickEnabled(true); // the base class turns tick off between attacks; Onini needs it for the trick
	if (bArtBody)
	{
		if (NewPhase == EAnanseEnemyAttackPhase::Telegraph)
		{
			// Rear up for the coil and the thrash, draw back for the lunge
			PlayClip(AttackHalfAngle > 90.f ? TEXT("Rear") : TEXT("Lunge"), false);
		}
		else if (NewPhase == EAnanseEnemyAttackPhase::Window && AttackHalfAngle > 90.f)
		{
			PlayClip(TEXT("Bite"), false);
		}
	}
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
	if (bArtBody && !IsAttacking() && Amount > 0.f && !bStretched && Phase != EAnanseOniniPhase::Defeated)
	{
		PlayClip(TEXT("Hit"), false);
	}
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

bool AAnanseOnini::CanAttack() const
{
	if (Phase == EAnanseOniniPhase::Trick)
	{
		// Reeling but still dangerous: he thrashes (only when the thrash timer lets him)
		return (bThrashing || IsAttacking()) && !bStretched && MoveAlpha < 0.f && !IsDefeated() && !IsImmobilised() && !IsHeldAsShield();
	}
	return Super::CanAttack();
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
	Say(TEXT(""), TEXT("Bind him now: L2"), 4.f);
	UE_LOG(LogAnanse, Log, TEXT("Onini takes the bait and stretches along the palm branch"));
}

void AAnanseOnini::PlayClip(FName Clip, bool bLoop)
{
	UAnimSequence* Seq = Clips.FindRef(Clip);
	if (!Seq || (Clip == CurrentClip && bLoop))
	{
		return;
	}
	CurrentClip = Clip;
	NextClip = NAME_None;
	GetMesh()->PlayAnimation(Seq, bLoop);
	ClipLeft = bLoop ? -1.f : Seq->GetPlayLength();
}

void AAnanseOnini::ShowBranchBody(bool bShow)
{
	if (!bArtBody)
	{
		return;
	}
	// The art body's own Stretch clip lies him along the branch: then the clip does it, not the segments
	if (Clips.Contains(TEXT("Stretch")) && Clips.Contains(TEXT("StretchHold")))
	{
		if (bShow)
		{
			if (CurrentClip != TEXT("Stretch") && CurrentClip != TEXT("StretchHold"))
			{
				PlayClip(TEXT("Stretch"), false);
				NextClip = TEXT("StretchHold");
			}
		}
		else
		{
			PlayClip(TEXT("Idle"), true);
		}
		return;
	}
	UStaticMesh* SegMesh = Cast<UStaticMesh>(AnanseArt::LoadIfPresent(TEXT("/Game/Ananse/Art/Characters/Onini/SM_Onini_BodySegment.SM_Onini_BodySegment")));
	if (bShow && SegMesh && PalmBranch && BranchBody.Num() == 0)
	{
		// Lay the body along the branch, 1 m pieces from end to end, in world space
		const FVector A = PalmBranch->GetStart() + FVector(0.f, 0.f, 30.f);
		const FVector B = PalmBranch->GetEnd() + FVector(0.f, 0.f, 30.f);
		const int32 N = FMath::Max(1, FMath::RoundToInt(FVector::Dist(A, B) / 100.f));
		const FVector Step = (B - A) / N;
		for (int32 i = 0; i < N; ++i)
		{
			USplineMeshComponent* Part = NewObject<USplineMeshComponent>(this);
			Part->SetMobility(EComponentMobility::Movable);
			Part->SetStaticMesh(SegMesh);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->RegisterComponent();
			Part->SetWorldTransform(FTransform::Identity);
			const float Taper = FMath::Lerp(1.f, 0.55f, (float)i / N);
			Part->SetStartAndEnd(A + Step * i, Step, A + Step * (i + 1), Step, false);
			Part->SetStartScale(FVector2D(Taper), false);
			Part->SetEndScale(FVector2D(FMath::Lerp(1.f, 0.55f, (float)(i + 1) / N)), true);
			BranchBody.Add(Part);
		}
	}
	for (USplineMeshComponent* Part : BranchBody)
	{
		Part->SetVisibility(bShow);
	}
	// The head stays: the skeletal body's coils hide while he lies stretched out
}

void AAnanseOnini::TieSilkBands()
{
	UStaticMesh* Band = Cast<UStaticMesh>(AnanseArt::LoadIfPresent(TEXT("/Game/Ananse/Art/Characters/Onini/SM_Onini_SilkBind.SM_Onini_SilkBind")));
	if (!Band || !PalmBranch || SilkBands.Num() > 0)
	{
		return;
	}
	const FVector A = PalmBranch->GetStart(), B = PalmBranch->GetEnd();
	const FRotator Along = (B - A).Rotation();
	for (const float T : { 1.f / 3.f, 2.f / 3.f })
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(Band);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetMobility(EComponentMobility::Movable);
		C->RegisterComponent();
		C->SetWorldLocationAndRotation(FMath::Lerp(A, B, T) + FVector(0.f, 0.f, 30.f), Along);
		C->SetWorldScale3D(FVector(1.f, 1.5f, 1.5f));
		SilkBands.Add(C);
	}
	BandAlpha = 0.f; // cinch: from loose to tight
	SetActorTickEnabled(true);
	UE_LOG(LogAnanse, Log, TEXT("Onini: silk bands tied at 1/3 and 2/3 of the branch"));
}

void AAnanseOnini::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (BandAlpha >= 0.f)
	{
		BandAlpha = FMath::Min(1.f, BandAlpha + DeltaSeconds / 0.6f);
		const float S = FMath::Lerp(1.5f, 1.f, FMath::InterpEaseOut(0.f, 1.f, BandAlpha, 3.f));
		for (UStaticMeshComponent* C : SilkBands)
		{
			C->SetWorldScale3D(FVector(1.f, S, S));
		}
		if (BandAlpha >= 1.f) { BandAlpha = -1.f; }
	}
	if (bArtBody && ClipLeft >= 0.f)
	{
		ClipLeft -= DeltaSeconds;
		if (ClipLeft <= 0.f && !IsAttacking())
		{
			const FName Next = NextClip;
			PlayClip(Next.IsNone() ? FName(TEXT("Idle")) : Next, true);
		}
	}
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
			ShowBranchBody(true);
			StretchLeft = StretchTime;
			SetActorEnableCollision(true);
			// Lie straight along the branch
			for (int32 i = 0; i < Segments.Num(); ++i)
			{
				Segments[i]->SetRelativeLocation(FVector(500.f - i * 90.f, 0.f, -40.f));
			}
		}
	}
	else if (!bStretched && !bTieOnArrival && Phase == EAnanseOniniPhase::Trick && !IsDefeated())
	{
		TrickTime += DeltaSeconds;
		ThrashLeft -= DeltaSeconds;
		if (TrickTime >= CalmAfter && !IsAttacking() && !IsImmobilised())
		{
			// Nobody bound him: he gathers himself and fights on (phase 2 again)
			Calms++;
			UE_LOG(LogAnanse, Log, TEXT("Onini calms down (%d) - back to phase 2"), Calms);
			EnterPhase(EAnanseOniniPhase::Composure);
			UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
			ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), MaxComposureValue * CalmComposure);
			AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 220.f), TEXT("ONINI GATHERS HIMSELF"), FLinearColor(1.f, 0.4f, 0.1f), 1.6f);
			Say(TEXT(""), TEXT("Onini recovers - break him again"), 4.f);
			if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
			{
				PC->SetObjective(NSLOCTEXT("Ananse", "OniniAgainObjective", "Defeat Onini"));
			}
		}
		else if (ThrashLeft <= 0.f && !IsAttacking() && !IsImmobilised())
		{
			// A wide, slow thrash: slip it
			ThrashLeft = ThrashEvery;
			TelegraphTime = 1.1f;
			AttackReach = 380.f;
			AttackHalfAngle = 180.f;
			AttackDamage = 12.f;
			bThrashing = true;
			if (AAnanseHungryGhost::PerformAttack())
			{
				Thrashes++;
				UE_LOG(LogAnanse, Log, TEXT("Onini thrashes (%d)"), Thrashes);
			}
			bThrashing = false;
		}
	}
	else if (bStretched && Phase == EAnanseOniniPhase::Trick)
	{
		StretchLeft -= DeltaSeconds;
		if (StretchLeft <= 0.f)
		{
			bStretched = false;
			ShowBranchBody(false);
			Say(TEXT(""), TEXT("He coils up again"), 3.f);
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
		ShowBranchBody(true);
		TieSilkBands();
		UE_LOG(LogAnanse, Log, TEXT("Onini is bound to the palm branch"));
	}
}
