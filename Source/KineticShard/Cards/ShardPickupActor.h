// Kinetic Shard - floating Soul Card shard pickup.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/ArenaTypes.h"
#include "ShardPickupActor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class KINETICSHARD_API AShardPickupActor : public AActor
{
	GENERATED_BODY()

public:
	AShardPickupActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	static AShardPickupActor* SpawnPickup(UWorld* World, const FVector& Location, ECardType Card, bool bDropped);

	ECardType GetCardType() const { return CardType; }

protected:
	void Build();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Spinner;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GlowMID;

	ECardType CardType = ECardType::Kunai;
	bool bDropped = false;
	bool bBuilt = false;
	float Age = 0.f;
	FVector BaseLocation = FVector::ZeroVector;
	float CollectRadius = 130.f;
	float FullFlashTime = -10.f;
};
