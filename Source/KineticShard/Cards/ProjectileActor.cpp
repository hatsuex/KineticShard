#include "Cards/ProjectileActor.h"
#include "Enemies/ArchitectBossEnemy.h"
#include "Enemies/SentinelEnemy.h"
#include "Enemies/ValkyrieEnemy.h"
#include "Enemies/PhantasmEnemy.h"
#include "Core/KineticVisuals.h"
#include "Core/KineticTrace.h"
#include "FX/KineticFX.h"
#include "Player/KineticCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Core/KineticCombat.h"

AKineticProjectile::AKineticProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
	SetCanBeDamaged(false);
	Tags.Add(TEXT("KineticProjectile"));
}

AKineticProjectile* AKineticProjectile::Fire(UWorld* World, const FVector& Location, const FVector& Velocity, EProjectileTeam Team,
	const FLinearColor& Color, EKillSource Source, AActor* InstigatorActor)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AKineticProjectile* P = World->SpawnActor<AKineticProjectile>(AKineticProjectile::StaticClass(), Location, Velocity.Rotation(), Params);
	if (P)
	{
		P->InstigatorRef = InstigatorActor;
		P->Setup(Velocity, Team, Color, Source);
	}
	return P;
}

void AKineticProjectile::Setup(const FVector& Velocity, EProjectileTeam InTeam, const FLinearColor& Color, EKillSource InSource)
{
	ShotVelocity = Velocity;
	Team = InTeam;
	ShotColor = Color;
	Source = InSource;
	Radius = (InTeam == EProjectileTeam::Hostile) ? 16.f : 12.f;

	CoreMID = KineticVisuals::MakeGlow(this, Color, 14.f);
	StreakMID = KineticVisuals::MakeAdditive(this, Color, 6.f, 0.9f);
	const bool bKunai = (InTeam == EProjectileTeam::Friendly) && (InSource == EKillSource::Kunai || InSource == EKillSource::Tether);
	UStaticMesh* MeshAsset = KineticVisuals::GetAssetMesh(bKunai ? TEXT("SM_Projectile_Kunai") : TEXT("SM_Projectile_EnemyBolt"));
	if (MeshAsset)
	{
		Core = KineticVisuals::AddStaticMesh(this, Root, MeshAsset, FVector::ZeroVector,
			FVector(bKunai ? 1.6f : 1.25f), FRotator::ZeroRotator, false, false);
		if (Core)
		{
			FCyberMaterialOverrides Ov;
			Ov.EmissiveDefault = CoreMID;
			KineticVisuals::ApplyCyberMaterials(Core, this, Ov);
		}
	}
	else
	{
		Core = KineticVisuals::AddPart(this, Root, EKineticShape::Sphere, FVector::ZeroVector, FVector(Radius / 50.f), FRotator::ZeroRotator, CoreMID, false, false);
	}
	Streak = KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector::ZeroVector, FVector(0.16f, 0.16f, 1.2f), FRotator::ZeroRotator, StreakMID, false, false);
	UpdateVisual();
}

void AKineticProjectile::UpdateVisual()
{
	const float Speed = ShotVelocity.Size();
	if (Speed < 1.f)
	{
		return;
	}
	const FVector Dir = ShotVelocity / Speed;
	if (IsValid(Core))
	{
		// Both SM_Projectile_Kunai and SM_Projectile_EnemyBolt point along local +Y -> map +Y onto Dir.
		const FQuat Rot = Dir.Rotation().Quaternion() * FRotator(0.f, -90.f, 0.f).Quaternion();
		Core->SetWorldRotation(Rot.Rotator());
	}
	if (!IsValid(Streak))
	{
		return;
	}
	// Streak trails behind the core, length scales with speed.
	const float Len = FMath::Clamp(Speed * 0.05f, 40.f, 220.f);
	Streak->SetWorldRotation(FRotationMatrix::MakeFromZ(Dir).Rotator());
	Streak->SetWorldLocation(GetActorLocation() - Dir * Len * 0.5f);
	Streak->SetWorldScale3D(FVector(Radius / 60.f, Radius / 60.f, Len / 100.f));
}

void AKineticProjectile::Deflect(const FVector& NewDirection, float SpeedMultiplier, AActor* HomingTarget)
{
	const float Speed = FMath::Max(ShotVelocity.Size(), 2200.f) * SpeedMultiplier;
	ShotVelocity = NewDirection.GetSafeNormal() * Speed;
	Team = EProjectileTeam::Friendly;
	Source = EKillSource::DeflectedShot;
	bDeflected = true;
	Life = 0.f;
	Homing = HomingTarget;
	ShotColor = KineticPalette::BladeEdge;
	KineticVisuals::SetColor(CoreMID, FLinearColor(0.85f, 1.f, 1.f));
	KineticVisuals::SetColor(StreakMID, KineticPalette::BladeEdge);
	UpdateVisual();
}

void AKineticProjectile::Expire(bool bSpark)
{
	if (bSpark)
	{
		AKineticFX::SpawnSpark(GetWorld(), GetActorLocation(), ShotColor, 0.8f);
	}
	Destroy();
}

void AKineticProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Life += DeltaSeconds;
	if (Life > MaxLife)
	{
		Expire(false);
		return;
	}

	// Homing (deflected shots with Homing Deflect, tether bolts).
	if (Homing.IsValid())
	{
		const FVector To = Homing->GetActorLocation() - GetActorLocation();
		const float Speed = ShotVelocity.Size();
		const FVector NewDir = FMath::VInterpNormalRotationTo(ShotVelocity.GetSafeNormal(), To.GetSafeNormal(), DeltaSeconds, 720.f);
		ShotVelocity = NewDir * Speed;
	}

	const FVector From = GetActorLocation();
	FVector To = From + ShotVelocity * DeltaSeconds;

	// Walls stop everything.
	FVector WallHit;
	const float Full = FVector::Dist(From, To);
	const float Clear = KineticTrace::ClearDistance(GetWorld(), From, To, &WallHit);
	const bool bHitWall = Clear < Full - 0.5f;
	if (bHitWall)
	{
		To = WallHit;
	}

	const bool bConsumed = (Team == EProjectileTeam::Hostile) ? StepHostile(From, To) : StepFriendly(From, To);
	if (bConsumed || !IsValid(this))
	{
		return;
	}
	if (bHitWall)
	{
		SetActorLocation(To);
		Expire(true);
		return;
	}
	SetActorLocation(To);
	UpdateVisual();
}

bool AKineticProjectile::StepHostile(const FVector& From, const FVector& To)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	AKineticCharacter* Player = Cast<AKineticCharacter>(Pawn);
	if (!IsValid(Player) || !Player->IsAlive())
	{
		return false;
	}
	const UCapsuleComponent* Capsule = Player->GetCapsuleComponent();
	const float CapR = Capsule ? Capsule->GetScaledCapsuleRadius() : 34.f;
	const float CapH = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 88.f;
	const FVector C = Player->GetActorLocation();
	const FVector A = C + FVector(0.f, 0.f, CapH - CapR);
	const FVector B = C - FVector(0.f, 0.f, CapH - CapR);
	// Closest points between projectile path and capsule axis.
	FVector P1, P2;
	FMath::SegmentDistToSegmentSafe(From, To, A, B, P1, P2);
	if (FVector::Dist(P1, P2) <= CapR + Radius)
	{
		const AActor* Shooter = GetShooter();
		const TCHAR* Cause = TEXT("ENEMY SHOT  (DEFLECT WITH LMB)");
		if (Cast<AArchitectBossEnemy>(Shooter)) { Cause = TEXT("BOSS SHOT  (DEFLECT WITH LMB)"); }
		else if (Cast<ASentinelEnemy>(Shooter)) { Cause = TEXT("SENTINEL SHOT  (DEFLECT WITH LMB)"); }
		else if (Cast<AValkyrieEnemy>(Shooter)) { Cause = TEXT("VALKYRIE SHOT  (DEFLECT WITH LMB)"); }
		else if (Cast<APhantasmEnemy>(Shooter)) { Cause = TEXT("PHANTASM SHOT  (DEFLECT WITH LMB)"); }
		if (Player->Kill(From, EKillSource::DeflectedShot, Cause))
		{
			Expire(true);
			return true;
		}
		// Invulnerable: shot passes through harmlessly.
	}
	return false;
}

bool AKineticProjectile::StepFriendly(const FVector& From, const FVector& To)
{
	FKineticHit Hit;
	Hit.Source = Source;
	Hit.From = From;
	// Deflected enemy shots ignore shields (spec: Aegis must be hit from behind, by Scatter/Slam or by a deflected shot).
	Hit.bBreaksShields = bDeflected && Source == EKillSource::DeflectedShot;
	Hit.Impulse = ShotVelocity.GetSafeNormal() * 900.f;
	int32 Blocked = 0;
	int32 Targets = 0;
	const int32 Kills = KineticCombat::HitSegment(GetWorld(), From, To, Radius, Hit, 1, nullptr, &Blocked, &Targets);
	if (Kills > 0 || Blocked > 0 || Targets > 0)
	{
		SetActorLocation(To);
		Expire(true);
		return true;
	}
	return false;
}
