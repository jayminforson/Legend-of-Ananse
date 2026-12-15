// Legend of Ananse

#include "AnanseStoryFigure.h"
#include "Misc/Paths.h"
#include "AnanseArt.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AAnanseStoryFigure::AAnanseStoryFigure()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f)); // Manny faces +Y; the actor faces +X

	// Placeholder: a post, feet at the actor's origin
	Placeholder = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Placeholder"));
	Placeholder->SetupAttachment(RootComponent);
	Placeholder->SetStaticMesh(Cylinder.Object);
	Placeholder->SetRelativeLocation(FVector(0.f, 0.f, 80.f));
	Placeholder->SetRelativeScale3D(FVector(0.5f, 0.5f, 1.6f));
	Placeholder->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

FText AAnanseStoryFigure::GetDisplayName() const
{
	switch (Figure)
	{
	case EAnanseFigureKind::OwuoHerald: return NSLOCTEXT("Ananse", "OwuoHerald", "Owuo's Herald");
	case EAnanseFigureKind::OwuoHunter: return NSLOCTEXT("Ananse", "OwuoHunter", "Owuo's Hunter");
	case EAnanseFigureKind::OkonoreYaa: return NSLOCTEXT("Ananse", "OkonoreYaa", "Okonore Yaa");
	case EAnanseFigureKind::YaNsia: return NSLOCTEXT("Ananse", "YaNsia", "Ya Nsia");
	case EAnanseFigureKind::Owuo: return NSLOCTEXT("Ananse", "Owuo", "Owuo");
	default: return NSLOCTEXT("Ananse", "Ntikuma", "Ntikuma");
	}
}

void AAnanseStoryFigure::BeginPlay()
{
	Super::BeginPlay();

	const TCHAR* Path = AnanseArt::Ntikuma;
	float Scale = 0.76f;
	FLinearColor PostColor(0.9f, 0.55f, 0.2f);
	switch (Figure)
	{
	case EAnanseFigureKind::OkonoreYaa: Path = AnanseArt::OkonoreYaa; Scale = 0.95f; PostColor = FLinearColor(0.8f, 0.6f, 0.3f); break;
	case EAnanseFigureKind::YaNsia: Path = AnanseArt::YaNsia; Scale = 0.84f; PostColor = FLinearColor(0.7f, 0.5f, 0.35f); break;
	case EAnanseFigureKind::Owuo: Path = AnanseArt::Owuo; Scale = 1.43f; PostColor = FLinearColor(0.1f, 0.05f, 0.05f); break;
	case EAnanseFigureKind::OwuoHerald: Path = AnanseArt::OwuoHerald; Scale = 1.39f; PostColor = FLinearColor(0.5f, 0.05f, 0.05f); break;
	case EAnanseFigureKind::OwuoHunter: Path = AnanseArt::OwuoHunter; Scale = 1.10f; PostColor = FLinearColor(0.15f, 0.15f, 0.2f); break;
	default: break;
	}

	bUsingArtMesh = AnanseArt::ApplySkeletalMesh(Body, Path, Scale);
	Placeholder->SetVisibility(!bUsingArtMesh);
	Body->SetVisibility(bUsingArtMesh);
	if (!bUsingArtMesh)
	{
		Placeholder->SetRelativeScale3D(FVector(0.5f, 0.5f, 1.6f * Scale));
		Placeholder->SetRelativeLocation(FVector(0.f, 0.f, 80.f * Scale));
		if (UMaterialInstanceDynamic* MID = AnanseArt::FlatMID(Placeholder))
		{
			MID->SetVectorParameterValue(TEXT("Color"), PostColor);
		}
		return;
	}
	// What this figure carries (Ya Nsia's walking stick, Okonore Yaa's shuttle, Owuo's ladder on his back, the herald's
	// drum and rattle, the hunter's blade), by its art folder (.../Characters/<Owner>/SKM_<Owner>)
	const FString Owner = FPaths::GetBaseFilename(FPaths::GetPath(FString(Path)));
	AnanseArt::AttachHandProps(Body, *Owner);
}

void AAnanseStoryFigure::AttachProp(const TCHAR* PropName, FName Socket)
{
	UStaticMesh* Prop = AnanseArt::LoadProp(PropName);
	if (!Prop || !Body->DoesSocketExist(Socket))
	{
		return;
	}
	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Prop_%s"), PropName));
	Comp->SetStaticMesh(Prop);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetupAttachment(Body, Socket);
	Comp->RegisterComponent();
}
