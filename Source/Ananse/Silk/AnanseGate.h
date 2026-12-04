// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseGate.generated.h"

class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAnanseGateEvent, AAnanseGate*, Gate);

/** A gate that slides by OpenOffset when opened (e.g. by a silk lever) */
UCLASS()
class ANANSE_API AAnanseGate : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

public:

	AAnanseGate();

	UFUNCTION(BlueprintCallable, Category="Gate")
	void Open();

	UFUNCTION(BlueprintPure, Category="Gate")
	bool IsOpen() const { return bOpen; }

	/** Fully open once the slide has finished */
	UFUNCTION(BlueprintPure, Category="Gate")
	bool IsFullyOpen() const { return bOpen && Alpha >= 1.f; }

	/** How far the gate moves when opening (relative to its closed position) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gate")
	FVector OpenOffset = FVector(0.f, 0.f, -390.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gate", meta=(ClampMin="0.05", Units="s"))
	float OpenTime = 1.f;

	UPROPERTY(BlueprintAssignable, Category="Gate")
	FAnanseGateEvent OnOpened;

	/** Opens by itself once every enemy listed here is defeated (encounter gate) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Gate")
	TArray<TObjectPtr<class AAnanseEnemyBase>> OpenWhenDefeated;

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

private:

	void CheckEncounter();
	FTimerHandle EncounterTimer;

	FVector ClosedLocation = FVector::ZeroVector;
	float Alpha = 0.f;
	bool bOpen = false;
};
