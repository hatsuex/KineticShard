// Kinetic Shard - gold jump pad: launches the player with a fixed velocity and refunds the air jump.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JumpPadActor.generated.h"

class UMaterialInstanceDynamic;

UCLASS()
class KINETICSHARD_API AJumpPadActor : public AActor
{
	GENERATED_BODY()

public:
	AJumpPadActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void SetLaunch(const FVector& InLaunch) { Launch = InLaunch; }

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlowMID;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Chevrons;

	FVector Launch = FVector(0.f, 0.f, 2200.f);
	float Cooldown = 0.f;
	float Age = 0.f;
	float Flash = 0.f;
};
