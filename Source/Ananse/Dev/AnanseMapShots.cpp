// Legend of Ananse
// Ananse.MapShots [quit]: before/after screenshots of the current map with its art sublevel, and fps on Low.
// At each viewpoint along the map's path: fps averaged over 3 s on Low scalability (MAPSHOT FPS lines), then a shot
// with the art sublevel (Saved/MapShots/<Map>_<i>_after.png), then one with the art sublevel hidden and the grey-box
// floors shown again (..._before.png). The art and floors are put back afterwards. MAPSHOT DONE ends it.

#if !UE_BUILD_SHIPPING

#include "CoreMinimal.h"
#include "Ananse.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "Scalability.h"

namespace AnanseMapShots
{
	struct FState
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACameraActor> Cam;
		TArray<FVector> Points;
		// Optional per-point camera (From, LookAt); a zero From means the default behind-and-above framing
		TMap<int32, TPair<FVector, FVector>> Frames;
		TArray<TWeakObjectPtr<AActor>> Floors;
		Scalability::FQualityLevels Saved;
		int32 Point = 0, Step = 0;
		float T = 0.f, FpsTime = 0.f;
		int32 FpsFrames = 0;
		float Worst = 0.f;
		TArray<float> Fps;
		bool bQuit = false;
		FString Map;
	};
	static TSharedPtr<FState> G;

	static void SetArt(bool bShow)
	{
		UWorld* W = G->World.Get();
		for (ULevelStreaming* L : W->GetStreamingLevels())
		{
			if (L && L->GetWorldAssetPackageName().EndsWith(TEXT("_Art")))
			{
				L->SetShouldBeVisible(bShow);
			}
		}
		for (const TWeakObjectPtr<AActor>& F : G->Floors)
		{
			if (F.IsValid()) { F->SetActorHiddenInGame(bShow); }
		}
	}

	static void Shot(const TCHAR* Kind)
	{
		const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("MapShots") / FString::Printf(TEXT("%s_%d_%s.png"), *G->Map, G->Point, Kind));
		UE_LOG(LogAnanse, Display, TEXT("MAPSHOT SHOT %s"), *File);
		G->World->GetFirstPlayerController()->ConsoleCommand(FString::Printf(TEXT("HighResShot 1 filename=\"%s\""), *File), true);
	}

	static bool Tick(float Dt)
	{
		UWorld* W = G.IsValid() ? G->World.Get() : nullptr;
		APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		if (!PC) { return false; }
		G->T += Dt;
		if (G->Point >= G->Points.Num())
		{
			float Sum = 0.f, Min = 1000.f;
			for (float F : G->Fps) { Sum += F; Min = FMath::Min(Min, F); }
			UE_LOG(LogAnanse, Display, TEXT("MAPSHOT FPS %s on Low: mean %.1f, lowest viewpoint %.1f, worst frame %.1f ms"), *G->Map, G->Fps.Num() ? Sum / G->Fps.Num() : 0.f, Min, G->Worst * 1000.f);
			Scalability::SetQualityLevels(G->Saved);
			UE_LOG(LogAnanse, Display, TEXT("MAPSHOT DONE"));
			if (G->bQuit) { FPlatformMisc::RequestExit(false); }
			return false;
		}
		const FVector P = G->Points[G->Point];
		switch (G->Step)
		{
		case 0: // place the camera: behind and above the path, looking along it
		{
			FVector From = P + FVector(-900.f, 350.f, 550.f);
			FVector LookAt = P + FVector(0.f, 0.f, 80.f);
			if (const TPair<FVector, FVector>* F = G->Frames.Find(G->Point))
			{
				From = F->Key; LookAt = F->Value;
			}
			G->Cam->SetActorLocationAndRotation(From, (LookAt - From).Rotation());
			PC->SetViewTarget(G->Cam.Get());
			Scalability::FQualityLevels Low = G->Saved;
			Low.SetFromSingleQualityLevel(0);
			Scalability::SetQualityLevels(Low);
			G->T = 0.f; G->FpsTime = 0.f; G->FpsFrames = 0; G->Step = 1;
			break;
		}
		case 1: // settle 1.5 s, then average 3 s of frames on Low
			if (G->T < 1.5f) { break; }
			G->FpsTime += FApp::GetDeltaTime(); ++G->FpsFrames; G->Worst = FMath::Max(G->Worst, (float)FApp::GetDeltaTime());
			if (G->T < 4.5f) { break; }
			G->Fps.Add(G->FpsFrames / FMath::Max(G->FpsTime, 0.001f));
			UE_LOG(LogAnanse, Display, TEXT("MAPSHOT FPS %s point %d (%s): %.1f on Low"), *G->Map, G->Point, *P.ToCompactString(), G->Fps.Last());
			Scalability::SetQualityLevels(G->Saved);
			G->T = 0.f; G->Step = 2;
			break;
		case 2: // with the art
			if (G->T < 1.0f) { break; }
			Shot(TEXT("after"));
			G->T = 0.f; G->Step = 3;
			break;
		case 3: // without it (the grey box as it was)
			if (G->T < 0.5f) { break; }
			SetArt(false);
			G->T = 0.f; G->Step = 4;
			break;
		case 4:
			if (G->T < 1.5f) { break; }
			Shot(TEXT("before"));
			G->T = 0.f; G->Step = 5;
			break;
		case 5:
			if (G->T < 0.5f) { break; }
			SetArt(true);
			G->T = 0.f; G->Step = 0; ++G->Point;
			break;
		}
		return true;
	}
}

static FAutoConsoleCommandWithWorldAndArgs GAnanseMapShotsCommand(TEXT("Ananse.MapShots"),
	TEXT("Ananse.MapShots [quit]: before/after shots of this map with its art sublevel, and fps on Low"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		using namespace AnanseMapShots;
		G = MakeShared<FState>();
		G->World = World;
		G->bQuit = Args.Contains(TEXT("quit"));
		G->Map = World->GetMapName();
		G->Map.RemoveFromStart(World->StreamingLevelsPrefix);
		G->Saved = Scalability::GetQualityLevels();
		// Viewpoints along each map's path (see Tools/maps/build_*.py)
		if (G->Map.Contains(TEXT("Prologue")))
		{
			G->Points = { FVector(1000, 0, 0), FVector(5000, 0, 0), FVector(8000, 0, 0), FVector(11000, 400, 0), FVector(13200, 400, 0) };
			// Funeral ground: from the pit ledge looking north, so the canopy, bier, drums and grave mounds are in frame
			// (the default framing looked south-east over the pit, away from all of them)
			G->Frames.Add(3, TPair<FVector, FVector>(FVector(11000, -1150, 520), FVector(11000, 1150, 120)));
		}
		else
		{
			G->Points = { FVector(1500, 0, 0), FVector(4400, 0, -140), FVector(6000, 0, 0), FVector(8500, 0, 0) };
		}
		for (TActorIterator<AActor> It(World); It; ++It)
		{
#if WITH_EDITOR
			if (It->IsHidden() && It->GetLevel() == World->PersistentLevel && It->GetActorLabel().EndsWith(TEXT("_Floor")))
			{
				G->Floors.Add(*It);
			}
#endif
		}
		UE_LOG(LogAnanse, Display, TEXT("MAPSHOT %s: %d viewpoints, %d grey-box floors to toggle"), *G->Map, G->Points.Num(), G->Floors.Num());
		FActorSpawnParameters P;
		G->Cam = World->SpawnActor<ACameraActor>(FVector::ZeroVector, FRotator::ZeroRotator, P);
		G->Cam->GetCameraComponent()->SetFieldOfView(70.f);
		G->Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&AnanseMapShots::Tick));
	}));

#endif
