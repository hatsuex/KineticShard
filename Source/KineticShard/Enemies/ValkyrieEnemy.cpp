#include "Enemies/ValkyrieEnemy.h"
#include "Core/KineticTuning.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Player/KineticCharacter.h"
#include "Cards/ProjectileActor.h"
#include "FX/KineticFX.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

AValkyrieEnemy::AValkyrieEnemy()
{
	EnemyType = EEnemyType::Valkyrie;
	GetCapsuleComponent()->InitCapsuleSize(55.f, 55.f);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->DefaultLandMovementMode = MOVE_Flying;
		Move->GravityScale = 0.f;
		Move->MaxFlySpeed = 300.f;
	}
}

void AValkyrieEnemy::BeginPlay()
{
	Super::BeginPlay();
	Anchor = GetActorLocation();
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Flying);
	}
	NextAttack = FMath::FRandRange(0.8f, 1.8f);
}

void AValkyrieEnemy::BuildVisual()
{
	if (UStaticMesh* EnemyAsset = KineticVisuals::GetAssetMesh(TEXT("SM_Enemy_Valkyrie")))
	{
		if (UStaticMeshComponent* Comp = KineticVisuals::AddStaticMesh(this, VisualRoot, EnemyAsset,
			FVector::ZeroVector, FVector(0.95f), FRotator(0.f, -90.f, 0.f), false, true))
		{
			FCyberMaterialOverrides Ov;
			Ov.ArmorPlate = BodyMID;
			Ov.EmissiveRed = AccentMID;
			Ov.EmissivePurple = AccentMID;
			KineticVisuals::ApplyCyberMaterials(Comp, this, Ov);
		}
		// Subtle spinning thruster halo beneath the hover drone.
		Rotors = NewObject<USceneComponent>(this, TEXT("Rotors"));
		Rotors->SetupAttachment(VisualRoot);
		Rotors->SetRelativeLocation(FVector(0.f, 0.f, -44.f));
		Rotors->RegisterComponent();
		UMaterialInstanceDynamic* RotorMat = KineticVisuals::MakeAdditive(this, KineticPalette::Wallrun, 2.5f, 0.55f);
		KineticVisuals::AddPart(this, Rotors, EKineticShape::Cylinder, FVector::ZeroVector, FVector(0.62f, 0.62f, 0.01f), FRotator::ZeroRotator, RotorMat, false, false);
		return;
	}

	// Compact sphere core fallback, four arms with additive rotor discs, magenta eye ring.
	AddBodyPart(EKineticShape::Sphere, FVector::ZeroVector, FVector(0.62f), FRotator::ZeroRotator, false);
	AddBodyPart(EKineticShape::Cylinder, FVector(0, 0, 0), FVector(0.7f, 0.7f, 0.05f), FRotator::ZeroRotator, true);
	AddBodyPart(EKineticShape::Sphere, FVector(27.f, 0, 2.f), FVector(0.16f), FRotator::ZeroRotator, true);
	AddBodyPart(EKineticShape::Cone, FVector(0, 0, -38.f), FVector(0.3f, 0.3f, 0.25f), FRotator(180.f, 0.f, 0.f), false);

	Rotors = NewObject<USceneComponent>(this, TEXT("Rotors"));
	Rotors->SetupAttachment(VisualRoot);
	Rotors->RegisterComponent();
	UMaterialInstanceDynamic* RotorMat = KineticVisuals::MakeAdditive(this, KineticPalette::Valkyrie, 3.f, 0.7f);
	for (int32 i = 0; i < 4; ++i)
	{
		const float Yaw = 45.f + i * 90.f;
		const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
		KineticVisuals::AddPart(this, Rotors, EKineticShape::Cube, Dir * 42.f + FVector(0, 0, 8.f), FVector(0.5f, 0.08f, 0.06f), FRotator(0.f, Yaw, 0.f), DarkMID, false, true);
		KineticVisuals::AddPart(this, Rotors, EKineticShape::Cylinder, Dir * 72.f + FVector(0, 0, 14.f), FVector(0.42f, 0.42f, 0.01f), FRotator::ZeroRotator, RotorMat, false, false);
	}
}

void AValkyrieEnemy::OnStunned()
{
	State = EState::Hover;
	StateTime = 0.f;
	NextAttack = 1.5f;
	ShotsLeft = 0;
}

void AValkyrieEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDead)
	{
		return;
	}
	// Hover pattern: lazy figure-eight around the anchor.
	const float T = HoverPhase;
	const FVector Offset(FMath::Sin(T * 0.7f) * 120.f, FMath::Sin(T * 1.4f) * 70.f, FMath::Sin(T * 2.1f) * 30.f);
	const FVector Target = Anchor + (IsStunned() ? FVector(0.f, 0.f, -60.f) : Offset);
	SetActorLocation(FMath::VInterpTo(GetActorLocation(), Target, DeltaSeconds, 2.5f));
	RotorSpin += DeltaSeconds * (State == EState::Telegraph ? 1500.f : 500.f);
	if (IsValid(Rotors))
	{
		Rotors->SetRelativeRotation(FRotator(0.f, RotorSpin, 0.f));
	}
}

void AValkyrieEnemy::TickAI(float DeltaSeconds, AKineticCharacter* Player)
{
	StateTime += DeltaSeconds;
	const FVector Me = GetActorLocation();
	const FVector Target = Player->GetViewLocation() - FVector(0.f, 0.f, 30.f);
	TurnToward(Target, DeltaSeconds, KineticTuning::EnemyAimTurnRate * SpeedScale);
	const bool bSees = FVector::Dist(Me, Target) < Range && HasLineOfSight(Player, Me);
	const bool bReady = UpdateReaction(bSees, DeltaSeconds, Player);

	switch (State)
	{
	case EState::Hover:
		bTelegraphing = false;
		SetAccentStrength(BaseAccentStrength);
		if (bSees) // the attack timer only runs while the player is in sight (no pre-charged burst)
		{
			NextAttack -= DeltaSeconds;
		}
		if (NextAttack <= 0.f && bReady)
		{
			State = EState::Telegraph;
			StateTime = 0.f;
		}
		break;

	case EState::Telegraph:
	{
		bTelegraphing = true;
		if (bBlinkNoticed || !bSees)
		{
			// The player blinked in or broke line of sight: cancel the wind-up and react again.
			VisualRoot->SetRelativeScale3D(FVector::OneVector);
			State = EState::Hover;
			StateTime = 0.f;
			break;
		}
		const float A = StateTime / (TelegraphTime / SpeedScale);
		SetAccentStrength(BaseAccentStrength + 28.f * A);
		VisualRoot->SetRelativeScale3D(FVector(1.f + 0.1f * A));
		if (A >= 1.f)
		{
			VisualRoot->SetRelativeScale3D(FVector::OneVector);
			State = EState::Burst;
			StateTime = 0.f;
			ShotsLeft = 3;
			ShotTimer = 0.f;
		}
		break;
	}

	case EState::Burst:
		ShotTimer -= DeltaSeconds;
		if (ShotTimer <= 0.f && ShotsLeft > 0)
		{
			--ShotsLeft;
			ShotTimer = 0.13f / SpeedScale;
			const FVector Muzzle = Me + GetActorForwardVector() * 40.f;
			const FVector Dir = (Target - Muzzle).GetSafeNormal();
			AKineticProjectile::Fire(GetWorld(), Muzzle, Dir * ShotSpeed * FMath::Sqrt(SpeedScale), EProjectileTeam::Hostile,
				KineticPalette::Valkyrie, EKillSource::DeflectedShot, this);
			AKineticFX::SpawnSpark(GetWorld(), Muzzle, KineticPalette::Valkyrie, 0.7f);
			UKineticAudioSubsystem::Play(this, EKineticSFX::EnemyShoot, Muzzle, 0.85f);
		}
		if (ShotsLeft <= 0)
		{
			bTelegraphing = false;
			State = EState::Hover;
			StateTime = 0.f;
			NextAttack = AttackInterval / SpeedScale;
		}
		break;
	}
}
