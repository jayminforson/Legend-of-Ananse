// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseStoryTrigger.generated.h"

class UBoxComponent;

UENUM(BlueprintType)
enum class EAnanseStoryStyle : uint8
{
	/** Centre-screen story card */
	Card,
	/** Short tutorial prompt at the bottom of the screen */
	Prompt
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAnanseStoryTriggered, class AAnanseStoryTrigger*, Trigger);

/**
 *  Shows a story card or tutorial prompt when Ananse walks in.
 *  Placeholder story lines are marked [TODO story] for Jaymin to write.
 */
UCLASS()
class ANANSE_API AAnanseStoryTrigger : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> Trigger;

public:

	AAnanseStoryTrigger();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	EAnanseStoryStyle Style = EAnanseStoryStyle::Prompt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story", meta=(MultiLine="true"))
	FText Body;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story", meta=(Units="s"))
	float Duration = 5.f;

	/** Shows a big area-name banner when fired (empty = none) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	FText AreaName;

	/** Sets the HUD objective line when fired (empty = leave it) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	FText Objective;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	bool bOnlyOnce = true;

	/** After the card, travel to this level (e.g. Lvl_Act1_Tano). Empty = stay */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	FName NextLevel;

	/** Ends the demo: after the card, show the end card and stop play */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story")
	bool bEndOfDemo = false;

	UFUNCTION(BlueprintCallable, Category="Story")
	void SetExtent(const FVector& HalfExtent);

	UFUNCTION(BlueprintPure, Category="Story")
	bool HasFired() const { return bFired; }

	UPROPERTY(BlueprintAssignable, Category="Story")
	FAnanseStoryTriggered OnTriggered;

	/** Fire as if Ananse walked in */
	void Fire(class AAnanseCharacter* Ananse);

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:

	bool bFired = false;
	FTimerHandle EndTimer;
};
