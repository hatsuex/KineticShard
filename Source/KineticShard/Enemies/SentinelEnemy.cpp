#include "Enemies/SentinelEnemy.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Core/KineticTuning.h"
#include "Player/KineticCharacter.h"
#include "Cards/ProjectileActor.h"
#include "Core/KineticTrace.h"
#include "FX/KineticFX.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"

ASentinelEnemy::ASentinelEnemy()
{
	EnemyType = EEnemyType::Sentinel;
	GetCapsuleComponent()->InitCapsuleSize(40.f, 95.f);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = 0.f;
	}
}

void ASentinelEnemy::BuildVisual()
{
	Head = NewObject<USceneComponent>(this, TEXT("Head"));
	Head->SetupAttachment(VisualRoot);
	Head->SetRelativeLocation(FVector(0.f, 0.f, 62.f));
	Head->RegisterComponent();

	if (UStaticMesh* EnemyAsset = KineticVisuals::GetAssetMesh(TEXT("SM_Enemy_Sentinel")))
	{
		if (UStaticMeshComponent* Comp = KineticVisuals::AddStaticMesh(this, VisualRoot, EnemyAsset,
			FVector(0.f, 0.f, -95.f), FVector::OneVector, FRotator(0.f, -90.f, 0.f), false, true))
		{
			FCyberMaterialOverrides Ov;
			Ov.ArmorPlate = BodyMID;
			Ov.EmissiveDefault = AccentMID;
			KineticVisuals::ApplyCyberMaterials(Comp, this, Ov);
		}
		// Align aim pivot near the railgun muzzle / optic visor height.
		Head->SetRelativeLocation(FVector(24.f, 0.f, 64.f));
	}
	else
	{
		// Monolithic pillar turret fallback: dark plinth, light diamond column, rotating head with a red eye.
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cylinder, FVector(0, 0, -88.f), FVector(0.9f, 0.9f, 0.12f), FRotator::ZeroRotator, DarkMID, false, true);
		AddBodyPart(EKineticShape::Cube, FVector(0, 0, -20.f), FVector(0.42f, 0.42f, 1.2f), FRotator(0.f, 45.f, 0.f), false);
		AddBodyPart(EKineticShape::Cube, FVector(0, 0, -64.f), FVector(0.5f, 0.5f, 0.04f), FRotator(0.f, 45.f, 0.f), true);

		KineticVisuals::AddPart(this, Head, EKineticShape::Cube, FVector(0, 0, 0), FVector(0.62f, 0.5f, 0.34f), FRotator::ZeroRotator, BodyMID, false, true);
		KineticVisuals::AddPart(this, Head, EKineticShape::Cube, FVector(31.f, 0, 2.f), FVector(0.04f, 0.36f, 0.08f), FRotator::ZeroRotator, AccentMID, false, false);
		KineticVisuals::AddPart(this, Head, EKineticShape::Sphere, FVector(30.f, 0, 2.f), FVector(0.14f), FRotator::ZeroRotator, AccentMID, false, false);
		KineticVisuals::AddPart(this, Head, EKineticShape::Cube, FVector(-10.f, 0, 22.f), FVector(0.06f, 0.06f, 0.3f), FRotator::ZeroRotator, DarkMID, false, true);
	}

	LaserMID = KineticVisuals::MakeAdditive(this, KineticPalette::Sentinel, 6.f, 0.f);
	Laser = KineticVisuals::AddPart(this, GetRootComponent(), EKineticShape::Cylinder, FVector::ZeroVector, FVector(0.01f), FRotator::ZeroRotator, LaserMID, false, false);
	if (Laser)
	{
		Laser->SetUsingAbsoluteLocation(true);
		Laser->SetUsingAbsoluteRotation(true);
		Laser->SetUsingAbsoluteScale(true);
		Laser->SetVisibility(false);
	}
}

FVector ASentinelEnemy::GetAimPoint() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 40.f);
}

FVector ASentinelEnemy::GetEyeLocation() const
{
	if (IsValid(Head))
	{
		return Head->GetComponentLocation() + Head->GetForwardVector() * 34.f;
	}
	return GetActorLocation() + FVector(0.f, 0.f, 64.f);
}

void ASentinelEnemy::UpdateLaser(const FVector& From, const FVector& To, float Intensity)
{
	if (!IsValid(Laser))
	{
		return;
	}
	FVector End;
	KineticTrace::ClearDistance(GetWorld(), From, To + (To - From).GetSafeNormal() * 4000.f, &End);
	const FVector D = End - From;
	const float Len = D.Size();
	if (Len < 1.f)
	{
		return;
	}
	const float W = FMath::Lerp(KineticTuning::SentinelAimLaserMinWidth, KineticTuning::SentinelAimLaserMaxWidth, Intensity);
	Laser->SetWorldLocation(From + D * 0.5f);
	Laser->SetWorldRotation(FRotationMatrix::MakeFromZ(D / Len).Rotator());
	Laser->SetWorldScale3D(FVector(W, W, Len / 100.f));
	Laser->SetVisibility(true);
	KineticVisuals::SetOpacity(LaserMID, FMath::Lerp(0.35f, 1.f, Intensity));
}

void ASentinelEnemy::HideLaser()
{
	if (IsValid(Laser))
	{
		Laser->SetVisibility(false);
	}
}

void ASentinelEnemy::OnStunned()
{
	State = EState::Cooldown;
	StateTime = 0.f;
	HideLaser();
}

void ASentinelEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDead || IsStunned())
	{
		HideLaser();
	}
	// Idle head bob.
	if (IsValid(Head))
	{
		FVector L = Head->GetRelativeLocation();
		L.Z = 62.f + FMath::Sin(HoverPhase * 2.f) * 3.f;
		Head->SetRelativeLocation(L);
	}
}

void ASentinelEnemy::TickAI(float DeltaSeconds, AKineticCharacter* Player)
{
	StateTime += DeltaSeconds;
	const FVector Target = Player->GetViewLocation() - FVector(0.f, 0.f, 25.f);
	const FVector Eye = GetEyeLocation();
	const float Dist = FVector::Dist(Eye, Target);
	const bool bSees = Dist < Range && HasLineOfSight(Player, Eye);
	const bool bReady = UpdateReaction(bSees, DeltaSeconds, Player);

	// Body and head track the player so the railgun silhouette aims cleanly.
	if (bSees || State == EState::Aiming)
	{
		TurnToward(Target, DeltaSeconds, KineticTuning::EnemyAimTurnRate * SpeedScale);
	}
	if (IsValid(Head))
	{
		const FRotator Want = (Target - Head->GetComponentLocation()).Rotation();
		const FRotator Cur = Head->GetComponentRotation();
		Head->SetWorldRotation(FMath::RInterpTo(Cur, FRotator(FMath::Clamp(Want.Pitch, -50.f, 50.f), Want.Yaw, 0.f), DeltaSeconds, 8.f * SpeedScale));
	}

	switch (State)
	{
	case EState::Idle:
		HideLaser();
		bTelegraphing = false;
		SetAccentStrength(BaseAccentStrength);
		if (bReady) // only after a clear look at the player (reaction delay, no shots through walls)
		{
			State = EState::Aiming;
			StateTime = 0.f;
			UKineticAudioSubsystem::Play(this, EKineticSFX::EnemySentinelCharge, Eye);
		}
		break;

	case EState::Aiming:
	{
		bTelegraphing = true;
		const float Aim = AimTime / SpeedScale;
		const float A = FMath::Clamp(StateTime / Aim, 0.f, 1.f);
		// Track until the last 0.12s, then lock (gives a readable dodge / deflect timing).
		if (StateTime < Aim - 0.12f)
		{
			LockedTarget = Target;
		}
		if ((!bSees && StateTime < Aim - 0.12f) || bBlinkNoticed) // lost sight or the player blinked: start over
		{
			State = EState::Idle;
			StateTime = 0.f;
			HideLaser();
			break;
		}
		UpdateLaser(Eye, LockedTarget, A > 0.8f ? 1.f : A * 0.6f);
		SetAccentStrength(BaseAccentStrength + A * 20.f);
		if (StateTime >= Aim)
		{
			const FVector Dir = (LockedTarget - Eye).GetSafeNormal();
			AKineticProjectile::Fire(GetWorld(), Eye + Dir * 30.f, Dir * ShotSpeed * FMath::Sqrt(SpeedScale),
				EProjectileTeam::Hostile, KineticPalette::Sentinel, EKillSource::DeflectedShot, this);
			AKineticFX::SpawnSpark(GetWorld(), Eye, KineticPalette::Sentinel, 1.f);
			UKineticAudioSubsystem::Play(this, EKineticSFX::EnemyShoot, Eye);
			HideLaser();
			bTelegraphing = false;
			State = EState::Cooldown;
			StateTime = 0.f;
		}
		break;
	}

	case EState::Cooldown:
		SetAccentStrength(BaseAccentStrength * 0.5f);
		if (StateTime >= CooldownTime / SpeedScale)
		{
			State = EState::Idle;
			StateTime = 0.f;
		}
		break;
	}
}
