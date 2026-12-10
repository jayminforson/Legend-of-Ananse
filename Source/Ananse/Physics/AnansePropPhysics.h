// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AnansePropPhysics.generated.h"

class AStaticMeshActor;
class UMaterialInterface;
class UJoltSubsystem;

/**
 * Gameplay-prop physics. Pots shatter into shards that tumble and settle; baskets, stools, calabashes and small pots
 * get knocked about by the thrown staff, by flung or thrown enemies and by blasts.
 *
 * With Settings > Physics: Jolt (the default) the props are Jolt Physics bodies: the level's static meshes (floors, walls,
 * big props) are registered as Jolt statics on the first knock. With Physics: Unreal they simulate on Chaos instead.
 * Characters and level collision stay on Chaos either way: props never push Ananse or enemies.
 *
 * At most MaxLiveBodies props move at once (the oldest shard goes first). Shards vanish after ShardLifetime seconds,
 * knocked props stop simulating once they've settled.
 */
UCLASS()
class ANANSE_API UAnansePropPhysics : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UAnansePropPhysics* Get(const UObject* WorldContext);

	/** Jolt is in use (the setting, and the Jolt subsystem exists in this world) */
	bool UsingJolt() const;

	/** Break a pot at Center into Count shards flying out at about Speed cm/s, in the pot's own material */
	void Shatter(const FVector& Center, UMaterialInterface* Material, int32 Count = 8, float Speed = 650.f, float Scale = 1.f);

	/** Shove every loose prop within Radius of Center: Velocity is the shove (cm/s), falling off with distance */
	void KnockProps(const FVector& Center, float Radius, const FVector& Velocity);

	/** A blast: knocks loose props outward from Center */
	void Blast(const FVector& Center, float Radius, float Speed = 900.f);

	int32 NumLiveBodies() const { return Live.Num(); }
	int32 NumLooseProps() const { return LooseProps.Num(); }
	int32 NumStatics() const { return NumStaticBodies; }
	const TArray<TWeakObjectPtr<AStaticMeshActor>>& GetLooseProps() const { return LooseProps; }
	bool IsSimulating(const AActor* Actor) const { return FindLive(Actor) != INDEX_NONE; }

	static constexpr int32 MaxLiveBodies = 40;
	static constexpr float ShardLifetime = 4.f;

	// UTickableWorldSubsystem
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UAnansePropPhysics, STATGROUP_Tickables); }

private:
	struct FLiveBody
	{
		TWeakObjectPtr<AStaticMeshActor> Actor;
		bool bShard = false;
		bool bJolt = false;
		int64 BodyID = -1;
		float Age = 0.f;
		float StillFor = 0.f;
		FVector LastLocation = FVector::ZeroVector;
	};

	UJoltSubsystem* Jolt() const;
	static void GiveSimpleCollision(class UStaticMesh* Mesh);
	void EnsureStatics();
	bool StartSimulating(AStaticMeshActor* Actor, bool bShard, float Mass, const FVector& Velocity);
	void StopSimulating(int32 Index, bool bDestroy);
	void MakeRoom();
	int32 FindLive(const AActor* Actor) const;

	TArray<FLiveBody> Live;
	TArray<TWeakObjectPtr<AStaticMeshActor>> LooseProps;
	TMap<TWeakObjectPtr<AActor>, float> KnockCooldown;
	bool bStaticsDone = false;
	int32 NumStaticBodies = 0;
	float LastFrameReport = 0.f;
};
