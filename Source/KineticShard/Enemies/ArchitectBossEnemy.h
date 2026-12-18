// Kinetic Shard - THE ARCHITECT: arena 8 final boss. A floating core wrapped in rotating armour plates.
//   Phase 1  aimed salvos. Deflected shots crack the plates (perfect deflects crack two); a bare core takes hits.
//   Phase 2  rotating floor lasers + Rusher / Valkyrie waves. The core only takes melee: reach it via blink anchors.
//   Phase 3  rapid energy orbs + hazardous floor quadrants. Any hit counts.
// The player still dies in one hit. 3 health segments (BossHitsPerPhase core hits each).
#pragma once

#include "CoreMinimal.h"
#include "Enemies/BaseEnemy.h"
#include "ArchitectBossEnemy.generated.h"

class AArenaManager;

UCLASS()
class KINETICSHARD_API AArchitectBossEnemy : public ABaseEnemy
{
	GENERATED_BODY()

public:
	AArchitectBossEnemy();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	virtual bool AbsorbHit(const FKineticHit& Hit, EEnemyHitResult& OutResult) override;
	virtual float GetHitRadiusBonus() const override;

	// --- HUD -----------------------------------------------------------------------------------------------
	int32 GetPhase() const { return Phase; }
	/** Remaining health of segment Index (0..2) as 0..1. */
	float GetSegmentHealth(int32 Index) const;
	bool IsCoreExposed() const;
	bool IsTransitioning() const { return TransitionTimer > 0.f; }
	int32 GetPlatesAlive() const { return PlatesAlive; }
	const TCHAR* GetPhaseHint() const;
	float GetDamageFlash() const { return DamageFlash; }

	/** Automation: apply one valid core hit regardless of the phase rules. */
	void DebugDamage();

protected:
	virtual void BuildVisual() override;
	virtual void TickAI(float DeltaSeconds, AKineticCharacter* Player) override;

	void TakeCoreHit(const FKineticHit& Hit);
	void EnterPhase(int32 NewPhase);
	void BreakPlates(int32 Count, const FVector& From);
	void RestorePlates();
	void FireSalvoShot(AKineticCharacter* Player, float Spread, float Speed, const FLinearColor& Color);
	void SpawnWave();
	void KillMinions();
	void UpdateLasers(float DeltaSeconds, AKineticCharacter* Player);
	void UpdateFloor(float DeltaSeconds, AKineticCharacter* Player);
	AArenaManager* GetArena() const;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> ArmorRoot;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> RingRoot;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> LaserRoot;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Plates;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> LaserMeshes;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> LaserCoreMeshes;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> LaserFloorMeshes;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LaserCoreMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LaserFloorMID;
	float LaserSparkTimer = 0.f;
	/** Phase 3: true once the warning cue played for the current floor cycle. */
	bool bFloorCuePlayed = false;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> SafeBars;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SafeMID;
	float SafeLabelAlpha = 0.f;
public:
	/** Phase 3: 0..1 visibility of the SAFE markers (HUD labels them). */
	float GetSafeMarkerAlpha() const { return SafeLabelAlpha; }
	FVector GetSafeSpot(int32 Index) const;
protected:
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> FloorTiles;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> CoreMesh;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CoreMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> PlateMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LaserMID;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> FloorMIDs;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> LaserSweepAudio;

	int32 Phase = 1;
	int32 HitsTaken = 0;
	int32 PlatesAlive = 4;
	float ExposedTimer = 0.f;
	float TransitionTimer = 0.f;
	float HitGrace = 0.f;
	float AttackTimer = 2.f;
	int32 SalvoLeft = 0;
	float SalvoTimer = 0.f;
	float WaveTimer = 0.f;
	bool bFirstWaveSpawned = false;
	float LaserYaw = 0.f;
	float FloorZ = 0.f;
	float DamageFlash = 0.f;
	float Age = 0.f;

	// Phase 3 floor quadrants: 0 off, 1 warning, 2 lethal.
	int32 FloorState[4] = { 0, 0, 0, 0 };
	float FloorTimer = 1.5f;
	int32 FloorCycle = 0;
};
