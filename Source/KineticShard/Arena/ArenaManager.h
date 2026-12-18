// Kinetic Shard - builds arenas from data (instanced geometry + actors), owns lighting/atmosphere,
// tracks enemies, kill-Z, timer and the exit portal. ResetArena() is a ~0 cost respawn (no level load).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/ArenaTypes.h"
#include "Core/KineticSaveGame.h"
#include "ArenaManager.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UDecalComponent;
class UMaterialInstanceDynamic;
class ADirectionalLight;
class ASkyLight;
class AExponentialHeightFog;
class APostProcessVolume;
class ASkyAtmosphere;
class AExitPortalActor;
class ABaseEnemy;
class AKineticCharacter;

UCLASS()
class KINETICSHARD_API AArenaManager : public AActor
{
	GENERATED_BODY()

public:
	AArenaManager();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Builds geometry + actors for a layout. Loop >= 1 enables endless scaling. */
	void LoadArena(int32 LayoutIndex, int32 Loop);
	/** Instant reset of the current arena: respawns every dynamic actor and the player. */
	void ResetArena();
	/** Removes every spawned actor (enemies, pickups, projectiles, FX). */
	void ClearDynamic();

	/** Run arenas only (the training layout sits after them and is never part of a run / arena select). */
	int32 GetNumLayouts() const { return NumRunLayouts; }
	int32 GetTrainingIndex() const { return NumRunLayouts; }
	bool IsTraining() const { return LayoutIndex == NumRunLayouts && NumRunLayouts > 0; }
	const FArenaLayout* GetLayout() const { return Layouts.IsValidIndex(LayoutIndex) ? &Layouts[LayoutIndex] : nullptr; }
	const FArenaLayout* GetLayoutAt(int32 Index) const { return Layouts.IsValidIndex(Index) ? &Layouts[Index] : nullptr; }
	int32 GetLayoutIndex() const { return LayoutIndex; }
	int32 GetLoop() const { return Loop; }
	float GetDifficulty() const { return 1.f + 0.15f * Loop; }

	int32 GetAliveEnemies() const { return AliveEnemies; }
	int32 GetTotalEnemies() const { return TotalEnemies; }
	bool IsPortalOpen() const;

	float GetArenaTime() const { return ArenaTime; }
	bool IsTimerRunning() const { return bTimerRunning; }
	void SetTimerFrozen(bool bFrozen) { bTimerFrozen = bFrozen; }
	float GetTimeSinceLoad() const { return TimeSinceLoad; }

	/** Point used by the menu camera orbit. */
	FVector GetArenaCenter() const { return ArenaCenter; }
	float GetArenaRadius() const { return ArenaRadius; }

	/** Event text for the HUD (e.g. "PORTAL OPEN"). */
	FString GetAnnouncement(float& OutAge) const;
	void Announce(const FString& Text);
	/** Spawns (and counts) one enemy; used by layouts and by the boss reinforcements. */
	class ABaseEnemy* SpawnEnemy(const FArenaEnemySpawn& Spawn);

	/** Ghost recording of the current attempt (sampled while the timer runs). */
	const FKineticGhostTrack& GetRecording() const { return Recording; }
	/** Forces a ghost track for this arena (automation / testing). Cleared on LoadArena. */
	void SetGhostOverride(const FKineticGhostTrack& Track) { GhostOverride = Track; bHasGhostOverride = true; RefreshGhost(); }
	void RefreshGhost();
	/** Debug: starts the arena clock as if the player had moved. */
	void DebugStartTimer() { bTimerRunning = true; }

protected:
	void SetupEnvironment();
	void ApplyAtmosphere(const FArenaAtmosphere& Atmo);
	void ApplySkybox(const FArenaLayout& Layout);
	void BuildGeometry(const FArenaLayout& Layout);
	void ClearGeometry();
	void SpawnDynamic();
	void SpawnEnvironment(const FArenaLayout& Layout);
	void OnEnemyDied(ABaseEnemy* Enemy, EKillSource Source);
	void CheckHazards(AKineticCharacter* Player);
	void AddBlockInstances(const FArenaBlock& Block);
	UDecalComponent* AddArenaDecal(const FVector& Location, const FRotator& Rotation, const FVector& Size,
		const TCHAR* ColorTexPath, float EmissiveBoost = 0.35f, float Opacity = 0.92f);
	UInstancedStaticMeshComponent* MakeISM(const TCHAR* Name, UMaterialInterface* Mat, bool bCollision, bool bShadow);
	UInstancedStaticMeshComponent* MakeAssetISM(const TCHAR* Name, const TCHAR* MeshAssetName, bool bCollision, bool bShadow);

	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMConcrete;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMWall;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMWallrun;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMPillar;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMHazard;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMTrim;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMRunStripe;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMHazardStripe;

	// Modular Brutalist-Cyber architectural kit ISMs (purely visual detail / skyline; graceful fallback when absent).
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMModFloorTile;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMModBridge;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMModWallrun;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMModCover;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMModPillar;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMModHazard;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMModArchway;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMModRamp;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> ISMModSkyscraper;

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> TrimMID;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> SkyDome;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SkyDomeMID;
	UPROPERTY(Transient) TArray<TObjectPtr<UDecalComponent>> ArenaDecals;

	UPROPERTY(Transient) TObjectPtr<ADirectionalLight> Sun;
	UPROPERTY(Transient) TObjectPtr<ASkyLight> Sky;
	UPROPERTY(Transient) TObjectPtr<AExponentialHeightFog> Fog;
	UPROPERTY(Transient) TObjectPtr<APostProcessVolume> PostProcess;
	UPROPERTY(Transient) TObjectPtr<ASkyAtmosphere> Atmosphere;
	UPROPERTY(Transient) TObjectPtr<AExitPortalActor> Portal;

	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> StaticActors;

	TArray<FArenaLayout> Layouts;
	int32 NumRunLayouts = 0;
	int32 LayoutIndex = 0;
	int32 Loop = 0;
	int32 AliveEnemies = 0;
	int32 TotalEnemies = 0;
	float ArenaTime = 0.f;
	bool bTimerRunning = false;
	bool bTimerFrozen = false;
	float TimeSinceLoad = 0.f;
	FVector ArenaCenter = FVector::ZeroVector;
	float ArenaRadius = 3000.f;
	TArray<FBox> HazardBoxes;

	FKineticGhostTrack Recording;
	float NextGhostSample = 0.f;
	FKineticGhostTrack GhostOverride;
	bool bHasGhostOverride = false;
	TWeakObjectPtr<class AGhostRunnerActor> Ghost;

	FString AnnouncementText;
	float AnnouncementTime = -100.f;
};
