// Kinetic Shard - Aegis: slow shield bearer. Front energy shield blocks katana / kunai / surge.
// Kill it from behind, with Scatter / Meteor Slam / Shatter Wave, a deflected shot or Shield Breaker.
#pragma once

#include "CoreMinimal.h"
#include "Enemies/BaseEnemy.h"
#include "AegisEnemy.generated.h"

UCLASS()
class KINETICSHARD_API AAegisEnemy : public ABaseEnemy
{
	GENERATED_BODY()

public:
	AAegisEnemy();
	virtual bool IsShieldBlocking(const FKineticHit& Hit) const override;
	virtual FVector GetAimPoint() const override;

protected:
	virtual void BuildVisual() override;
	virtual void TickAI(float DeltaSeconds, AKineticCharacter* Player) override;
	virtual void OnStunned() override;

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ShieldMID;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ShieldMesh;

	enum class EState : uint8 { Advance, WindUp, Recover };
	EState State = EState::Advance;
	float StateTime = 0.f;
	mutable float ShieldFlash = 0.f;

	float WalkSpeed = 240.f;
	float TurnRate = 75.f;
	float BashRange = 240.f;
	float WindUpTime = 0.45f;
	float RecoverTime = 0.9f;
};
