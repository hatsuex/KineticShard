// Kinetic Shard - ARENA 00 // TRAINING stage director. Owns the five tutorial stages: spawns each stage's
// enemies / cards, tracks the steps the player has shown, opens the stage door when the stage is done and
// puts the player back at the stage checkpoint (never a full reset) after a death or R.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/ArenaTypes.h"
#include "TrainingDirector.generated.h"

class AArenaManager;
class ABaseEnemy;
class AKineticCharacter;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/** One line of the on-screen stage card: big key chips + what to do. */
struct FTrainingStep
{
	FString Keys;   // e.g. "CTRL + SPACE" (drawn as key chips, split on '+' / '/')
	FString Label;
	bool bDone = false;
};

UCLASS()
class KINETICSHARD_API ATrainingDirector : public AActor
{
	GENERATED_BODY()

public:
	ATrainingDirector();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called once the training layout is loaded: builds the doors and starts stage 1. */
	void Begin(AArenaManager* InArena);
	/** Death / R: back to the current stage checkpoint, stage content respawned. */
	void RestartStage();
	/** Player stepped into the exit portal (stage 5 goal). */
	void NotifyPortalEntered();
	/** Automation: jump straight to a stage (doors before it open). */
	void DebugSkipToStage(int32 NewStage);
	/** Automation: kills the live stage enemies with the given source. */
	void DebugKillStageEnemies(EKillSource Source);

	// --- HUD ---
	int32 GetStage() const { return Stage; }
	bool IsComplete() const { return Stage >= 5; }
	FString GetStageTitle() const;
	void GetSteps(TArray<FTrainingStep>& Out) const;
	FString GetFlash(float& OutAge) const;
	float GetStageStartRealTime() const { return StageStartReal; }

protected:
	void StartStage(int32 NewStage, bool bMovePlayer);
	void CompleteStage();
	void SpawnStageContent();
	void ClearStageContent();
	ABaseEnemy* SpawnStageEnemy(EEnemyType Type, const FVector& Surface, const FVector& LookAt);
	void OnStageEnemyDied(ABaseEnemy* Enemy, EKillSource Source);
	void BuildDoor(int32 Index, float X);
	void Flash(const FString& Text);
	AKineticCharacter* GetPlayer() const;

	UPROPERTY(Transient) TObjectPtr<AArenaManager> Arena;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TArray<TObjectPtr<USceneComponent>> Doors;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> DoorBlocks;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> DoorGlow;
	TArray<float> DoorOpen;      // 0 closed .. 1 sunk into the floor
	TArray<bool> bDoorOpening;

	TArray<TWeakObjectPtr<ABaseEnemy>> StageEnemies;
	int32 Stage = 0;
	FVector Checkpoint = FVector::ZeroVector;
	float CheckpointYaw = 0.f;
	bool bMidCheckpoint = false;
	bool bTargetDown = false;
	float RespawnTargetTimer = 0.f;
	float StageStartReal = 0.f;

	// Steps the player has demonstrated in the current stage.
	bool bSawMove = false;
	bool bSawWallrun = false;
	bool bSawSlide = false;
	bool bSawThrowAnchor = false;
	bool bSawBlink = false;
	bool bSawCard = false;
	bool bSawSensory = false;
	bool bSawPad = false;

	FString FlashText;
	float FlashTime = -100.f;
};
