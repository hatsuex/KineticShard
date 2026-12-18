// Kinetic Shard - small geometry / line-of-sight helpers shared by combat code.
#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Engine/HitResult.h"
#include "CollisionQueryParams.h"

namespace KineticTrace
{
	/** True when static architecture blocks the segment A->B. Pawns / projectiles never block. */
	inline bool IsBlocked(const UWorld* World, const FVector& A, const FVector& B, const AActor* IgnoreA = nullptr, const AActor* IgnoreB = nullptr)
	{
		if (!World)
		{
			return false;
		}
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(KineticLOS), false);
		if (IgnoreA) Params.AddIgnoredActor(IgnoreA);
		if (IgnoreB) Params.AddIgnoredActor(IgnoreB);
		FCollisionObjectQueryParams Obj;
		Obj.AddObjectTypesToQuery(ECC_WorldStatic);
		return World->LineTraceSingleByObjectType(Hit, A, B, Obj, Params);
	}

	/** Distance along A->B to the first static blocker, or the full length. */
	inline float ClearDistance(const UWorld* World, const FVector& A, const FVector& B, FVector* OutHitPoint = nullptr)
	{
		if (!World)
		{
			return FVector::Dist(A, B);
		}
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(KineticClear), false);
		FCollisionObjectQueryParams Obj;
		Obj.AddObjectTypesToQuery(ECC_WorldStatic);
		if (World->LineTraceSingleByObjectType(Hit, A, B, Obj, Params))
		{
			if (OutHitPoint) *OutHitPoint = Hit.ImpactPoint;
			return Hit.Distance;
		}
		if (OutHitPoint) *OutHitPoint = B;
		return FVector::Dist(A, B);
	}

	/** Shortest distance between point P and segment A-B. */
	inline float PointSegmentDistance(const FVector& P, const FVector& A, const FVector& B)
	{
		return FMath::Sqrt(FMath::PointDistToSegmentSquared(P, A, B));
	}
}
