// Kinetic Shard - Valkyrie: hovering drone that fires 3-round plasma bursts. Ideal Grapple / Air Dash target.
#pragma once

#include "CoreMinimal.h"
#include "Enemies/BaseEnemy.h"
#include "ValkyrieEnemy.generated.h"

UCLASS()
class KINETICSHARD_API AValkyrieEnemy : public ABaseEnemy
{
	GENERATED_BODY()

public:
	AValkyrieEnemy();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BuildVisual() override;
	virtual void TickAI(float DeltaSeconds, AKineticCharacter* Player) override;
	virtual void OnStunned() override;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> Rotors;

	enum class EState : uint8 { Hover, Telegraph, Burst };
	EState State = EState::Hover;
	float StateTime = 0.f;
	float NextAttack = 1.2f;
	int32 ShotsLeft = 0;
	float ShotTimer = 0.f;
	FVector Anchor = FVector::ZeroVector;
	float RotorSpin = 0.f;

	float AttackInterval = 2.4f;
	float TelegraphTime = 0.5f;
	float ShotSpeed = 2100.f;
	float Range = 5200.f;
};
