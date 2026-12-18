// Kinetic Shard - shared hit queries (cone, radius, segment) used by katana, cards, slam, upgrades.
#pragma once

#include "CoreMinimal.h"
#include "Enemies/BaseEnemy.h"

class UWorld;

namespace KineticCombat
{
	/** Kills every enemy inside a view cone. Returns number of kills; OutBlocked counts shield blocks. */
	int32 HitCone(UWorld* World, const FVector& Origin, const FVector& Dir, float Range, float HalfAngleDeg,
		const FKineticHit& Hit, bool bRequireLOS, int32* OutBlocked = nullptr);

	/** Kills every enemy within Radius of Center (shockwaves). */
	int32 HitRadius(UWorld* World, const FVector& Center, float Radius, const FKineticHit& Hit, bool bRequireLOS = true);

	/** Kills enemies whose aim point lies within Width of segment A-B, nearest first, up to MaxHits (<=0 = all). */
	int32 HitSegment(UWorld* World, const FVector& A, const FVector& B, float Width, const FKineticHit& Hit,
		int32 MaxHits, TArray<ABaseEnemy*>* OutKilled = nullptr, int32* OutBlocked = nullptr, int32* OutTargets = nullptr);

	/** Strikes non-enemy targets (barrels, switches, boss parts). Return how many were struck. */
	int32 StrikeTargetsCone(UWorld* World, const FVector& Origin, const FVector& Dir, float Range, float HalfAngleDeg, const FKineticHit& Hit, bool bRequireLOS);
	int32 StrikeTargetsRadius(UWorld* World, const FVector& Center, float Radius, const FKineticHit& Hit);
	int32 StrikeTargetsSegment(UWorld* World, const FVector& A, const FVector& B, float Width, const FKineticHit& Hit, int32 MaxHits = 0);

	/** Stuns enemies inside a radius. */
	int32 StunRadius(UWorld* World, const FVector& Center, float Radius, float Duration);

	/** Nearest living enemy to Location (optionally with LOS), excluding one. */
	ABaseEnemy* FindNearest(UWorld* World, const FVector& Location, float MaxDist, const AActor* Exclude, bool bRequireLOS);

	/** Number of living enemies in the world. */
	int32 CountAlive(UWorld* World);
}
