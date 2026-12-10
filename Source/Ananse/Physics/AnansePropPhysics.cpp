// Legend of Ananse

#include "AnansePropPhysics.h"

#include "Ananse.h"
#include "AnanseSettings.h"
#include "AnanseEnemyBase.h"
#include "AnanseStaffProjectile.h"
#include "JoltSubsystem.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	/** Meshes that count as loose props (knockable), if they're also small */
	const TCHAR* LooseNames[] = { TEXT("Basket"), TEXT("Calabash"), TEXT("Stool"), TEXT("ClayPot"), TEXT("BrokenPot"), TEXT("MortarPestle"), TEXT("Crate"), TEXT("Debris") };
	constexpr float LooseMaxSize = 140.f;   // cm, the biggest side of a loose prop
	constexpr float SettleSpeed = 4.f;      // cm/s: slower than this...
	constexpr float SettleTime = 1.f;       // ...for this long, and a knocked prop is done
	constexpr float KnockCooldownTime = 0.25f;

	bool IsLooseMesh(const UStaticMeshComponent* Mesh)
	{
		if (!Mesh || !Mesh->GetStaticMesh())
		{
			return false;
		}
		const FString Name = Mesh->GetStaticMesh()->GetName();
		bool bNamed = false;
		for (const TCHAR* Loose : LooseNames)
		{
			bNamed |= Name.Contains(Loose);
		}
		return bNamed && Mesh->Bounds.BoxExtent.GetMax() * 2.f <= LooseMaxSize;
	}

	/** Moving props never shove characters (they stay on Chaos) or block the camera */
	void IgnoreCharacters(UStaticMeshComponent* Mesh)
	{
		Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
}

/** Physics (Jolt or Chaos) needs simple collision shapes; meshes imported with only complex collision get one from their bounds:
 *  a sphere for round things (pots, calabashes), a box for the rest */
void UAnansePropPhysics::GiveSimpleCollision(UStaticMesh* Mesh)
{
	UBodySetup* Body = Mesh ? Mesh->GetBodySetup() : nullptr;
	if (!Body || Body->AggGeom.GetElementCount() > 0)
	{
		return;
	}
	const FBox Box = Mesh->GetBoundingBox();
	const FString Name = Mesh->GetName();
	if (Name.Contains(TEXT("Pot")) || Name.Contains(TEXT("Calabash")))
	{
		FKSphereElem Sphere(Box.GetExtent().GetMin());
		Sphere.Center = Box.GetCenter();
		Body->AggGeom.SphereElems.Add(Sphere);
	}
	else
	{
		FKBoxElem BoxElem(Box.GetSize().X, Box.GetSize().Y, Box.GetSize().Z);
		BoxElem.Center = Box.GetCenter();
		Body->AggGeom.BoxElems.Add(BoxElem);
	}
	Body->CollisionTraceFlag = CTF_UseDefault;
	Body->InvalidatePhysicsData();
	Body->CreatePhysicsMeshes();
	UE_LOG(LogAnanse, Log, TEXT("Prop physics: %s had no simple collision, gave it a %s"), *Name, Body->AggGeom.SphereElems.Num() ? TEXT("sphere") : TEXT("box"));
}

UAnansePropPhysics* UAnansePropPhysics::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UAnansePropPhysics>() : nullptr;
}

UJoltSubsystem* UAnansePropPhysics::Jolt() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UJoltSubsystem>() : nullptr;
}

bool UAnansePropPhysics::UsingJolt() const
{
	return AnanseSettings::Get().bJoltPhysics && Jolt() != nullptr;
}

void UAnansePropPhysics::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	for (TActorIterator<AStaticMeshActor> It(&InWorld); It; ++It)
	{
		if (IsLooseMesh(It->GetStaticMeshComponent()))
		{
			LooseProps.Add(*It);
			GiveSimpleCollision(It->GetStaticMeshComponent()->GetStaticMesh());
		}
	}
	UE_LOG(LogAnanse, Log, TEXT("Prop physics: %d loose props, %s"), LooseProps.Num(), UsingJolt() ? TEXT("Jolt") : TEXT("Unreal (Chaos)"));
}

void UAnansePropPhysics::EnsureStatics()
{
	if (bStaticsDone || !UsingJolt() || !Jolt()->GetBodyInterface())
	{
		return;
	}
	bStaticsDone = true;
	const double Start = FPlatformTime::Seconds();
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
		if (!Mesh || !Mesh->GetStaticMesh() || Mesh->Mobility != EComponentMobility::Static || IsLooseMesh(Mesh)
			|| Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision || Mesh->GetCollisionResponseToChannel(ECC_WorldStatic) == ECR_Ignore)
		{
			continue;
		}
		if (Jolt()->AddStaticBody(*It, 0.7f, 0.05f) >= 0)
		{
			++NumStaticBodies;
		}
	}
	UE_LOG(LogAnanse, Log, TEXT("Prop physics: %d level meshes registered as Jolt statics in %.0f ms"), NumStaticBodies, (FPlatformTime::Seconds() - Start) * 1000.0);
}

int32 UAnansePropPhysics::FindLive(const AActor* Actor) const
{
	return Live.IndexOfByPredicate([Actor](const FLiveBody& B) { return B.Actor.Get() == Actor; });
}

void UAnansePropPhysics::MakeRoom()
{
	while (Live.Num() >= MaxLiveBodies)
	{
		// The oldest shard goes first; if there are none, the oldest prop stops where it is
		int32 Oldest = INDEX_NONE;
		for (int32 i = 0; i < Live.Num(); ++i)
		{
			if (Oldest == INDEX_NONE || (Live[i].bShard && !Live[Oldest].bShard) || (Live[i].bShard == Live[Oldest].bShard && Live[i].Age > Live[Oldest].Age))
			{
				Oldest = i;
			}
		}
		StopSimulating(Oldest, Live[Oldest].bShard);
	}
}

bool UAnansePropPhysics::StartSimulating(AStaticMeshActor* Actor, bool bShard, float Mass, const FVector& Velocity)
{
	UStaticMeshComponent* Mesh = Actor ? Actor->GetStaticMeshComponent() : nullptr;
	if (!Mesh)
	{
		return false;
	}
	MakeRoom();
	FLiveBody Body;
	Body.Actor = Actor;
	Body.bShard = bShard;
	Body.LastLocation = Actor->GetActorLocation();
	Mesh->SetMobility(EComponentMobility::Movable);
	IgnoreCharacters(Mesh);

	if (UsingJolt())
	{
		EnsureStatics();
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly); // Jolt moves it; Chaos doesn't simulate it
		Body.BodyID = Jolt()->AddDynamicBody(Actor, 0.6f, bShard ? 0.25f : 0.15f, Mass);
		if (Body.BodyID >= 0)
		{
			Body.bJolt = true;
			const FVector Spin = bShard ? FMath::VRand() * FMath::FRandRange(4.f, 12.f) : FMath::VRand() * 2.f;
			Jolt()->JoltSetLinearAndAngularVelocity(Body.BodyID, Velocity, Spin);
			// Clay on beaten earth: things tumble a few metres, then stop (Jolt has no rolling friction of its own)
			Jolt()->JoltSetLinearDamping(Body.BodyID, bShard ? 0.4f : 1.5f);
			Jolt()->JoltSetAngularDamping(Body.BodyID, bShard ? 1.f : 3.f);
		}
	}
	if (!Body.bJolt)
	{
		// Unreal (Chaos), and the fallback for a mesh Jolt can't make a body from
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Mesh->SetCollisionObjectType(ECC_PhysicsBody);
		Mesh->SetSimulatePhysics(true);
		if (!Mesh->IsSimulatingPhysics())
		{
			return false;
		}
		Mesh->SetMassOverrideInKg(NAME_None, Mass);
		Mesh->SetPhysicsLinearVelocity(Velocity);
		if (bShard)
		{
			Mesh->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * FMath::FRandRange(250.f, 700.f));
		}
		Mesh->SetLinearDamping(bShard ? 0.4f : 1.5f);
		Mesh->SetAngularDamping(bShard ? 1.f : 3.f);
	}
	Live.Add(Body);
	return true;
}

void UAnansePropPhysics::StopSimulating(int32 Index, bool bDestroy)
{
	if (!Live.IsValidIndex(Index))
	{
		return;
	}
	const FLiveBody Body = Live[Index];
	Live.RemoveAtSwap(Index);
	AStaticMeshActor* Actor = Body.Actor.Get();
	if (!Actor)
	{
		return;
	}
	if (Body.bJolt && Jolt())
	{
		Jolt()->RemoveDynamicBody(Actor);
	}
	else if (UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent())
	{
		Mesh->SetSimulatePhysics(false);
	}
	if (bDestroy)
	{
		Actor->Destroy();
	}
	else if (UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent())
	{
		// A settled prop is solid again, where it came to rest
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Mesh->SetCollisionObjectType(ECC_WorldDynamic);
		Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
}

void UAnansePropPhysics::Shatter(const FVector& Center, UMaterialInterface* Material, int32 Count, float Speed, float Scale)
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!Cube || !GetWorld())
	{
		return;
	}
	int32 Made = 0;
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector Out = FMath::VRand().GetSafeNormal2D();
		const FVector Where = Center + Out * FMath::FRandRange(10.f, 25.f) * Scale + FVector(0.f, 0.f, FMath::FRandRange(15.f, 45.f) * Scale);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Shard = GetWorld()->SpawnActor<AStaticMeshActor>(Where, FMath::VRand().Rotation(), Params);
		if (!Shard)
		{
			continue;
		}
		UStaticMeshComponent* Mesh = Shard->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(Cube);
		if (Material)
		{
			Mesh->SetMaterial(0, Material);
		}
		Mesh->SetCastShadow(false);
		Shard->SetActorScale3D(FVector(FMath::FRandRange(0.08f, 0.16f), FMath::FRandRange(0.06f, 0.12f), FMath::FRandRange(0.025f, 0.045f)) * Scale);
		Shard->Tags.Add(TEXT("AnanseShard"));
		const FVector Velocity = Out * Speed * FMath::FRandRange(0.5f, 1.1f) + FVector(0.f, 0.f, FMath::FRandRange(200.f, 450.f));
		if (StartSimulating(Shard, true, 0.4f, Velocity))
		{
			++Made;
		}
		else
		{
			Shard->Destroy();
		}
	}
	UE_LOG(LogAnanse, Log, TEXT("Prop physics: pot shattered into %d shards (%s), %d bodies live"), Made, UsingJolt() ? TEXT("Jolt") : TEXT("Chaos"), Live.Num());
}

void UAnansePropPhysics::KnockProps(const FVector& Center, float Radius, const FVector& Velocity)
{
	const float Now = GetWorld()->GetTimeSeconds();
	for (int32 i = LooseProps.Num() - 1; i >= 0; --i)
	{
		AStaticMeshActor* Prop = LooseProps[i].Get();
		if (!Prop)
		{
			LooseProps.RemoveAtSwap(i);
			continue;
		}
		const UStaticMeshComponent* Mesh = Prop->GetStaticMeshComponent();
		const float Dist = FMath::Max(0.f, FVector::Dist(Mesh->Bounds.Origin, Center) - Mesh->Bounds.SphereRadius * 0.5f);
		if (Dist > Radius)
		{
			continue;
		}
		const float* Cool = KnockCooldown.Find(Prop);
		if (Cool && Now < *Cool)
		{
			continue;
		}
		KnockCooldown.Add(Prop, Now + KnockCooldownTime);
		const float Falloff = FMath::Lerp(1.f, 0.4f, Dist / FMath::Max(Radius, 1.f));
		const FVector Shove = Velocity * Falloff + FVector(0.f, 0.f, 120.f);
		const float Mass = FMath::Clamp(Mesh->Bounds.BoxExtent.GetMax() * 0.15f, 1.5f, 12.f);
		const int32 Existing = FindLive(Prop);
		if (Existing != INDEX_NONE)
		{
			FLiveBody& Body = Live[Existing];
			Body.StillFor = 0.f;
			if (Body.bJolt)
			{
				Jolt()->JoltActivateBody(Body.BodyID);
				Jolt()->JoltAddCentralImpulse(Body.BodyID, Shove * Mass);
			}
			else
			{
				Prop->GetStaticMeshComponent()->AddImpulse(Shove, NAME_None, true);
			}
		}
		else
		{
			StartSimulating(Prop, false, Mass, Shove);
		}
		UE_LOG(LogAnanse, Log, TEXT("Prop physics: knocked %s (%s)"), *Prop->GetName(), UsingJolt() ? TEXT("Jolt") : TEXT("Chaos"));
	}
}

void UAnansePropPhysics::Blast(const FVector& Center, float Radius, float Speed)
{
	for (const TWeakObjectPtr<AStaticMeshActor>& Weak : TArray<TWeakObjectPtr<AStaticMeshActor>>(LooseProps))
	{
		if (AStaticMeshActor* Prop = Weak.Get())
		{
			const FVector Away = (Prop->GetActorLocation() - Center).GetSafeNormal2D();
			KnockCooldown.Remove(Prop);
			const FVector Loc = Prop->GetActorLocation();
			if (FVector::Dist(Loc, Center) <= Radius)
			{
				KnockProps(Loc, 1.f, Away * Speed + FVector(0.f, 0.f, Speed * 0.4f));
			}
		}
	}
}

void UAnansePropPhysics::Tick(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld() || DeltaTime <= 0.f)
	{
		return;
	}
	// Register the level as Jolt statics once everything's loaded and begun play, before the first pot breaks
	if (!bStaticsDone && UsingJolt() && World->GetTimeSeconds() > 0.2f)
	{
		EnsureStatics();
	}

	// Things flying through the air knock props: the thrown staff, thrown or flung enemies
	if (LooseProps.Num() > 0)
	{
		for (TActorIterator<AAnanseStaffProjectile> It(World); It; ++It)
		{
			const FVector V = It->GetVelocity();
			if (V.SizeSquared() > FMath::Square(300.f))
			{
				KnockProps(It->GetActorLocation(), 70.f, V * 0.5f);
			}
		}
		for (TActorIterator<AAnanseEnemyBase> It(World); It; ++It)
		{
			const FVector V = It->GetVelocity();
			if (!It->IsDefeated() && (It->IsBeingThrown() || V.SizeSquared() > FMath::Square(650.f)))
			{
				KnockProps(It->GetActorLocation() - FVector(0.f, 0.f, 40.f), 110.f, V * 0.8f);
			}
		}
	}

	for (int32 i = Live.Num() - 1; i >= 0; --i)
	{
		FLiveBody& Body = Live[i];
		AStaticMeshActor* Actor = Body.Actor.Get();
		if (!Actor)
		{
			Live.RemoveAtSwap(i);
			continue;
		}
		Body.Age += DeltaTime;
		const FVector Loc = Actor->GetActorLocation();
		const float Speed = FVector::Dist(Loc, Body.LastLocation) / DeltaTime;
		Body.LastLocation = Loc;
		Body.StillFor = Speed < SettleSpeed ? Body.StillFor + DeltaTime : 0.f;
		if (Loc.Z < -20000.f)
		{
			StopSimulating(i, true); // fell out of the world
		}
		else if (Body.bShard && Body.Age > ShardLifetime)
		{
			StopSimulating(i, true);
		}
		else if (!Body.bShard && Body.Age > 0.5f && Body.StillFor > SettleTime)
		{
			StopSimulating(i, false);
		}
	}
}

// --- Ananse.PropTest [jolt|unreal] [secs] [quit]: shatter a pot every 0.4 s in front of Ananse and log the frame rate ---

#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Misc/OutputDeviceRedirector.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"

namespace
{
	struct FPropTestRun
	{
		TArray<float> Frames;
		float Elapsed = 0.f;
		float NextShatter = 0.f;
		float Duration = 20.f;
		int32 MaxLive = 0;
		bool bQuit = false;
		bool bShot = false;
		FString Resting;
		TWeakObjectPtr<AStaticMeshActor> Knocked;
		FVector KnockedFrom = FVector::ZeroVector;
		bool bKnocked = false;
		FDelegateHandle Handle;
		TWeakObjectPtr<UWorld> World;
	};
	TSharedPtr<FPropTestRun> GPropTest;

	void PropTestTick(float DeltaTime)
	{
		FPropTestRun& R = *GPropTest;
		UWorld* World = R.World.Get();
		UAnansePropPhysics* Props = UAnansePropPhysics::Get(World);
		APawn* Pawn = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
		if (!Props || !Pawn)
		{
			return;
		}
		R.Elapsed += DeltaTime;
		R.Frames.Add(DeltaTime);
		R.MaxLive = FMath::Max(R.MaxLive, Props->NumLiveBodies());
		if (!R.bKnocked && R.Elapsed > 1.f)
		{
			// Knock the loose prop nearest Ananse, as a thrown staff would
			R.bKnocked = true;
			float Best = TNumericLimits<float>::Max();
			for (const TWeakObjectPtr<AStaticMeshActor>& P : Props->GetLooseProps())
			{
				if (P.IsValid() && FVector::Dist(P->GetActorLocation(), Pawn->GetActorLocation()) < Best)
				{
					Best = FVector::Dist(P->GetActorLocation(), Pawn->GetActorLocation());
					R.Knocked = P;
				}
			}
			if (AStaticMeshActor* P = R.Knocked.Get())
			{
				R.KnockedFrom = P->GetActorLocation();
				Props->KnockProps(R.KnockedFrom, 60.f, FVector(700.f, 300.f, 150.f));
			}
		}
		if (R.Elapsed >= R.NextShatter && R.Elapsed < R.Duration - 3.5f)
		{
			R.NextShatter = R.Elapsed + 0.4f;
			const FVector Front = Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 300.f + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), 0.f);
			UMaterialInterface* Clay = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
			Props->Shatter(Front, Clay, 8);
			Props->KnockProps(Front, 250.f, FVector(FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-500.f, 500.f), 200.f));
		}
		if (!R.bShot && R.Elapsed > R.Duration - 1.5f)
		{
			// Shards that are still about: how many rest on the ground (not hanging in the air or sunk into it)?
			int32 Shards = 0, Resting = 0;
			for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
			{
				if (!It->Tags.Contains(TEXT("AnanseShard"))) { continue; }
				++Shards;
				FHitResult Hit;
				FCollisionQueryParams Q(SCENE_QUERY_STAT(AnanseShardRest), false, *It);
				const FVector L = It->GetActorLocation();
				if (World->LineTraceSingleByChannel(Hit, L + FVector(0, 0, 30), L - FVector(0, 0, 60), ECC_Visibility, Q) && FMath::Abs(Hit.ImpactPoint.Z - L.Z) < 12.f) { ++Resting; }
			}
			R.Resting = FString::Printf(TEXT("%d of %d shards resting on the ground"), Resting, Shards);
			if (AStaticMeshActor* P = R.Knocked.Get())
			{
				R.Resting += FString::Printf(TEXT("; knocked %s moved %.0f cm and %s"), *P->GetStaticMeshComponent()->GetStaticMesh()->GetName(),
					FVector::Dist(P->GetActorLocation(), R.KnockedFrom), Props->IsSimulating(P) ? TEXT("is still moving") : TEXT("has settled"));
			}
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("TestLogs") / FString::Printf(TEXT("proptest_%s.png"), Props->UsingJolt() ? TEXT("jolt") : TEXT("unreal")), false, false);
			R.bShot = true;
		}
		if (R.Elapsed >= R.Duration)
		{
			TArray<float> Sorted = R.Frames;
			Sorted.Sort([](float A, float B) { return A > B; });
			float Sum = 0.f;
			for (float F : R.Frames) { Sum += F; }
			const float Avg = R.Frames.Num() / FMath::Max(Sum, 0.001f);
			const float P1 = 1.f / FMath::Max(Sorted[FMath::Min(Sorted.Num() - 1, Sorted.Num() / 100)], 0.001f);
			const float Worst = 1.f / FMath::Max(Sorted[0], 0.001f);
			UE_LOG(LogAnanse, Display, TEXT("PROPTEST DONE: %s, %d statics, %d loose props, most bodies live at once %d (cap %d), fps average %.0f, 1%% low %.0f, worst frame %.0f fps; %s"),
				Props->UsingJolt() ? TEXT("Jolt") : TEXT("Unreal"), Props->NumStatics(), Props->NumLooseProps(), R.MaxLive, UAnansePropPhysics::MaxLiveBodies, Avg, P1, Worst, *R.Resting);
			FCoreDelegates::OnEndFrame.Remove(R.Handle);
			const bool bQuit = R.bQuit;
			GPropTest.Reset();
			if (bQuit)
			{
				GLog->Flush();
				FPlatformMisc::RequestExit(false);
			}
		}
	}

	FAutoConsoleCommandWithWorldAndArgs PropTestCmd(TEXT("Ananse.PropTest"), TEXT("Ananse.PropTest [jolt|unreal] [secs] [quit]: break pots in front of Ananse and log fps"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (GPropTest.IsValid() || !World)
			{
				return;
			}
			GPropTest = MakeShared<FPropTestRun>();
			GPropTest->World = World;
			for (const FString& A : Args)
			{
				if (A == TEXT("jolt")) { AnanseSettings::Get().bJoltPhysics = true; }
				else if (A == TEXT("unreal")) { AnanseSettings::Get().bJoltPhysics = false; }
				else if (A == TEXT("quit")) { GPropTest->bQuit = true; }
				else if (A.IsNumeric()) { GPropTest->Duration = FCString::Atof(*A); }
			}
			GPropTest->Handle = FCoreDelegates::OnEndFrame.AddLambda([]()
			{
				static double Last = FPlatformTime::Seconds();
				const double Now = FPlatformTime::Seconds();
				const float Dt = (float)FMath::Min(Now - Last, 0.5);
				Last = Now;
				if (GPropTest.IsValid()) { PropTestTick(Dt); }
			});
			UE_LOG(LogAnanse, Display, TEXT("PROPTEST: %s for %.0f s"), AnanseSettings::Get().bJoltPhysics ? TEXT("Jolt") : TEXT("Unreal"), GPropTest->Duration);
		}));
}
