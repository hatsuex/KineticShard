#include "Enemies/PhantasmEnemy.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Cards/ProjectileActor.h"
#include "Core/KineticTrace.h"
#include "Core/KineticTuning.h"
#include "FX/KineticFX.h"
#include "Player/KineticCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

APhantasmEnemy::APhantasmEnemy()
{
	EnemyType = EEnemyType::Phantasm;
	GetCapsuleComponent()->InitCapsuleSize(36.f, 85.f);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = 260.f;
		Move->bCanWalkOffLedges = false;
	}
	BlinksLeft = KineticTuning::PhantasmMaxBlinks;
	BaseAccentStrength = 10.f;
}

void APhantasmEnemy::BuildVisual()
{
	if (UStaticMesh* EnemyAsset = KineticVisuals::GetAssetMesh(TEXT("SM_Enemy_Phantasm")))
	{
		if (UStaticMeshComponent* Comp = KineticVisuals::AddStaticMesh(this, VisualRoot, EnemyAsset,
			FVector(0.f, 0.f, -85.f), FVector(0.95f), FRotator(0.f, -90.f, 0.f), false, true))
		{
			FCyberMaterialOverrides Ov;
			Ov.ArmorPlate = BodyMID;
			Ov.EmissivePurple = AccentMID;
			KineticVisuals::ApplyCyberMaterials(Comp, this, Ov);
		}
		Halo = NewObject<USceneComponent>(this);
		Halo->SetupAttachment(VisualRoot);
		Halo->SetRelativeLocation(FVector(0.f, 0.f, 114.f));
		Halo->RegisterComponent();
		AddBodyPart(EKineticShape::Cylinder, FVector::ZeroVector, FVector(0.52f, 0.52f, 0.012f), FRotator::ZeroRotator, true, Halo);
		return;
	}

	// Tall slender diamond body fallback, small head, two swept blade wings, floating halo ring.
	AddBodyPart(EKineticShape::Cube, FVector(0.f, 0.f, -5.f), FVector(0.32f, 0.32f, 0.9f), FRotator(0.f, 45.f, 0.f), false);
	AddBodyPart(EKineticShape::Cone, FVector(0.f, 0.f, -70.f), FVector(0.36f, 0.36f, 0.45f), FRotator(180.f, 0.f, 0.f), false);
	AddBodyPart(EKineticShape::Sphere, FVector(0.f, 0.f, 62.f), FVector(0.26f), FRotator::ZeroRotator, false);
	AddBodyPart(EKineticShape::Cube, FVector(12.f, 0.f, 64.f), FVector(0.06f, 0.22f, 0.04f), FRotator::ZeroRotator, true);
	AddBodyPart(EKineticShape::Cube, FVector(-6.f, 34.f, 18.f), FVector(0.08f, 0.7f, 0.03f), FRotator(0.f, -20.f, 28.f), true);
	AddBodyPart(EKineticShape::Cube, FVector(-6.f, -34.f, 18.f), FVector(0.08f, 0.7f, 0.03f), FRotator(0.f, 20.f, -28.f), true);
	AddBodyPart(EKineticShape::Cube, FVector(0.f, 0.f, 10.f), FVector(0.34f, 0.04f, 0.5f), FRotator(0.f, 45.f, 0.f), true);
	Halo = NewObject<USceneComponent>(this);
	Halo->SetupAttachment(VisualRoot);
	Halo->SetRelativeLocation(FVector(0.f, 0.f, 95.f));
	Halo->RegisterComponent();
	AddBodyPart(EKineticShape::Cylinder, FVector::ZeroVector, FVector(0.55f, 0.55f, 0.01f), FRotator::ZeroRotator, true, Halo);
}

void APhantasmEnemy::OnStunned()
{
	PendingShot = -1.f;
}

bool APhantasmEnemy::IsValidBlinkSpot(const FVector& From, const FVector& Dest) const
{
	const UWorld* World = GetWorld();
	if (!World || KineticTrace::IsBlocked(World, From, Dest, this))
	{
		return false;
	}
	// Needs floor under the destination, roughly at the current height.
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PhantasmFloor), false, this);
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);
	if (!World->LineTraceSingleByObjectType(Hit, Dest + FVector(0.f, 0.f, 60.f), Dest - FVector(0.f, 0.f, Half + 160.f), Obj, Params))
	{
		return false;
	}
	return Hit.ImpactNormal.Z > 0.7f;
}

bool APhantasmEnemy::TryBlink(const FVector& PlayerLoc)
{
	const FVector Me = GetActorLocation();
	const FVector Away = (Me - PlayerLoc).GetSafeNormal2D();
	const FVector Perp(-Away.Y, Away.X, 0.f);
	for (int32 Attempt = 0; Attempt < 2; ++Attempt)
	{
		const float S = (Attempt == 0) ? Side : -Side;
		const FVector Dest = Me + (Perp * S * 0.85f + Away * 0.35f).GetSafeNormal() * KineticTuning::PhantasmBlinkDistance;
		if (IsValidBlinkSpot(Me, Dest) && TeleportTo(Dest, GetActorRotation(), false, true))
		{
			Side = -S; // alternate sides so it zig-zags
			AKineticFX::SpawnBeam(GetWorld(), Me, GetActorLocation(), KineticPalette::Phantasm, 10.f, 0.25f);
			AKineticFX::SpawnRing(GetWorld(), Me, KineticPalette::Phantasm, 160.f, 0.25f);
			AKineticFX::SpawnSpark(GetWorld(), GetActorLocation(), KineticPalette::Phantasm, 1.2f);
			UKineticAudioSubsystem::Play(this, EKineticSFX::EnemyPhantasmTeleport, GetActorLocation());
			return true;
		}
	}
	return false;
}

void APhantasmEnemy::TickAI(float DeltaSeconds, AKineticCharacter* Player)
{
	const FVector Me = GetActorLocation();
	const FVector PlayerLoc = Player->GetActorLocation();
	const float Dist = FVector::Dist(Me, PlayerLoc);
	BlinkCooldown -= DeltaSeconds;
	TurnToward(PlayerLoc, DeltaSeconds, 360.f * SpeedScale);
	if (IsValid(Halo))
	{
		Halo->SetRelativeRotation(FRotator(0.f, HoverPhase * 140.f, 0.f));
	}
	VisualRoot->SetRelativeLocation(FVector(0.f, 0.f, 6.f * FMath::Sin(HoverPhase * 3.f)));

	// Exposed: out of blinks -> dim glow, recharge.
	if (BlinksLeft <= 0)
	{
		bTelegraphing = false;
		SetAccentStrength(2.f);
		RechargeTimer -= DeltaSeconds;
		if (RechargeTimer <= 0.f)
		{
			BlinksLeft = KineticTuning::PhantasmMaxBlinks;
			SetAccentStrength(BaseAccentStrength);
		}
	}
	else
	{
		SetAccentStrength(BaseAccentStrength + 4.f * FMath::Sin(HoverPhase * 6.f));
	}

	// Counter-shot after a blink (telegraphed by a bright flash).
	if (PendingShot >= 0.f)
	{
		PendingShot -= DeltaSeconds;
		bTelegraphing = true;
		SetAccentStrength(30.f);
		if (PendingShot < 0.f)
		{
			const FVector Eye = Me + FVector(0.f, 0.f, 60.f);
			const FVector Target = Player->GetViewLocation() - FVector(0.f, 0.f, 25.f);
			if (HasLineOfSight(Player, Eye))
			{
				const FVector Dir = (Target - Eye).GetSafeNormal();
				AKineticProjectile::Fire(GetWorld(), Eye + Dir * 30.f, Dir * KineticTuning::PhantasmShotSpeed * FMath::Sqrt(SpeedScale),
					EProjectileTeam::Hostile, KineticPalette::Phantasm, EKillSource::DeflectedShot, this);
				UKineticAudioSubsystem::Play(this, EKineticSFX::EnemyShoot, Eye);
			}
			bTelegraphing = false;
		}
	}

	const bool bClose = Dist < KineticTuning::PhantasmTriggerRange && FMath::Abs(PlayerLoc.Z - Me.Z) < 400.f;
	if (bClose && BlinksLeft > 0 && BlinkCooldown <= 0.f)
	{
		if (TryBlink(PlayerLoc))
		{
			--BlinksLeft;
			BlinkCooldown = KineticTuning::PhantasmBlinkCooldown / SpeedScale;
			PendingShot = KineticTuning::PhantasmShotDelay / SpeedScale;
			if (BlinksLeft <= 0)
			{
				RechargeTimer = KineticTuning::PhantasmRechargeTime;
			}
		}
		else
		{
			BlinkCooldown = 0.4f;
		}
	}

	// Keep a duelling distance: drift toward the player when far.
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		const bool bApproach = Dist > 1100.f && Dist < 3000.f && HasLineOfSight(Player, Me + FVector(0.f, 0.f, 40.f));
		Move->MaxWalkSpeed = bApproach ? 260.f * SpeedScale : 0.f;
		if (bApproach)
		{
			AddMovementInput((PlayerLoc - Me).GetSafeNormal2D(), 1.f);
		}
	}
}
