// Kinetic Shard - VORTEX card attack: a gravity well that drags enemies and energy barrels into one point,
// then implodes (kills everything pulled in and detonates the barrels -> chain reactions).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VortexWellActor.generated.h"

class UMaterialInstanceDynamic;

UCLASS()
class KINETICSHARD_API AVortexWellActor : public AActor
{
	GENERATED_BODY()

public:
	AVortexWellActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	static AVortexWellActor* Spawn(UWorld* World, const FVector& Location);

protected:
	void Implode();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Spinner;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CoreMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> HaloMID;
	float Age = 0.f;
	bool bDone = false;
};
