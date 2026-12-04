// Legend of Ananse

#include "AnanseShrine.h"
#include "AnanseCharacter.h"
#include "AnanseGameMode.h"
#include "AnansePlayerController.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AAnanseShrine::AAnanseShrine()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	Trigger->SetupAttachment(Root);
	Trigger->SetBoxExtent(FVector(250.f, 250.f, 200.f));
	Trigger->SetRelativeLocation(FVector(0.f, 0.f, 200.f));
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
	BaseMesh->SetupAttachment(Root);
	BaseMesh->SetStaticMesh(CylinderMesh.Object);
	BaseMesh->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	BaseMesh->SetRelativeScale3D(FVector(0.8f, 0.8f, 1.f));

	FlameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlameMesh"));
	FlameMesh->SetupAttachment(Root);
	FlameMesh->SetStaticMesh(SphereMesh.Object);
	FlameMesh->SetRelativeLocation(FVector(0.f, 0.f, 125.f));
	FlameMesh->SetRelativeScale3D(FVector(0.35f, 0.35f, 0.5f));
	FlameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	RespawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("RespawnPoint"));
	RespawnPoint->SetupAttachment(Root);
	RespawnPoint->SetRelativeLocation(FVector(150.f, 0.f, 0.f));
}

void AAnanseShrine::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &AAnanseShrine::HandleOverlap);
	FlameMaterial = FlameMesh->CreateAndSetMaterialInstanceDynamic(0);
	if (FlameMaterial)
	{
		FlameMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.2f, 0.25f));
	}
}

bool AAnanseShrine::IsActiveCheckpoint() const
{
	const AAnanseGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AAnanseGameMode>() : nullptr;
	return GameMode && GameMode->GetActiveCheckpoint() == this;
}

void AAnanseShrine::HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(OtherActor))
	{
		Activate(Ananse);
	}
}

void AAnanseShrine::Activate(AAnanseCharacter* Ananse)
{
	AAnanseGameMode* GameMode = GetWorld()->GetAuthGameMode<AAnanseGameMode>();
	if (!GameMode || IsActiveCheckpoint())
	{
		return;
	}
	GameMode->SetCheckpoint(this, RespawnPoint->GetComponentTransform());
	if (FlameMaterial)
	{
		FlameMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.6f, 0.1f));
	}
	if (AAnansePlayerController* PC = Ananse ? Cast<AAnansePlayerController>(Ananse->GetController()) : nullptr)
	{
		PC->ShowPrompt(LitPrompt, 3.f);
	}
}
