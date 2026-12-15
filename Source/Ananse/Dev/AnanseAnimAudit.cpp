// Ananse.AnimAudit: why do punches stretch the skin? Compares every cast mesh's bind pose with the skeleton it plays
// Manny's clips on, lists the skeleton's translation-retargeting modes, and checks the attack clips for limb bones
// that move or scale (they should only rotate). Dev only; writes ANIMAUDIT lines to the log.

#include "CoreMinimal.h"
#include "Ananse.h"
#include "Misc/Paths.h"
#include "AnanseArt.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/IConsoleManager.h"
#include "ReferenceSkeleton.h"
#include "AnanseEnemyBase.h"
#include "AnanseGraveKeeper.h"
#include "AnanseHungryGhost.h"
#include "AnanseOwuoHerald.h"
#include "Containers/Ticker.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "AIController.h"
#include "Animation/SkeletalMeshActor.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"

#if !UE_BUILD_SHIPPING
namespace
{
	const TCHAR* const AuditBones[] = {
		TEXT("pelvis"), TEXT("spine_01"), TEXT("spine_03"), TEXT("spine_05"), TEXT("neck_01"), TEXT("head"),
		TEXT("clavicle_r"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), TEXT("index_01_r"),
		TEXT("clavicle_l"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"),
		TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l") };

	const TCHAR* RetargetName(EBoneTranslationRetargetingMode::Type M)
	{
		switch (M)
		{
		case EBoneTranslationRetargetingMode::Animation: return TEXT("Animation");
		case EBoneTranslationRetargetingMode::Skeleton: return TEXT("Skeleton");
		case EBoneTranslationRetargetingMode::AnimationScaled: return TEXT("AnimationScaled");
		case EBoneTranslationRetargetingMode::AnimationRelative: return TEXT("AnimationRelative");
		case EBoneTranslationRetargetingMode::OrientAndScale: return TEXT("OrientAndScale");
		default: return TEXT("?");
		}
	}

	void AuditMesh(const TCHAR* Path)
	{
		const USkeletalMesh* Mesh = Cast<USkeletalMesh>(AnanseArt::LoadIfPresent(Path));
		if (!Mesh) { UE_LOG(LogAnanse, Display, TEXT("ANIMAUDIT MESH %s missing"), Path); return; }
		const USkeleton* Skel = Mesh->GetSkeleton();
		const FReferenceSkeleton& MRef = Mesh->GetRefSkeleton();
		const FReferenceSkeleton& SRef = Skel->GetReferenceSkeleton();
		UE_LOG(LogAnanse, Display, TEXT("ANIMAUDIT MESH %s skeleton %s bones %d/%d"), *Mesh->GetName(), *Skel->GetPathName(), MRef.GetNum(), SRef.GetNum());
		for (const TCHAR* B : AuditBones)
		{
			const int32 Mi = MRef.FindBoneIndex(B), Si = SRef.FindBoneIndex(B);
			if (Mi == INDEX_NONE || Si == INDEX_NONE) { UE_LOG(LogAnanse, Display, TEXT("ANIMAUDIT   %-12s missing"), B); continue; }
			const FTransform& M = MRef.GetRefBonePose()[Mi];
			const FTransform& S = SRef.GetRefBonePose()[Si];
			const float LenM = M.GetTranslation().Size(), LenS = S.GetTranslation().Size();
			const float RotDiff = FMath::RadiansToDegrees(M.GetRotation().AngularDistance(S.GetRotation()));
			const float DirDiff = LenM > 0.1f && LenS > 0.1f ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(M.GetTranslation() / LenM, S.GetTranslation() / LenS), -1.f, 1.f))) : 0.f;
			UE_LOG(LogAnanse, Display, TEXT("ANIMAUDIT   %-12s len %6.1f vs %6.1f (x%.2f) dir %5.1f deg, bind rot %5.1f deg, scale %s, retarget %s"),
				B, LenM, LenS, LenS > 0.1f ? LenM / LenS : 1.f, DirDiff, RotDiff, *M.GetScale3D().ToCompactString(),
				RetargetName(Skel->GetBoneTranslationRetargetingMode(Si)));
		}
	}

	void AuditClip(const TCHAR* Path)
	{
		const UAnimSequence* Seq = Cast<UAnimSequence>(AnanseArt::LoadIfPresent(Path));
		if (!Seq) { UE_LOG(LogAnanse, Display, TEXT("ANIMAUDIT CLIP %s missing"), Path); return; }
		const USkeleton* Skel = Seq->GetSkeleton();
		const FReferenceSkeleton& SRef = Skel->GetReferenceSkeleton();
		UE_LOG(LogAnanse, Display, TEXT("ANIMAUDIT CLIP %s %.2f s, skeleton %s, additive %d"), *Seq->GetName(), Seq->GetPlayLength(), *Skel->GetName(), (int32)Seq->AdditiveAnimType);
		for (const TCHAR* B : AuditBones)
		{
			const int32 Si = SRef.FindBoneIndex(B);
			if (Si == INDEX_NONE) { continue; }
			const FTransform& Ref = SRef.GetRefBonePose()[Si];
			float MaxMove = 0.f, MaxScale = 0.f;
			for (int32 k = 0; k <= 20; ++k)
			{
				FTransform T;
				Seq->GetBoneTransform(T, FSkeletonPoseBoneIndex(Si), Seq->GetPlayLength() * k / 20.0, true);
				MaxMove = FMath::Max(MaxMove, (T.GetTranslation() - Ref.GetTranslation()).Size());
				MaxScale = FMath::Max(MaxScale, (T.GetScale3D() - FVector::OneVector).GetAbsMax());
			}
			UE_LOG(LogAnanse, Display, TEXT("ANIMAUDIT   %-12s translation off the bind pose up to %5.1f cm, scale off 1 by up to %.3f"), B, MaxMove, MaxScale);
		}
	}
}

static FAutoConsoleCommand GAnanseAnimAuditCommand(TEXT("Ananse.AnimAudit"),
	TEXT("Ananse.AnimAudit: compare cast meshes' bind poses with their skeleton, list retarget modes, check attack clips for limb translation/scale"),
	FConsoleCommandDelegate::CreateLambda([]()
	{
		for (const TCHAR* M : { AnanseArt::Ananse, AnanseArt::HungryGhost, AnanseArt::GraveKeeper, AnanseArt::OwuoHerald, AnanseArt::OwuoHunter,
			AnanseArt::Ntikuma, AnanseArt::OkonoreYaa, AnanseArt::YaNsia, AnanseArt::Owuo, AnanseArt::RiverSpirit, AnanseArt::OniniBrood })
		{
			AuditMesh(M);
		}
		for (const TCHAR* C : {
			TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple") })
		{
			AuditMesh(C);
		}
		for (const TCHAR* C : {
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"),
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02"),
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03"),
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack") })
		{
			AuditClip(C);
		}
		UE_LOG(LogAnanse, Display, TEXT("ANIMAUDIT DONE"));
	}));

// Ananse.FightShots [quit]: three villains (hungry ghost, Grave-Keeper, herald) in a row facing the camera; screenshots of
// them calm, mid-wind-up (telegraph), mid-swing and the instant a hit lands, plus Ananse mid-punch. For glow and
// skin-stretch before/after grabs. FIGHTSHOT lines name each screenshot.
static FAutoConsoleCommandWithWorldAndArgs GAnanseFightShotsCommand(TEXT("Ananse.FightShots"),
	TEXT("Ananse.FightShots [quit]: screenshots of villains calm, winding up, swinging, on hit, and Ananse punching"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bQuit = Args.Contains(TEXT("quit"));
		TWeakObjectPtr<UWorld> WeakWorld(World);
		struct FState { TArray<TWeakObjectPtr<AAnanseEnemyBase>> Foes; float T = 0.f; int32 Step = 0; };
		TSharedRef<FState> St = MakeShared<FState>();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld, St, bQuit](float Dt)
		{
			UWorld* W = WeakWorld.Get();
			APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
			ACharacter* Me = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
			St->T += Dt;
			if (!Me) { return St->T < 30.f; }
			auto Shot = [PC](const TCHAR* What) { UE_LOG(LogAnanse, Display, TEXT("FIGHTSHOT %s"), What); PC->ConsoleCommand(TEXT("shot"), true); };
			float SunYaw = Me->GetActorRotation().Yaw;
			for (TActorIterator<ADirectionalLight> L(W); L; ++L) { SunYaw = L->GetActorForwardVector().Rotation().Yaw; }
			const FRotator Yaw(0.f, SunYaw, 0.f);
			const FVector Fwd = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
			switch (St->Step)
			{
			case 0:
				if (St->T < 3.f) { return true; }
				PC->SetControlRotation(FRotator(-8.f, Yaw.Yaw, 0.f));
				for (int32 i = 0; i < 3; ++i)
				{
					UClass* C = i == 0 ? AAnanseHungryGhost::StaticClass() : (i == 1 ? AAnanseGraveKeeper::StaticClass() : AAnanseOwuoHerald::StaticClass());
					FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					const FVector L = Me->GetActorLocation() + Fwd * 520.f + Right * (i - 1) * 260.f + FVector(0.f, 0.f, 20.f);
					if (AAnanseEnemyBase* E = W->SpawnActor<AAnanseEnemyBase>(C, L, FRotator(0.f, Yaw.Yaw + 180.f, 0.f), P))
					{
						if (AController* Ctl = E->GetController()) { Ctl->UnPossess(); }
						St->Foes.Add(E);
					}
				}
				St->Step = 1; St->T = 0.f; return true;
			case 1: if (St->T < 2.f) { return true; } Shot(TEXT("calm")); St->Step = 2; St->T = 0.f; return true;
			case 2:
				if (St->T < 0.5f) { return true; }
				for (auto& E : St->Foes) { if (E.IsValid()) { E->SetActorRotation(FRotator(0.f, Yaw.Yaw + 180.f, 0.f)); E->PerformAttack(); E->SetActorRotation(FRotator(0.f, Yaw.Yaw + 180.f, 0.f)); } }
				St->Step = 3; St->T = 0.f; return true;
			case 3: if (St->T < 0.3f) { return true; } Shot(TEXT("windup")); St->Step = 4; St->T = 0.f; return true;
			case 4:
				for (auto& E : St->Foes) { if (E.IsValid() && E->GetAttackPhase() == EAnanseEnemyAttackPhase::Window) { Shot(TEXT("swing")); St->Step = 5; St->T = 0.f; return true; } }
				if (St->T > 3.f) { St->Step = 5; St->T = 0.f; }
				return true;
			case 5:
				if (St->T < 2.5f) { return true; }
				for (auto& E : St->Foes) { if (E.IsValid()) { E->ReactToHit(Me->GetActorLocation(), 0.f); } }
				St->Step = 6; St->T = 0.f; return true;
			case 6: if (St->T < 0.03f) { return true; } Shot(TEXT("hit")); St->Step = 7; St->T = 0.f; return true;
			case 7:
				if (St->T < 1.f) { return true; }
				// Ananse mid-punch, seen from the front-left, villains out of the way
				for (auto& E : St->Foes) { if (E.IsValid()) { E->SetActorHiddenInGame(true); } }
				AnanseArt::PlayAttack(Me, 2, 1.2f);
				St->Step = 8; St->T = 0.f; return true;
			case 8:
				if (St->T < 0.45f) { return true; }
				PC->SetControlRotation(FRotator(-22.f, Me->GetActorRotation().Yaw + 150.f, 0.f));
				St->Step = 9; St->T = 0.f; return true;
			case 9: if (St->T < 0.05f) { return true; } Shot(TEXT("ananse_punch")); St->Step = 10; St->T = 0.f; return true;
			default:
				if (St->T < 2.f) { return true; }
				UE_LOG(LogAnanse, Display, TEXT("FIGHTSHOT DONE"));
				if (bQuit) { FPlatformMisc::RequestExit(false); }
				return false;
			}
		}));
	}));
// Ananse.CloseShots [quit]: close-ups of each humanoid's hands (rest pose) and mid-punch (MM_Attack_01 frozen at its
// strike), each on its own posed mesh with its own camera. CLOSESHOT lines name the screenshots in order.
static FAutoConsoleCommandWithWorldAndArgs GAnanseCloseShotsCommand(TEXT("Ananse.CloseShots"),
	TEXT("Ananse.CloseShots [quit]: hand and mid-punch close-ups of the humanoid cast"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bQuit = Args.Contains(TEXT("quit"));
		struct FCast { const TCHAR* Name; const TCHAR* Path; };
		TSharedRef<TArray<FCast>> Cast_ = MakeShared<TArray<FCast>>(TArray<FCast>{
			{ TEXT("Ananse"), AnanseArt::Ananse }, { TEXT("OkonoreYaa"), AnanseArt::OkonoreYaa }, { TEXT("YaNsia"), AnanseArt::YaNsia },
			{ TEXT("Ntikuma"), AnanseArt::Ntikuma }, { TEXT("HungryGhost"), AnanseArt::HungryGhost }, { TEXT("GraveKeeper"), AnanseArt::GraveKeeper },
			{ TEXT("OwuoHerald"), AnanseArt::OwuoHerald } });
		TWeakObjectPtr<UWorld> WeakWorld(World);
		struct FState { float T = 0.f; int32 Index = 0; int32 Phase = 0; TWeakObjectPtr<ASkeletalMeshActor> Body; TWeakObjectPtr<ACameraActor> Cam; };
		TSharedRef<FState> St = MakeShared<FState>();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld, Cast_, St, bQuit](float Dt)
		{
			UWorld* W = WeakWorld.Get();
			APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
			APawn* Me = PC ? PC->GetPawn() : nullptr;
			St->T += Dt;
			if (!Me) { return St->T < 30.f; }
			if (St->Phase == 0 && St->T < 3.f) { return true; }
			if (St->Index >= Cast_->Num())
			{
				UE_LOG(LogAnanse, Display, TEXT("CLOSESHOT DONE"));
				if (bQuit) { FPlatformMisc::RequestExit(false); }
				return false;
			}
			const FCast& C = (*Cast_)[St->Index];
			float SunYaw = Me->GetActorRotation().Yaw;
			for (TActorIterator<ADirectionalLight> L(W); L; ++L) { SunYaw = L->GetActorForwardVector().Rotation().Yaw; }
			const FRotator Yaw(0.f, SunYaw, 0.f);
			const FVector Base = Me->GetActorLocation() + Yaw.Vector() * 400.f - FVector(0.f, 0.f, 90.f);
			auto Aim = [&](const FVector& From, const FVector& At)
			{
				if (!St->Cam.IsValid()) { St->Cam = W->SpawnActor<ACameraActor>(From, (At - From).Rotation()); }
				St->Cam->SetActorLocationAndRotation(From, (At - From).Rotation());
				St->Cam->GetCameraComponent()->SetFieldOfView(40.f);
				PC->SetViewTarget(St->Cam.Get());
			};
			switch (St->Phase)
			{
			case 0:
			{
				Me->SetActorHiddenInGame(true);
				if (St->Body.IsValid()) { St->Body->Destroy(); }
				FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				ASkeletalMeshActor* A = W->SpawnActor<ASkeletalMeshActor>(Base, FRotator(0.f, Yaw.Yaw + 180.f - 90.f, 0.f), P);
				USkeletalMeshComponent* M = A->GetSkeletalMeshComponent();
				M->SetMobility(EComponentMobility::Movable);
				AnanseArt::ApplySkeletalMesh(M, C.Path, 1.f);
				M->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				if (UAnimSequence* Idle = Cast<UAnimSequence>(AnanseArt::LoadIfPresent(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"))))
				{
					M->PlayAnimation(Idle, true);
				}
				St->Body = A; St->Phase = 1; St->T = 0.f; return true;
			}
			case 1:
			{
				if (St->T < 0.6f) { return true; }
				USkeletalMeshComponent* M = St->Body->GetSkeletalMeshComponent();
				const FVector Hand = M->GetSocketLocation(TEXT("hand_r"));
				Aim(Hand + Yaw.Vector() * -95.f + FVector(0.f, 0.f, 15.f), Hand);
				St->Phase = 2; St->T = 0.f; return true;
			}
			case 2:
				if (St->T < 0.3f) { return true; }
				UE_LOG(LogAnanse, Display, TEXT("CLOSESHOT hands_%s"), C.Name);
				PC->ConsoleCommand(TEXT("shot"), true);
				St->Phase = 3; St->T = 0.f; return true;
			case 3:
			{
				if (St->T < 0.3f) { return true; }
				USkeletalMeshComponent* M = St->Body->GetSkeletalMeshComponent();
				if (UAnimSequence* Punch = Cast<UAnimSequence>(AnanseArt::LoadIfPresent(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"))))
				{
					M->PlayAnimation(Punch, false);
					M->SetPosition(Punch->GetPlayLength() * 0.42f, false);
					M->SetPlayRate(0.f);
				}
				const FVector Chest = M->GetSocketLocation(TEXT("spine_05"));
				const FVector Side = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
				Aim(Chest - Yaw.Vector() * 230.f + Side * 120.f + FVector(0.f, 0.f, 10.f), Chest);
				St->Phase = 4; St->T = 0.f; return true;
			}
			case 4:
				if (St->T < 0.4f) { return true; }
				UE_LOG(LogAnanse, Display, TEXT("CLOSESHOT punch_%s"), C.Name);
				PC->ConsoleCommand(TEXT("shot"), true);
				St->Phase = 5; St->T = 0.f; return true;
			default:
				if (St->T < 0.3f) { return true; }
				++St->Index; St->Phase = 0; St->T = 0.f; return true;
			}
		}));
	}));
// Ananse.MoveShots [quit]: every Mixamo move (AnanseArt::EMove) on a posed body, frozen at 25%, 45% and 65% of the clip,
// seen from the side: Ananse for his moves, a hungry ghost for the enemy attacks and reactions. MOVESHOT lines name the
// screenshots in order; MOVESHOT MISSING when a clip isn't imported.
static FAutoConsoleCommandWithWorldAndArgs GAnanseMoveShotsCommand(TEXT("Ananse.MoveShots"),
	TEXT("Ananse.MoveShots [quit]: side views of every imported Mixamo move"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bQuit = Args.Contains(TEXT("quit"));
		using AnanseArt::EMove;
		struct FShot { EMove Move; const TCHAR* Name; bool bEnemy; };
		TSharedRef<TArray<FShot>> Shots = MakeShared<TArray<FShot>>(TArray<FShot>{
			{ EMove::LightA, TEXT("L1"), false }, { EMove::LightB, TEXT("L2"), false }, { EMove::LightC, TEXT("L3"), false },
			{ EMove::ComboEnder, TEXT("L4"), false }, { EMove::HeavySlash, TEXT("H0"), false }, { EMove::Spin360, TEXT("H1"), false },
			{ EMove::LLHFinisher, TEXT("H2"), false }, { EMove::Launcher, TEXT("H3"), false }, { EMove::Whirlwind, TEXT("H4"), false },
			{ EMove::AirStrike, TEXT("A1"), false }, { EMove::AirSlam, TEXT("A2"), false }, { EMove::Kick, TEXT("K1"), false },
			{ EMove::SlipBack, TEXT("SlipBack"), false }, { EMove::SlipLeft, TEXT("SlipLeft"), false }, { EMove::SlipRight, TEXT("SlipRight"), false },
			{ EMove::SlipForward, TEXT("SlipForward"), false }, { EMove::Throw, TEXT("Throw"), false }, { EMove::Catch, TEXT("Catch"), false },
			{ EMove::GhostClaw, TEXT("GhostClaw"), true }, { EMove::Swipe, TEXT("Swipe"), true }, { EMove::HeavyPunch, TEXT("HeavyPunch"), true },
			{ EMove::HitFront, TEXT("HitFront"), true }, { EMove::HitHead, TEXT("HitHead"), true }, { EMove::HitLeft, TEXT("HitLeft"), true },
			{ EMove::HitRight, TEXT("HitRight"), true }, { EMove::HitBack, TEXT("HitBack"), true }, { EMove::Stunned, TEXT("Stunned"), true },
			{ EMove::Knockdown, TEXT("Knockdown"), true }, { EMove::GetUp, TEXT("GetUp"), true } });
		TWeakObjectPtr<UWorld> WeakWorld(World);
		struct FState { float T = 0.f; int32 Index = 0; int32 Frame = 0; TWeakObjectPtr<ASkeletalMeshActor> Body; TWeakObjectPtr<ACameraActor> Cam; };
		TSharedRef<FState> St = MakeShared<FState>();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld, Shots, St, bQuit](float Dt)
		{
			static const float Fractions[] = { 0.25f, 0.45f, 0.65f };
			UWorld* W = WeakWorld.Get();
			APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
			APawn* Me = PC ? PC->GetPawn() : nullptr;
			St->T += Dt;
			if (!Me) { return St->T < 30.f; }
			if (St->Index == 0 && St->Frame == 0 && !St->Body.IsValid() && St->T < 3.f) { return true; }
			if (St->Index >= Shots->Num())
			{
				UE_LOG(LogAnanse, Display, TEXT("MOVESHOT DONE"));
				if (bQuit) { FPlatformMisc::RequestExit(false); }
				return false;
			}
			const FShot& S = (*Shots)[St->Index];
			UAnimSequence* Clip = AnanseArt::MoveClip(S.Move);
			if (!Clip)
			{
				UE_LOG(LogAnanse, Display, TEXT("MOVESHOT MISSING %s"), S.Name);
				++St->Index; St->Frame = 0; return true;
			}
			float SunYaw = Me->GetActorRotation().Yaw;
			for (TActorIterator<ADirectionalLight> L(W); L; ++L) { SunYaw = L->GetActorForwardVector().Rotation().Yaw; }
			const FRotator Yaw(0.f, SunYaw, 0.f);
			const FVector Base = Me->GetActorLocation() + Yaw.Vector() * 400.f - FVector(0.f, 0.f, 90.f);
			if (!St->Body.IsValid())
			{
				Me->SetActorHiddenInGame(true);
				FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				St->Body = W->SpawnActor<ASkeletalMeshActor>(Base, FRotator(0.f, Yaw.Yaw + 180.f - 90.f, 0.f), P);
				St->Body->GetSkeletalMeshComponent()->SetMobility(EComponentMobility::Movable);
				St->Cam = W->SpawnActor<ACameraActor>(Base, FRotator::ZeroRotator);
				St->Cam->GetCameraComponent()->SetFieldOfView(50.f);
				PC->SetViewTarget(St->Cam.Get());
				St->T = 0.f; St->Frame = -1;
			}
			USkeletalMeshComponent* M = St->Body->GetSkeletalMeshComponent();
			if (St->Frame == -1)
			{
				AnanseArt::ApplySkeletalMesh(M, S.bEnemy ? AnanseArt::HungryGhost : AnanseArt::Ananse, 1.f);
				M->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				M->PlayAnimation(Clip, false);
				M->SetPlayRate(0.f);
				St->Frame = 0; St->T = 0.f; return true;
			}
			if (St->Frame >= 3)
			{
				// The screenshot is taken when the next frame renders, so the pose and camera stay until it has
				if (St->T < 0.3f) { return true; }
				++St->Index; St->Frame = -1; St->Body->Destroy(); St->Body.Reset(); St->Cam->Destroy(); St->Cam.Reset(); St->T = 0.f;
				return true;
			}
			if (St->T < 0.35f) { return true; }
			if (St->T < 0.4f)
			{
				M->SetPosition(Clip->GetPlayLength() * Fractions[St->Frame], false);
				const FVector Chest = Base + FVector(0.f, 0.f, 100.f);
				const FVector Side = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
				const FVector From = Chest - Yaw.Vector() * 150.f + Side * 380.f;
				St->Cam->SetActorLocationAndRotation(From, (Chest - From).Rotation());
				St->T = 0.4f; return true;
			}
			if (St->T < 0.7f) { return true; }
			UE_LOG(LogAnanse, Display, TEXT("MOVESHOT %s_%d"), S.Name, St->Frame);
			// Named files (Saved/MoveShots/<Move>_<frame>.png), so a dropped or late shot can't shift the labels
			PC->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=\"%s\""),
				*FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("MoveShots") / FString::Printf(TEXT("%s_%d.png"), S.Name, St->Frame))), true);
			St->T = 0.f;
			++St->Frame;
			return true;
		}));
	}));
#endif

