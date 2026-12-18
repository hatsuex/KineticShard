// Kinetic Shard - persistent save data.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Core/ArenaTypes.h"
#include "KineticSaveGame.generated.h"

/** Recorded best run of one arena: player position + view yaw/pitch sampled every KineticTuning::GhostSampleInterval. */
USTRUCT()
struct FKineticGhostTrack
{
	GENERATED_BODY()

	UPROPERTY() float Interval = 0.05f;
	UPROPERTY() TArray<FVector> Positions;
	UPROPERTY() TArray<FVector2D> YawPitch;
	UPROPERTY() float Time = 0.f;
};

UCLASS()
class KINETICSHARD_API UKineticSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** Best clear time per base arena index (0..7). */
	UPROPERTY() TMap<int32, float> BestTimes;
	/** Best medal per base arena index, stored as uint8 of EMedal. */
	UPROPERTY() TMap<int32, uint8> BestMedals;
	/** Speedrun ghost of the best time per base arena index. */
	UPROPERTY() TMap<int32, FKineticGhostTrack> Ghosts;

	UPROPERTY() int32 BestRunScore = 0;
	UPROPERTY() int32 BestRunArenas = 0;
	UPROPERTY() float BestRunTime = 0.f;
	UPROPERTY() int32 TotalRuns = 0;

	// --- Settings ---
	/** Mouse sensitivity multiplier (KineticTuning::SensitivityMin..Max). */
	UPROPERTY() float SensitivityMultiplier = 2.f;
	/** 0 = LOW (default, laptops), 1 = MEDIUM, 2 = HIGH (Lumen + virtual shadows). */
	UPROPERTY() int32 GraphicsQuality = 0;
	UPROPERTY() float BaseFOV = 90.f;
	/** 0..1 camera shake scale. */
	UPROPERTY() float ShakeIntensity = 1.f;
	UPROPERTY() float MasterVolume = 0.75f;
	UPROPERTY() float SfxVolume = 0.80f;
	UPROPERTY() float MusicVolume = 0.55f;
	UPROPERTY() bool bGhostEnabled = true;
	/** Small FPS counter in the HUD corner (settings toggle). */
	UPROPERTY() bool bShowFPS = false;

	// --- Stats / achievements ---
	UPROPERTY() int32 TotalKills = 0;
	UPROPERTY() int32 TotalDeaths = 0;
	UPROPERTY() int32 TotalPerfectDeflects = 0;
	UPROPERTY() int32 TotalArenasCleared = 0;
	UPROPERTY() float BossBestTime = 0.f;
	UPROPERTY() float TotalPlayTime = 0.f;
	/** Bit i = achievement i unlocked (see KineticAchievements). */
	UPROPERTY() int32 AchievementBits = 0;
	/** Save layout version (1 = sensitivity multiplier rescale applied). */
	UPROPERTY() int32 SaveVersion = 0;
};
