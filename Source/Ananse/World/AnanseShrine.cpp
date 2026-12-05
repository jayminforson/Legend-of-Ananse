// Legend of Ananse

#include "AnanseShrine.h"
#include "AnanseSettings.h"
#include "Kismet/GameplayStatics.h"
#include "AnanseArt.h"
#include "AnanseCharacter.h"
#include "AnanseGameMode.h"
#include "AnansePlayerController.h"
#include "AnanseAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AnanseFeedback.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/PointLightComponent.h"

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

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 160.f));
	Glow->SetIntensity(3000.f);
	Glow->SetAttenuationRadius(800.f);
	Glow->SetLightColor(FLinearColor(1.f, 0.75f, 0.3f));
	Glow->SetCastShadows(false);

	RespawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("RespawnPoint"));
	RespawnPoint->SetupAttachment(Root);
	RespawnPoint->SetRelativeLocation(FVector(150.f, 0.f, 0.f));
}

void AAnanseShrine::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &AAnanseShrine::HandleOverlap);
	FlameMaterial = AnanseArt::FlatMID(FlameMesh);
	if (FlameMaterial)
	{
		FlameMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.75f, 0.55f, 0.15f)); // dim gold until lit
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

void AAnanseShrine::SetTriggerExtent(const FVector& HalfExtent)
{
	Trigger->SetBoxExtent(HalfExtent);
}

void AAnanseShrine::Activate(AAnanseCharacter* Ananse)
{
	AAnanseGameMode* GameMode = GetWorld()->GetAuthGameMode<AAnanseGameMode>();
	// Shrines always restore Ananse
	if (Ananse)
	{
		if (UAbilitySystemComponent* ASC = Ananse->GetAbilitySystemComponent())
		{
			const float Max = ASC->GetNumericAttribute(UAnanseAttributeSet::GetMaxHealthAttribute());
			if (ASC->GetNumericAttribute(UAnanseAttributeSet::GetHealthAttribute()) < Max)
			{
				ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), Max);
				AnanseFeedback::AddNumber(GetWorld(), Ananse->GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("RESTORED"), FLinearColor(0.4f, 1.f, 0.5f), 1.2f);
			}
		}
	}
	if (!GameMode || IsActiveCheckpoint())
	{
		return;
	}
	GameMode->SetCheckpoint(this, RespawnPoint->GetComponentTransform());
	// Ananse Ntontan: the web remembers the last shrine lit
	{
		const AAnansePlayerController* SavePC = Ananse ? Cast<AAnansePlayerController>(Ananse->GetController()) : nullptr;
		const FString Place = SavePC && !SavePC->GetAreaBanner().IsEmpty() ? SavePC->GetAreaBanner().ToString() : UGameplayStatics::GetCurrentLevelName(this);
		AnanseSettings::SaveProgress(UGameplayStatics::GetCurrentLevelName(this), GetName(), Place);
	}
	if (FlameMaterial)
	{
		FlameMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.85f, 0.2f));
		Glow->SetIntensity(12000.f);
	}
	if (AAnansePlayerController* PC = Ananse ? Cast<AAnansePlayerController>(Ananse->GetController()) : nullptr)
	{
		PC->ShowPrompt(LitPrompt, 3.f);
	}
}
