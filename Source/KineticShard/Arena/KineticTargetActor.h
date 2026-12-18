// Kinetic Shard - anything that is not an enemy but reacts to player attacks (energy barrels, laser switches,
// boss armour / core). KineticCombat's cone / radius / segment queries strike these automatically.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Enemies/BaseEnemy.h"
#include "KineticTargetActor.generated.h"

UCLASS(Abstract)
class KINETICSHARD_API AKineticTargetActor : public AActor
{
	GENERATED_BODY()

public:
	AKineticTargetActor();

	virtual bool CanBeStruck() const { return !bSpent; }
	virtual FVector GetStrikePoint() const { return GetActorLocation(); }
	virtual float GetStrikeRadius() const { return 60.f; }
	/** Returns true when the hit was consumed (stops piercing shots). */
	virtual bool OnStruck(const FKineticHit& Hit) { return false; }

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	bool bSpent = false;
};
