#include "Core/KineticCombat.h"
#include "Core/KineticTrace.h"
#include "Arena/KineticTargetActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	void Gather(UWorld* World, TArray<ABaseEnemy*>& Out)
	{
		Out.Reset();
		if (!World)
		{
			return;
		}
		for (TActorIterator<ABaseEnemy> It(World); It; ++It)
		{
			ABaseEnemy* E = *It;
			if (IsValid(E) && !E->IsDead())
			{
				Out.Add(E);
			}
		}
	}
}

int32 KineticCombat::HitCone(UWorld* World, const FVector& Origin, const FVector& Dir, float Range, float HalfAngleDeg,
	const FKineticHit& Hit, bool bRequireLOS, int32* OutBlocked)
{
	TArray<ABaseEnemy*> Enemies;
	Gather(World, Enemies);
	const float CosA = FMath::Cos(FMath::DegreesToRadians(HalfAngleDeg));
	int32 Kills = 0;
	int32 Blocked = 0;
	for (ABaseEnemy* E : Enemies)
	{
		const FVector P = E->GetAimPoint();
		const FVector To = P - Origin;
		const float Dist = To.Size();
		if (Dist > Range + E->GetHitRadiusBonus())
		{
			continue;
		}
		if (Dist > 90.f + E->GetHitRadiusBonus() && FVector::DotProduct(To / Dist, Dir) < CosA)
		{
			continue;
		}
		if (bRequireLOS && KineticTrace::IsBlocked(World, Origin, P, E))
		{
			continue;
		}
		FKineticHit H = Hit;
		if (H.Impulse.IsNearlyZero())
		{
			H.Impulse = Dir * 900.f;
		}
		const EEnemyHitResult R = E->ReceiveHit(H);
		Kills += (R == EEnemyHitResult::Killed) ? 1 : 0;
		Blocked += (R == EEnemyHitResult::Blocked) ? 1 : 0;
	}
	StrikeTargetsCone(World, Origin, Dir, Range, HalfAngleDeg, Hit, bRequireLOS);
	if (OutBlocked)
	{
		*OutBlocked = Blocked;
	}
	return Kills;
}

int32 KineticCombat::HitRadius(UWorld* World, const FVector& Center, float Radius, const FKineticHit& Hit, bool bRequireLOS)
{
	TArray<ABaseEnemy*> Enemies;
	Gather(World, Enemies);
	int32 Kills = 0;
	for (ABaseEnemy* E : Enemies)
	{
		const FVector P = E->GetAimPoint();
		if (FVector::Dist(P, Center) > Radius + E->GetHitRadiusBonus())
		{
			continue;
		}
		if (bRequireLOS && KineticTrace::IsBlocked(World, Center + FVector(0.f, 0.f, 40.f), P, E))
		{
			continue;
		}
		FKineticHit H = Hit;
		H.From = Center;
		H.Impulse = (P - Center).GetSafeNormal() * 1100.f + FVector(0.f, 0.f, 500.f);
		if (E->ReceiveHit(H) == EEnemyHitResult::Killed)
		{
			++Kills;
		}
	}
	StrikeTargetsRadius(World, Center, Radius, Hit);
	return Kills;
}

int32 KineticCombat::HitSegment(UWorld* World, const FVector& A, const FVector& B, float Width, const FKineticHit& Hit,
	int32 MaxHits, TArray<ABaseEnemy*>* OutKilled, int32* OutBlocked, int32* OutTargets)
{
	TArray<ABaseEnemy*> Enemies;
	Gather(World, Enemies);
	// Sort by distance from A so "first enemy hit" is meaningful.
	Enemies.Sort([&A](const ABaseEnemy& L, const ABaseEnemy& R)
	{
		return FVector::DistSquared(L.GetAimPoint(), A) < FVector::DistSquared(R.GetAimPoint(), A);
	});
	const FVector Dir = (B - A).GetSafeNormal();
	int32 Kills = 0;
	int32 Blocked = 0;
	int32 Touched = 0;
	for (ABaseEnemy* E : Enemies)
	{
		if (MaxHits > 0 && Touched >= MaxHits)
		{
			break;
		}
		const FVector P = E->GetAimPoint();
		if (KineticTrace::PointSegmentDistance(P, A, B) > Width + 45.f + E->GetHitRadiusBonus())
		{
			continue;
		}
		++Touched;
		FKineticHit H = Hit;
		H.Impulse = Dir * 1200.f;
		const EEnemyHitResult R = E->ReceiveHit(H);
		if (R == EEnemyHitResult::Killed)
		{
			++Kills;
			if (OutKilled)
			{
				OutKilled->Add(E);
			}
		}
		else if (R == EEnemyHitResult::Blocked)
		{
			++Blocked;
		}
	}
	{
		const int32 Struck = StrikeTargetsSegment(World, A, B, Width, Hit, MaxHits);
		if (OutTargets)
		{
			*OutTargets = Struck;
		}
	}
	if (OutBlocked)
	{
		*OutBlocked = Blocked;
	}
	return Kills;
}

int32 KineticCombat::StunRadius(UWorld* World, const FVector& Center, float Radius, float Duration)
{
	TArray<ABaseEnemy*> Enemies;
	Gather(World, Enemies);
	int32 Count = 0;
	for (ABaseEnemy* E : Enemies)
	{
		if (FVector::DistSquared(E->GetAimPoint(), Center) <= Radius * Radius)
		{
			E->Stun(Duration);
			++Count;
		}
	}
	return Count;
}

ABaseEnemy* KineticCombat::FindNearest(UWorld* World, const FVector& Location, float MaxDist, const AActor* Exclude, bool bRequireLOS)
{
	TArray<ABaseEnemy*> Enemies;
	Gather(World, Enemies);
	ABaseEnemy* Best = nullptr;
	float BestD = MaxDist * MaxDist;
	for (ABaseEnemy* E : Enemies)
	{
		if (E == Exclude)
		{
			continue;
		}
		const float D = FVector::DistSquared(E->GetAimPoint(), Location);
		if (D < BestD && (!bRequireLOS || !KineticTrace::IsBlocked(World, Location, E->GetAimPoint(), E, Exclude)))
		{
			BestD = D;
			Best = E;
		}
	}
	return Best;
}

int32 KineticCombat::CountAlive(UWorld* World)
{
	TArray<ABaseEnemy*> Enemies;
	Gather(World, Enemies);
	return Enemies.Num();
}

// ---------------------------------------------------------------------------------------------------------
// Non-enemy targets (barrels, laser switches, boss parts)
// ---------------------------------------------------------------------------------------------------------
namespace
{
	void GatherTargets(UWorld* World, TArray<AKineticTargetActor*>& Out)
	{
		Out.Reset();
		if (!World)
		{
			return;
		}
		for (TActorIterator<AKineticTargetActor> It(World); It; ++It)
		{
			if (IsValid(*It) && It->CanBeStruck())
			{
				Out.Add(*It);
			}
		}
	}
}

int32 KineticCombat::StrikeTargetsCone(UWorld* World, const FVector& Origin, const FVector& Dir, float Range, float HalfAngleDeg, const FKineticHit& Hit, bool bRequireLOS)
{
	TArray<AKineticTargetActor*> Targets;
	GatherTargets(World, Targets);
	const float CosA = FMath::Cos(FMath::DegreesToRadians(HalfAngleDeg));
	int32 Count = 0;
	for (AKineticTargetActor* T : Targets)
	{
		const FVector P = T->GetStrikePoint();
		const FVector To = P - Origin;
		const float Dist = To.Size();
		if (Dist > Range + T->GetStrikeRadius())
		{
			continue;
		}
		if (Dist > 90.f + T->GetStrikeRadius() && FVector::DotProduct(To / Dist, Dir) < CosA)
		{
			continue;
		}
		if (bRequireLOS && KineticTrace::IsBlocked(World, Origin, P, T))
		{
			continue;
		}
		Count += T->OnStruck(Hit) ? 1 : 0;
	}
	return Count;
}

int32 KineticCombat::StrikeTargetsRadius(UWorld* World, const FVector& Center, float Radius, const FKineticHit& Hit)
{
	TArray<AKineticTargetActor*> Targets;
	GatherTargets(World, Targets);
	int32 Count = 0;
	for (AKineticTargetActor* T : Targets)
	{
		if (FVector::Dist(T->GetStrikePoint(), Center) > Radius + T->GetStrikeRadius())
		{
			continue;
		}
		FKineticHit H = Hit;
		H.From = Center;
		Count += T->OnStruck(H) ? 1 : 0;
	}
	return Count;
}

int32 KineticCombat::StrikeTargetsSegment(UWorld* World, const FVector& A, const FVector& B, float Width, const FKineticHit& Hit, int32 MaxHits)
{
	TArray<AKineticTargetActor*> Targets;
	GatherTargets(World, Targets);
	Targets.Sort([&A](const AKineticTargetActor& L, const AKineticTargetActor& R)
	{
		return FVector::DistSquared(L.GetStrikePoint(), A) < FVector::DistSquared(R.GetStrikePoint(), A);
	});
	int32 Count = 0;
	for (AKineticTargetActor* T : Targets)
	{
		if (MaxHits > 0 && Count >= MaxHits)
		{
			break;
		}
		if (KineticTrace::PointSegmentDistance(T->GetStrikePoint(), A, B) > Width + T->GetStrikeRadius())
		{
			continue;
		}
		Count += T->OnStruck(Hit) ? 1 : 0;
	}
	return Count;
}
