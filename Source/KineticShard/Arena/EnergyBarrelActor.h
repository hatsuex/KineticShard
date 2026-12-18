// Kinetic Shard - explosive energy barrel. Slash it, throw the katana through it or bounce a deflected shot
// into it: it detonates, shatters every enemy around it, sets off neighbouring barrels (chain) and blasts a
// nearby player away (free rocket-jump, never lethal).
#pragma once

#include "CoreMinimal.h"
#include "Arena/KineticTargetActor.h"
#include "EnergyBarrelActor.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UCLASS()
class KINETICSHARD_API AEnergyBarrelActor : public AKineticTargetActor
{
	GENERATED_BODY()

public:
	AEnergyBarrelActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual FVector GetStrikePoint() const override { return GetActorLocation() + FVector(0.f, 0.f, 70.f); }
	virtual float GetStrikeRadius() const override { return 55.f; }
	virtual bool CanBeStruck() const override { return !bSpent && !bPrimed && Age >= ArmTime(); }
	virtual bool OnStruck(const FKineticHit& Hit) override;

	/** Detonate after Delay seconds (chain reactions). */
	void Prime(float Delay);
	bool IsPrimed() const { return bPrimed; }

	/** Extra radius from upgrades (Phase 6). */
	static float RadiusMultiplier;

protected:
	static float ArmTime();
	void Explode();

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CoreMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ShellMID;
	float Age = 0.f;
	float FuseTimer = 0.f;
	bool bPrimed = false;
};
