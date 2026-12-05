// Legend of Ananse

#include "AnanseStoryTrigger.h"
#include "AnanseSettings.h"
#include "AnanseCharacter.h"
#include "AnansePlayerController.h"
#include "Ananse.h"
#include "Components/BoxComponent.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

AAnanseStoryTrigger::AAnanseStoryTrigger()
{
	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	RootComponent = Trigger;
	Trigger->SetBoxExtent(FVector(200.f, 600.f, 300.f));
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->ShapeColor = FColor::Cyan;
}

void AAnanseStoryTrigger::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &AAnanseStoryTrigger::HandleOverlap);

	// Ananse may start the level already inside (e.g. the intro card): no begin-overlap then
	FTimerHandle InitialCheck;
	GetWorldTimerManager().SetTimer(InitialCheck, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		TArray<AActor*> Inside;
		Trigger->GetOverlappingActors(Inside, AAnanseCharacter::StaticClass());
		if (Inside.Num() > 0)
		{
			Fire(Cast<AAnanseCharacter>(Inside[0]));
		}
	}), 0.5f, false);
}

void AAnanseStoryTrigger::SetExtent(const FVector& HalfExtent)
{
	Trigger->SetBoxExtent(HalfExtent);
}

void AAnanseStoryTrigger::HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(OtherActor))
	{
		Fire(Ananse);
	}
}

void AAnanseStoryTrigger::Fire(AAnanseCharacter* Ananse)
{
	if (bOnlyOnce && bFired)
	{
		return;
	}
	bFired = true;
	AAnansePlayerController* PC = Ananse ? Cast<AAnansePlayerController>(Ananse->GetController()) : nullptr;
	if (PC)
	{
		if (Style == EAnanseStoryStyle::Card)
		{
			PC->ShowTextCard(Title, Body, Duration);
		}
		else if (!Body.IsEmpty())
		{
			PC->ShowPrompt(Body, Duration);
		}
		if (!Objective.IsEmpty())
		{
			PC->SetObjective(Objective);
		}
		if (!AreaName.IsEmpty())
		{
			PC->ShowAreaBanner(AreaName);
		}
	}
	UE_LOG(LogAnanse, Log, TEXT("Story trigger %s: %s"), *GetName(), *(Title.IsEmpty() ? Body : Title).ToString());
	OnTriggered.Broadcast(this);

	if (!NextLevel.IsNone())
	{
		GetWorldTimerManager().SetTimer(EndTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UE_LOG(LogAnanse, Log, TEXT("Travelling to %s"), *NextLevel.ToString());
			AnanseSettings::SaveProgress(NextLevel.ToString(), FString(), Title.ToString());
			UGameplayStatics::OpenLevel(this, NextLevel);
		}), Duration, false);
		return;
	}

	if (bEndOfDemo && PC)
	{
		GetWorldTimerManager().SetTimer(EndTimer, FTimerDelegate::CreateWeakLambda(this, [WeakPC = TWeakObjectPtr<AAnansePlayerController>(PC)]()
		{
			if (AAnansePlayerController* P = WeakPC.Get())
			{
				P->ShowTextCard(NSLOCTEXT("Ananse", "EndTitle", "End of the Prologue"),
					NSLOCTEXT("Ananse", "EndBody", "Thank you for playing this early build of The Legend of Ananse.\nPress Esc for the menu."), 0.f);
				if (APawn* Pawn = P->GetPawn())
				{
					Pawn->DisableInput(P);
				}
			}
		}), Duration, false);
	}
}
