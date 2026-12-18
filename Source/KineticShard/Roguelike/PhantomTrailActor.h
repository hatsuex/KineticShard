// Kinetic Shard - Phantom Dash upgrade: a shock trail left behind an Air Dash that detonates after 1 second.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PhantomTrailActor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class KINETICSHARD_API APhantomTrailActor : public AActor
{
	GENERATED_BODY()

public:
	APhantomTrailActor();
	virtual void Tick(float DeltaSeconds) override;

	static APhantomTrailActor* SpawnTrail(UWorld* World, const FVector& From, const FVector& To, AActor* Owner);

protected:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Line;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LineMID;

	FVector A = FVector::ZeroVector;
	FVector B = FVector::ZeroVector;
	float Age = 0.f;
	float FuseTime = 1.f;
	float Width = 260.f;
};
