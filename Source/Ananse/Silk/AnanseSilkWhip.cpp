// Legend of Ananse

#include "AnanseSilkWhip.h"
#include "AnanseEnemyBase.h"
#include "CableComponent.h"
#include "Engine/World.h"

AAnanseSilkWhip::AAnanseSilkWhip()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Thread = CreateDefaultSubobject<UCableComponent>(TEXT("Thread"));
	Thread->SetupAttachment(RootComponent);
	Thread->CableWidth = 2.2f;
	Thread->NumSegments = 12;
	Thread->NumSides = 4;
	Thread->SolverIterations = 2;
	Thread->CableGravityScale = 0.05f;
	Thread->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

AAnanseSilkWhip* AAnanseSilkWhip::Spawn(UWorld* World, AActor* InFrom, AActor* InTo, float Duration)
{
	if (!World || !InFrom || !InTo)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAnanseSilkWhip* Whip = World->SpawnActor<AAnanseSilkWhip>(AAnanseSilkWhip::StaticClass(), InFrom->GetActorLocation(), FRotator::ZeroRotator, Params);
	if (Whip)
	{
		Whip->From = InFrom;
		Whip->To = InTo;
		Whip->TimeLeft = Duration;
		Whip->Tick(0.f);
	}
	return Whip;
}

void AAnanseSilkWhip::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TimeLeft -= DeltaSeconds;
	AActor* A = From.Get();
	AActor* B = To.Get();
	const AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(B);
	if (!A || !B || TimeLeft <= 0.f || (Enemy && Enemy->IsDefeated() && Enemy->IsHidden()))
	{
		Destroy();
		return;
	}
	const FVector Start = A->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	const FVector End = B->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	SetActorLocation(Start);
	Thread->SetAttachEndToComponent(RootComponent);
	Thread->EndLocation = End - Start;
	Thread->CableLength = FMath::Max(FVector::Dist(Start, End) * 0.98f, 10.f);
}
