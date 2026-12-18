// Kinetic Shard - Laser Turret: stationary tower sweeping a lethal red beam across the arena.
// Low beams must be jumped, high beams slid under. Any hit on its glowing core shatters it.
#pragma once

#include "CoreMinimal.h"
#include "Enemies/BaseEnemy.h"
#include "LaserTurretEnemy.generated.h"

UCLASS()
class KINETICSHARD_API ALaserTurretEnemy : public ABaseEnemy
{
	GENERATED_BODY()

public:
	ALaserTurretEnemy();
	virtual void BeginPlay() override;
	virtual FVector GetAimPoint() const override;

	/** True when a horizontal beam A->B intersects the player's hit-box (sliding lowers it). */
	static bool BeamHitsPlayer(const AKineticCharacter* Player, const FVector& A, const FVector& B, float HalfThickness);

protected:
	virtual void BuildVisual() override;
	virtual void TickAI(float DeltaSeconds, AKineticCharacter* Player) override;
	virtual void OnStunned() override;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> Head;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> TurretBody;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BeamGlow;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BeamCore;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BeamMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BeamCoreMID;

	float Yaw = 0.f;
	float Age = 0.f;
	float BeamHeight = 45.f;
	float FloorZ = 0.f;
	bool bHighBeam = false;

public:
	void SetHighBeam(bool bHigh);
};
