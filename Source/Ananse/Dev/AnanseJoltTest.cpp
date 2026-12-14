// Jolt Physics spike: Ananse.JoltTest [count] [quit]
// Drops a pile of crates and pots in front of Ananse, simulated by Jolt (UnrealJolt plugin), on the ground
// under him (added to Jolt as a static body). After a few seconds it checks every body landed on the ground,
// none fell through, and they came to rest; and logs the cost of a Jolt step. Results: JOLTTEST lines.
#if !UE_BUILD_SHIPPING
#include "Ananse.h"
#include "Containers/Ticker.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "JoltSubsystem.h"

static FAutoConsoleCommandWithWorldAndArgs GAnanseJoltTestCommand(TEXT("Ananse.JoltTest"),
	TEXT("Ananse.JoltTest [count] [quit]: drops crates and pots simulated by Jolt and checks they land and settle (JOLTTEST lines)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bQuit = Args.Contains(TEXT("quit"));
		int32 Count = 16;
		for (const FString& A : Args) { if (A.IsNumeric()) { Count = FMath::Clamp(FCString::Atoi(*A), 1, 400); } }
		TWeakObjectPtr<UWorld> WeakWorld(World);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld, bQuit, Count, T = 0.f, Stage = 0,
			Bodies = TArray<TWeakObjectPtr<AActor>>(), GroundZ = 0.f, StartZ = 0.f, Frames = 0, FrameMs = 0.0, LastPos = TArray<FVector>()](float Dt) mutable
		{
			UWorld* W = WeakWorld.Get();
			APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
			APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			T += Dt;
			auto Done = [bQuit]() { if (bQuit) { FPlatformMisc::RequestExit(false); } return false; };
			if (!Pawn) { return T < 30.f; }
			UJoltSubsystem* Jolt = W->GetSubsystem<UJoltSubsystem>();
			if (Stage == 0)
			{
				if (T < 2.f) { return true; }
				if (!Jolt)
				{
					UE_LOG(LogAnanse, Display, TEXT("JOLTTEST FAIL: no Jolt subsystem in this world"));
					return Done();
				}
				// The ground under Ananse becomes a Jolt static body
				FHitResult Hit;
				FCollisionQueryParams Q; Q.AddIgnoredActor(Pawn);
				const FVector Front = Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 450.f;
				if (!W->LineTraceSingleByChannel(Hit, Front + FVector(0, 0, 200), Front - FVector(0, 0, 2000), ECC_WorldStatic, Q) || !Hit.GetActor())
				{
					UE_LOG(LogAnanse, Display, TEXT("JOLTTEST FAIL: no ground in front of Ananse"));
					return Done();
				}
				GroundZ = Hit.ImpactPoint.Z;
				const int64 GroundID = Jolt->AddStaticBody(Hit.GetActor(), 0.6f, 0.1f);
				UE_LOG(LogAnanse, Display, TEXT("JOLTTEST ground %s (Jolt body %lld) at z %.0f"), *Hit.GetActor()->GetName(), GroundID, GroundZ);
				UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
				UStaticMesh* Pot = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
				StartZ = GroundZ + 250.f;
				for (int32 i = 0; i < Count; ++i)
				{
					// a loose tower: four to a layer, each layer turned a little
					const int32 Layer = i / 4, Slot = i % 4;
					const FVector At = Hit.ImpactPoint + FVector((Slot % 2) * 55.f - 27.f, (Slot / 2) * 55.f - 27.f, 250.f + Layer * 60.f) + FVector(FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f), 0.f);
					FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					AStaticMeshActor* Box = W->SpawnActor<AStaticMeshActor>(At, FRotator(0.f, Layer * 17.f, 0.f), P);
					Box->SetMobility(EComponentMobility::Movable);
					Box->GetStaticMeshComponent()->SetStaticMesh(i % 3 == 2 ? Pot : Cube);
					Box->SetActorScale3D(FVector(0.45f));
					Box->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly); // Jolt moves it; Chaos doesn't simulate it
					Jolt->AddDynamicBody(Box, 0.5f, 0.15f, 20.f);
					Bodies.Add(Box);
				}
				UE_LOG(LogAnanse, Display, TEXT("JOLTTEST dropped %d bodies"), Bodies.Num());
				PC->SetControlRotation((Front - Pawn->GetActorLocation()).Rotation() + FRotator(-15.f, 0.f, 0.f));
				Stage = 1; T = 0.f;
				return true;
			}
			if (Stage == 1)
			{
				++Frames; FrameMs += Dt * 1000.0;
				if (T > 1.2f && T - Dt <= 1.2f) { UE_LOG(LogAnanse, Display, TEXT("JOLTTEST shot falling")); PC->ConsoleCommand(TEXT("shot"), true); }
				if (T > 4.f && LastPos.Num() == 0)
				{
					for (const TWeakObjectPtr<AActor>& B : Bodies) { LastPos.Add(B.IsValid() ? B->GetActorLocation() : FVector::ZeroVector); }
				}
				if (T < 5.f) { return true; }
				int32 Landed = 0, Through = 0, StillMoving = 0, Moved = 0;
				for (int32 i = 0; i < Bodies.Num(); ++i)
				{
					if (!Bodies[i].IsValid()) { continue; }
					const FVector L = Bodies[i]->GetActorLocation();
					if (L.Z < GroundZ - 30.f) { ++Through; }
					else if (L.Z < GroundZ + 200.f) { ++Landed; }
					if (L.Z < StartZ - 50.f) { ++Moved; }
					if (FVector::Dist(L, LastPos[i]) > 3.f) { ++StillMoving; }
				}
				UE_LOG(LogAnanse, Display, TEXT("JOLTTEST %s: bodies fell under Jolt (%d of %d moved down)"), Moved == Bodies.Num() ? TEXT("PASS") : TEXT("FAIL"), Moved, Bodies.Num());
				UE_LOG(LogAnanse, Display, TEXT("JOLTTEST %s: none fell through the ground (%d did)"), Through == 0 ? TEXT("PASS") : TEXT("FAIL"), Through);
				UE_LOG(LogAnanse, Display, TEXT("JOLTTEST %s: they landed on the ground (%d of %d)"), Landed == Bodies.Num() ? TEXT("PASS") : TEXT("FAIL"), Landed, Bodies.Num());
				UE_LOG(LogAnanse, Display, TEXT("JOLTTEST %s: the pile came to rest (%d still moving after 4 s)"), StillMoving == 0 ? TEXT("PASS") : TEXT("FAIL"), StillMoving);
				UE_LOG(LogAnanse, Display, TEXT("JOLTTEST frame time %.1f ms average over %d frames with %d Jolt bodies"), FrameMs / FMath::Max(1, Frames), Frames, Bodies.Num());
				PC->ConsoleCommand(TEXT("shot"), true);
				Stage = 2; T = 0.f;
				return true;
			}
			if (T < 1.f) { return true; }
			UE_LOG(LogAnanse, Display, TEXT("JOLTTEST DONE"));
			return Done();
		}));
	}));
#endif
