// Kinetic Shard - Rusher: melee charger. Flashes before lunging in a straight line; contact is lethal.
#pragma once

#include "CoreMinimal.h"
#include "Enemies/BaseEnemy.h"
#include "RusherEnemy.generated.h"

UCLASS()
class KINETICSHARD_API ARusherEnemy : public ABaseEnemy
{
	GENERATED_BODY()

public:
	ARusherEnemy();
	virtual FVector GetAimPoint() const override;

protected:
	virtual void BuildVisual() override;
	virtual void TickAI(float DeltaSeconds, AKineticCharacter* Player) override;
	virtual void OnStunned() override;

	enum class EState : uint8 { Idle, Telegraph, Charge, Recover };
	EState State = EState::Idle;
	float StateTime = 0.f;
	FVector ChargeDir = FVector::ForwardVector;
	/** Floor under Me + Dir * Distance (no gap / ledge). */
	bool HasFloorAt(const FVector& Me, const FVector& Dir, float Distance) const;
	/** True if the straight charge line toward the target is floor all the way (sampled). */
	bool IsChargePathSolid(const FVector& Me, const FVector& Target) const;
	float HoldCheckTimer = 0.f;
	bool bHolding = false;

	float SightRange = 2700.f;
	float TelegraphTime = 0.38f;
	float ChargeSpeed = 1950.f;
	float ChargeTime = 1.4f;
	float RecoverTime = 0.85f;
	float ContactRadius = 115.f;
};
