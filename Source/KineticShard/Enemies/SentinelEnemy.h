// Kinetic Shard - Sentinel: stationary marksman. 0.6s red laser telegraph, then a fast deflectable shot.
#pragma once

#include "CoreMinimal.h"
#include "Enemies/BaseEnemy.h"
#include "SentinelEnemy.generated.h"

UCLASS()
class KINETICSHARD_API ASentinelEnemy : public ABaseEnemy
{
	GENERATED_BODY()

public:
	ASentinelEnemy();
	virtual FVector GetAimPoint() const override;

protected:
	virtual void BuildVisual() override;
	virtual void TickAI(float DeltaSeconds, AKineticCharacter* Player) override;
	virtual void OnStunned() override;
	virtual void Tick(float DeltaSeconds) override;

	void UpdateLaser(const FVector& From, const FVector& To, float Intensity);
	void HideLaser();
	FVector GetEyeLocation() const;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Laser;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LaserMID;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Head;

	enum class EState : uint8 { Idle, Aiming, Cooldown };
	EState State = EState::Idle;
	float StateTime = 0.f;
	FVector LockedTarget = FVector::ZeroVector;

	float AimTime = 0.6f;
	float CooldownTime = 1.35f;
	float ShotSpeed = 2700.f;
	float Range = 5200.f;
};
