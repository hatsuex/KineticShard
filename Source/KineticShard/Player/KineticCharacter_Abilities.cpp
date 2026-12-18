// Kinetic Shard - movement abilities granted by sacrificing Soul Cards.
#include "Player/KineticCharacter.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Player/KineticMovementComponent.h"
#include "KineticShard.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Player/FirstPersonKatanaComponent.h"
#include "Enemies/BaseEnemy.h"
#include "Core/KineticCombat.h"
#include "Core/KineticTuning.h"
#include "Core/KineticVisuals.h"
#include "FX/KineticFX.h"
#include "Core/KineticVisuals.h"
#include "FX/KineticFX.h"
#include "Roguelike/PhantomTrailActor.h"

namespace
{
	constexpr float DashSpeed = 2850.f;
	constexpr float DashDuration = 0.16f;
	constexpr float DashExitSpeed = 1450.f;
	constexpr float BlastJumpZ = 2050.f;
	constexpr float SlamSpeed = 4400.f;
	constexpr float ZipSpeed = 4300.f;
	constexpr float ZipMaxTime = 1.25f;
	constexpr float ZipRange = 3800.f;
	constexpr float ZipConeDegrees = 14.f;
}

void AKineticCharacter::PerformAirDash()
{
	if (!IsValid(KineticMovement) || bDead)
	{
		return;
	}
	FVector Dir = GetViewDirection();
	if (KineticMovement->IsMovingOnGround() && Dir.Z < 0.05f)
	{
		Dir.Z = 0.05f;
	}
	Dir.Normalize();

	KineticMovement->StopSlide();
	KineticMovement->EndWallRun(0.3f);
	KineticMovement->SetMovementMode(MOVE_Falling);
	KineticMovement->Velocity = Dir * DashSpeed;
	KineticMovement->SetGravityOverride(0.f, DashDuration);
	KineticMovement->PreserveMomentum(DashSpeed);

	bDashing = true;
	DashDirection = Dir;
	DashStart = GetActorLocation();
	DashEndTime = GetWorld()->GetTimeSeconds() + DashDuration;
	GrantInvulnerability(0.4f);
	AddFOVKick(12.f);
	AddTrauma(0.22f);
}

void AKineticCharacter::PerformBlastJump()
{
	if (!IsValid(KineticMovement) || bDead)
	{
		return;
	}
	KineticMovement->StopSlide();
	KineticMovement->EndWallRun(0.4f);
	FVector V = KineticMovement->Velocity;
	V.Z = BlastJumpZ;
	KineticMovement->Velocity = V;
	KineticMovement->SetMovementMode(MOVE_Falling);
	bJumpedSinceGrounded = true;
	RestoreAirJumps();
	AddFOVKick(8.f);
	AddTrauma(0.35f);
}

void AKineticCharacter::PerformMeteorSlam()
{
	if (!IsValid(KineticMovement) || bDead)
	{
		return;
	}
	KineticMovement->StopSlide();
	KineticMovement->EndWallRun(0.4f);
	bDashing = false;
	bSlamming = true;
	SlamStartZ = GetActorLocation().Z;
	if (KineticMovement->IsMovingOnGround())
	{
		ExecuteSlamImpact();
		return;
	}
	KineticMovement->Velocity = FVector(0.f, 0.f, -SlamSpeed);
	KineticMovement->SetGravityOverride(3.f, 3.f);
	AddFOVKick(6.f);
	AddTrauma(0.15f);
}

void AKineticCharacter::ExecuteSlamImpact()
{
	if (!bSlamming)
	{
		return;
	}
	bSlamming = false;
	if (IsValid(KineticMovement))
	{
		KineticMovement->ClearGravityOverride();
	}
	GrantInvulnerability(0.25f);
	AddTrauma(0.75f);
	AddFOVKick(4.f);
	LandDip = 22.f;
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::LandHard, 1.15f);

	const float Radius = bMeteorRadius ? SlamRadius * 1.6f : SlamRadius;
	const FVector Center = GetActorLocation() - FVector(0.f, 0.f, 60.f);
	FKineticHit Hit;
	Hit.Source = EKillSource::Slam;
	Hit.From = Center;
	Hit.bBreaksShields = true;
	KineticCombat::HitRadius(GetWorld(), Center, Radius, Hit, true);
	AKineticFX::SpawnRing(GetWorld(), Center - FVector(0.f, 0.f, 20.f), KineticPalette::Surge, Radius, 0.4f);
	AKineticFX::SpawnRing(GetWorld(), Center, FLinearColor(0.95f, 0.9f, 1.f), Radius * 0.55f, 0.25f);
	AKineticFX::SpawnSpark(GetWorld(), Center, KineticPalette::Surge, 3.f);

	if (bMeteorRadius && IsValid(KineticMovement))
	{
		// Meteor Radius: rebound off the ground.
		KineticMovement->Velocity.Z = 1350.f;
		KineticMovement->SetMovementMode(MOVE_Falling);
		bJumpedSinceGrounded = true;
	}
}

bool AKineticCharacter::PerformGrappleZip()
{
	if (!IsValid(KineticMovement) || bDead)
	{
		return false;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const FVector ViewLoc = GetViewLocation();
	const FVector ViewDir = GetViewDirection();
	const float CosCone = FMath::Cos(FMath::DegreesToRadians(ZipConeDegrees));

	AActor* Best = nullptr;
	float BestScore = -1.f;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Candidate = *It;
		if (!IsValid(Candidate) || Candidate == this || !Candidate->ActorHasTag(TEXT("GrappleTarget")))
		{
			continue;
		}
		const FVector To = Candidate->GetActorLocation() - ViewLoc;
		const float Dist = To.Size();
		if (Dist > ZipRange || Dist < 150.f)
		{
			continue;
		}
		const float Dot = FVector::DotProduct(To / Dist, ViewDir);
		if (Dot < CosCone)
		{
			continue;
		}
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(KineticZipLOS), false, this);
		Params.AddIgnoredActor(Candidate);
		if (World->LineTraceSingleByChannel(Hit, ViewLoc, Candidate->GetActorLocation(), ECC_Visibility, Params))
		{
			continue;
		}
		// Prefer targets closest to the crosshair, then distance.
		const float Score = Dot * 4.f - Dist / ZipRange;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Candidate;
		}
	}
	if (!Best)
	{
		return false;
	}

	KineticMovement->StopSlide();
	KineticMovement->EndWallRun(0.4f);
	KineticMovement->SetMovementMode(MOVE_Falling);
	KineticMovement->SetGravityOverride(0.f, ZipMaxTime);
	bZipping = true;
	bDashing = false;
	ZipTarget = Best;
	ZipPoint = Best->GetActorLocation();
	ZipEndTime = World->GetTimeSeconds() + ZipMaxTime;
	AddFOVKick(14.f);
	AddTrauma(0.18f);
	return true;
}

void AKineticCharacter::EndZip(bool bArrived)
{
	if (!bZipping)
	{
		return;
	}
	bZipping = false;
	if (IsValid(KineticMovement))
	{
		KineticMovement->ClearGravityOverride();
		FVector Dir = (ZipPoint - GetActorLocation()).GetSafeNormal2D();
		if (Dir.IsNearlyZero())
		{
			Dir = GetActorForwardVector().GetSafeNormal2D();
		}
		if (bArrived)
		{
			// Arrival bonus: extra jump impulse + forward carry.
			KineticMovement->Velocity = Dir * 1000.f + FVector(0.f, 0.f, 1050.f);
			KineticMovement->PreserveMomentum(1000.f);
			RestoreAirJumps();
			GrantInvulnerability(0.3f);
		}
	}
	// Arriving on an enemy: automatic katana strike.
	if (bArrived && Cast<ABaseEnemy>(ZipTarget.Get()) && IsValid(Katana))
	{
		Katana->ForceSlash();
	}
	else if (bArrived)
	{
		AKineticFX::SpawnSpark(GetWorld(), GetActorLocation(), KineticPalette::Grapple, 1.5f);
	}
	ZipTarget.Reset();
}

void AKineticCharacter::UpdateAbilities(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World || !IsValid(KineticMovement))
	{
		return;
	}
	const float Now = World->GetTimeSeconds();

	if (bDashing)
	{
		KineticMovement->Velocity = DashDirection * DashSpeed;
		if (Now >= DashEndTime || (KineticMovement->IsMovingOnGround() && DashDirection.Z < -0.2f))
		{
			bDashing = false;
			KineticMovement->Velocity = DashDirection * DashExitSpeed;
			KineticMovement->PreserveMomentum(DashExitSpeed);
			if (bPhantomDash)
			{
				APhantomTrailActor::SpawnTrail(World, DashStart, GetActorLocation(), this);
			}
		}
	}

	if (bZipping)
	{
		if (ZipTarget.IsValid())
		{
			ZipPoint = ZipTarget->GetActorLocation();
		}
		const FVector To = ZipPoint - GetActorLocation();
		const float Dist = To.Size();
		if (Dist < 160.f)
		{
			EndZip(true);
		}
		else if (Now >= ZipEndTime)
		{
			EndZip(false);
		}
		else
		{
			KineticMovement->Velocity = To / Dist * ZipSpeed;
			KineticMovement->PreserveMomentum(ZipSpeed);
		}
	}

	if (bSlamming)
	{
		if (KineticMovement->IsMovingOnGround())
		{
			ExecuteSlamImpact();
		}
		else
		{
			KineticMovement->Velocity = FVector(0.f, 0.f, FMath::Min(KineticMovement->Velocity.Z, -SlamSpeed));
		}
	}

	if (bSacrificeHeld)
	{
		SacrificeHeldTime += DeltaSeconds;
	}
}

void AKineticCharacter::ApplyLaunch(const FVector& Launch)
{
	if (!IsValid(KineticMovement) || bDead)
	{
		return;
	}
	bSlamming = false;
	bDashing = false;
	KineticMovement->StopSlide();
	KineticMovement->EndWallRun(0.3f);
	KineticMovement->ClearGravityOverride();
	FVector V = KineticMovement->Velocity;
	V.X = V.X * 0.5f + Launch.X;
	V.Y = V.Y * 0.5f + Launch.Y;
	V.Z = Launch.Z;
	KineticMovement->Velocity = V;
	KineticMovement->SetMovementMode(MOVE_Falling);
	KineticMovement->PreserveMomentum(FVector(V.X, V.Y, 0.f).Size());
	bJumpedSinceGrounded = true;
	RestoreAirJumps();
	AddFOVKick(8.f);
	AddTrauma(0.2f);
}

void AKineticCharacter::PerformPrismDash()
{
	if (!IsValid(KineticMovement) || bDead)
	{
		return;
	}
	FVector Dir = GetViewDirection();
	if (KineticMovement->IsMovingOnGround() && Dir.Z < 0.05f)
	{
		Dir.Z = 0.05f;
	}
	Dir.Normalize();
	KineticMovement->StopSlide();
	KineticMovement->EndWallRun(0.3f);
	KineticMovement->SetMovementMode(MOVE_Falling);
	KineticMovement->Velocity = Dir * KineticTuning::PrismDashSpeed;
	KineticMovement->SetGravityOverride(0.f, KineticTuning::PrismDashDuration);
	KineticMovement->PreserveMomentum(KineticTuning::PrismDashSpeed * 0.6f);
	bDashing = true;
	DashDirection = Dir;
	DashStart = GetActorLocation();
	DashEndTime = GetWorld()->GetTimeSeconds() + KineticTuning::PrismDashDuration;
	GrantInvulnerability(KineticTuning::PrismDashInvulnerability);
	RestoreAirJumps();
	AddFOVKick(18.f);
	AddTrauma(0.3f);
	AKineticFX::SpawnBeam(GetWorld(), GetActorLocation(), GetActorLocation() + Dir * KineticTuning::PrismDashSpeed * KineticTuning::PrismDashDuration, KineticPalette::Prism, 12.f, 0.35f);
}
