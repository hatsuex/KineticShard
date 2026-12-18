// Kinetic Shard - katana throw / recall / blink-strike, sensory boost, ledge mantle, perfect deflect reward.
#include "Player/KineticCharacter.h"
#include "Core/KineticGameMode.h"
#include "Arena/BlinkAnchorActor.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Player/KineticMovementComponent.h"
#include "Player/FirstPersonKatanaComponent.h"
#include "Player/ThrownKatanaActor.h"
#include "Cards/CardInventoryComponent.h"
#include "Cards/ShardCardData.h"
#include "Core/KineticTuning.h"
#include "Core/KineticGameInstance.h"
#include "Core/KineticSaveGame.h"
#include "Core/KineticTimeSubsystem.h"
#include "Core/KineticCombat.h"
#include "Core/KineticVisuals.h"
#include "Enemies/BaseEnemy.h"
#include "FX/KineticFX.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"

namespace
{
	const FName SensoryKey(TEXT("SensoryBoost"));
}

AThrownKatanaActor* AKineticCharacter::GetThrownKatana() const
{
	return ThrownKatana.Get();
}

// ---------------------------------------------------------------------------------------------------------
// Throw / recall / catch
// ---------------------------------------------------------------------------------------------------------
void AKineticCharacter::InputThrowKatana()
{
	if (bDead || !IsValid(Katana))
	{
		return;
	}
	bHasMovedThisAttempt = true;
	if (!bKatanaInHand)
	{
		if (AThrownKatanaActor* K = ThrownKatana.Get())
		{
			K->Recall();
		}
		else
		{
			CatchKatana(true); // lost reference: never leave the player unarmed
		}
		return;
	}
	if (ThrowCooldown > 0.f)
	{
		if (IsValid(Cards))
		{
			Cards->SetFeedback(FString::Printf(TEXT("THROW READY IN  %.1fs"), ThrowCooldown));
		}
		return;
	}
	const FVector Dir = GetViewDirection();
	const FVector Start = GetViewLocation() + Dir * 50.f - FVector(0.f, 0.f, 8.f);
	AThrownKatanaActor* K = AThrownKatanaActor::Throw(this, Start, Dir, Katana->bShieldBreaker);
	if (!K)
	{
		return;
	}
	ThrownKatana = K;
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::Throw);
	bKatanaInHand = false;
	Katana->SetArmed(false);
	if (IsValid(KineticMovement))
	{
		KineticMovement->UnarmedMultiplier = KineticTuning::UnarmedSpeedMultiplier;
	}
	AddFOVKick(3.f);
	AddTrauma(0.08f);
}

void AKineticCharacter::CatchKatana(bool bApplyThrowCooldown)
{
	if (AThrownKatanaActor* K = ThrownKatana.Get())
	{
		K->Destroy();
	}
	ThrownKatana.Reset();
	if (bKatanaInHand)
	{
		return;
	}
	bKatanaInHand = true;
	if (bApplyThrowCooldown)
	{
		ThrowCooldown = KineticTuning::ThrowCooldownTime;
	}
	if (IsValid(Katana))
	{
		Katana->SetArmed(true);
	}
	if (IsValid(KineticMovement))
	{
		KineticMovement->UnarmedMultiplier = 1.f;
	}
	AddTrauma(0.06f);
}

void AKineticCharacter::DropThrownKatana()
{
	if (AThrownKatanaActor* K = ThrownKatana.Get())
	{
		K->Destroy();
	}
	ThrownKatana.Reset();
	if (!bKatanaInHand)
	{
		CatchKatana();
	}
}

// ---------------------------------------------------------------------------------------------------------
// Blink-Strike
// ---------------------------------------------------------------------------------------------------------
void AKineticCharacter::InputBlink()
{
	AThrownKatanaActor* K = ThrownKatana.Get();
	UWorld* World = GetWorld();
	if (bDead || !World || !K || !K->IsStuck() || !IsValid(KineticMovement))
	{
		return;
	}
	ABlinkAnchorActor* Anchor = K->GetStuckAnchor();
	const bool bFreeBlink = Anchor && KineticTuning::AnchorBlinkIsFree;
	if (BlinkCharges <= 0 && !bFreeBlink)
	{
		if (IsValid(Cards))
		{
			Cards->SetFeedback(FString::Printf(TEXT("BLINK RECHARGING  %.1fs"), BlinkRechargeTimer));
		}
		return;
	}
	const FVector Start = GetActorLocation();
	const FVector N = K->GetStuckNormal();
	const UCapsuleComponent* Cap = GetCapsuleComponent();
	const float Radius = Cap ? Cap->GetScaledCapsuleRadius() : 34.f;
	const float Half = Cap ? Cap->GetScaledCapsuleHalfHeight() : 88.f;
	FVector Dest = K->GetStuckPoint() + N * (KineticTuning::BlinkSurfaceOffset + Radius);
	if (N.Z > 0.6f)
	{
		Dest.Z = K->GetStuckPoint().Z + Half + 4.f; // floor: stand on it
	}
	else if (N.Z < -0.6f)
	{
		Dest.Z = K->GetStuckPoint().Z - Half - 10.f; // ceiling: hang below it
	}
	if (FVector::Dist(Start, Dest) > KineticTuning::BlinkMaxDistance)
	{
		if (IsValid(Cards))
		{
			Cards->SetFeedback(TEXT("BLINK OUT OF RANGE"));
		}
		return;
	}
	// TeleportTo nudges the capsule out of geometry; try a second spot further out before giving up.
	const FRotator Rot = GetActorRotation();
	if (!TeleportTo(Dest, Rot, false, false) && !TeleportTo(Dest + N * 60.f + FVector(0.f, 0.f, 40.f), Rot, false, false))
	{
		if (IsValid(Cards))
		{
			Cards->SetFeedback(TEXT("NO ROOM TO BLINK"));
		}
		return;
	}
	const FVector End = GetActorLocation();
	// Spend the charge before the strike so a blink kill refunds it instantly.
	if (!bFreeBlink)
	{
		--BlinkCharges;
		BlinkRechargeTimer = KineticTuning::BlinkCooldown;
	}
	const FVector BlinkDir = (End - Start).GetSafeNormal();

	// Strike: everything on the blink line dies.
	FKineticHit Hit;
	Hit.Source = EKillSource::Katana;
	Hit.From = Start;
	Hit.bBreaksShields = IsValid(Katana) && Katana->bShieldBreaker;
	Hit.Impulse = BlinkDir * 1200.f;
	SetKillContext(EKineticKillContext::Blink);
	KineticCombat::HitSegment(World, Start, End, 150.f, Hit, 0);
	SetKillContext(EKineticKillContext::None);

	KineticMovement->StopSlide();
	KineticMovement->EndWallRun(0.2f);
	KineticMovement->SetMovementMode(MOVE_Falling);
	KineticMovement->Velocity = FVector(BlinkDir.X, BlinkDir.Y, FMath::Max(BlinkDir.Z, 0.f)) * KineticTuning::BlinkExitSpeed * BlinkExitMultiplier;
	if (Anchor)
	{
		// Anchor blink: vertical pop so the crystal works as a mid-air stepping stone.
		KineticMovement->Velocity.Z = FMath::Max(KineticMovement->Velocity.Z, KineticTuning::AnchorBlinkUpSpeed);
		Anchor->NotifyBlinked();
	}
	RestoreAirJumps();
	bJumpedSinceGrounded = true;
	GrantInvulnerability(KineticTuning::BlinkInvulnerability);
	AddFOVKick(14.f);
	AddTrauma(0.3f);
	LastBlinkTime = World->GetTimeSeconds();
	LastBlinkRealTime = World->GetRealTimeSeconds();
	AKineticFX::SpawnBeam(World, Start, End, KineticPalette::BladeEdge, 14.f, 0.22f);
	AKineticFX::SpawnBeam(World, Start + FVector(0.f, 0.f, 40.f), End + FVector(0.f, 0.f, 40.f), KineticPalette::Wallrun, 5.f, 0.3f);
	AKineticFX::SpawnRing(World, End, KineticPalette::BladeEdge, 260.f, 0.25f);
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::Blink);
	CatchKatana();
}

// ---------------------------------------------------------------------------------------------------------
// Sensory boost: hold in the air -> 25% time, strong air strafe, energy bar
// ---------------------------------------------------------------------------------------------------------
void AKineticCharacter::InputSensoryPressed()
{
	bSensoryHeld = true;
}

void AKineticCharacter::InputSensoryReleased()
{
	bSensoryHeld = false;
}

float AKineticCharacter::GetSensoryEnergy01() const
{
	return FMath::Clamp(SensoryEnergy / GetSensoryMax(), 0.f, 1.f);
}

void AKineticCharacter::UpdateSensory(float RealDelta)
{
	if (!IsValid(KineticMovement))
	{
		return;
	}
	const bool bAir = KineticMovement->IsFalling() && !bDead && !bZipping && !bSlamming && !bMantling;
	const bool bCanRun = bSensoryActive ? SensoryEnergy > 0.f : SensoryEnergy >= KineticTuning::SensoryMinEnergyToStart;
	UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this);

	if (bSensoryHeld && bAir && bCanRun)
	{
		if (!bSensoryActive)
		{
			bSensoryActive = true;
			if (Time)
			{
				Time->RequestSlowMo(SensoryKey, KineticTuning::SensoryTimeScale, -1.f);
				UKineticAudioSubsystem::Play2D(this, EKineticSFX::SensoryBoostIn);
			}
			AddFOVKick(4.f);
		}
		SensoryEnergy = FMath::Max(0.f, SensoryEnergy - RealDelta);

		// Air strafe in real time so the 25% clock doesn't dull the steering.
		const FRotator YawRot(0.f, GetControlRotation().Yaw, 0.f);
		const FVector Fwd = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
		const FVector Right = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
		const FVector Wish = (Fwd * LastMoveInput.Y + Right * LastMoveInput.X).GetClampedToMaxSize(1.f);
		if (!Wish.IsNearlyZero())
		{
			FVector V = KineticMovement->Velocity;
			const FVector H(V.X, V.Y, 0.f);
			const float Cap = FMath::Max(H.Size(), KineticTuning::SensoryMaxStrafeSpeed);
			const FVector NewH = (H + Wish * KineticTuning::SensoryAirStrafeAccel * RealDelta).GetClampedToMaxSize(Cap);
			V.X = NewH.X;
			V.Y = NewH.Y;
			KineticMovement->Velocity = V;
		}
	}
	else if (bSensoryActive)
	{
		bSensoryActive = false;
		if (Time)
		{
			Time->ClearSlowMo(SensoryKey);
			UKineticAudioSubsystem::Play2D(this, EKineticSFX::SensoryBoostOut);
		}
	}

	if (!bSensoryActive && KineticMovement->IsMovingOnGround())
	{
		SensoryEnergy = FMath::Min(GetSensoryMax(), SensoryEnergy + KineticTuning::SensoryGroundRefillPerSec * SensoryCapacityMultiplier * RealDelta);
	}
}

// ---------------------------------------------------------------------------------------------------------
// Ledge mantle
// ---------------------------------------------------------------------------------------------------------
void AKineticCharacter::TryMantle()
{
	UWorld* World = GetWorld();
	const UCapsuleComponent* Cap = GetCapsuleComponent();
	if (!World || !Cap || !IsValid(KineticMovement) || bDead || bMantling || bZipping || bSlamming || bDashing
		|| KineticMovement->IsWallRunning() || LastMoveInput.Y < 0.3f)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	if (Now - LastMantleTime < KineticTuning::MantleCooldown)
	{
		return;
	}
	const bool bFalling = KineticMovement->IsFalling();
	if (!bFalling && !KineticMovement->IsMovingOnGround())
	{
		return;
	}
	const FRotator YawRot(0.f, GetControlRotation().Yaw, 0.f);
	const FVector Fwd = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector Vel = KineticMovement->Velocity;
	const float FwdSpeed = FVector::DotProduct(FVector(Vel.X, Vel.Y, 0.f), Fwd);
	if (bFalling && Vel.Z > 500.f)
	{
		return; // still rising fast: let the jump finish
	}

	const float R = Cap->GetScaledCapsuleRadius();
	const float HH = Cap->GetScaledCapsuleHalfHeight();
	const FVector Loc = GetActorLocation();
	const float Feet = Loc.Z - HH;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(KineticMantle), false, this);
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);

	// 1) A wall right in front at waist/chest height.
	FHitResult WallHit;
	const FVector Chest(Loc.X, Loc.Y, Feet + KineticTuning::MantleMinHeight + 10.f);
	if (!World->LineTraceSingleByObjectType(WallHit, Chest, Chest + Fwd * (R + KineticTuning::MantleReach), Obj, Params)
		|| FMath::Abs(WallHit.ImpactNormal.Z) > 0.3f)
	{
		return;
	}
	// Grounded walking into a step the movement component handles itself: only mantle real ledges.
	if (!bFalling && FwdSpeed < KineticTuning::MantleMinForwardSpeed)
	{
		return;
	}
	// 2) Find the top surface just beyond the wall face.
	const FVector Probe = WallHit.ImpactPoint + Fwd * (R * 0.8f);
	FHitResult TopHit;
	const FVector TopStart(Probe.X, Probe.Y, Feet + KineticTuning::MantleMaxHeight + 20.f);
	const FVector TopEnd(Probe.X, Probe.Y, Feet + KineticTuning::MantleMinHeight - 5.f);
	if (!World->LineTraceSingleByObjectType(TopHit, TopStart, TopEnd, Obj, Params) || TopHit.bStartPenetrating
		|| TopHit.ImpactNormal.Z < 0.7f)
	{
		return;
	}
	const float LedgeHeight = TopHit.ImpactPoint.Z - Feet;
	if (LedgeHeight < KineticTuning::MantleMinHeight || LedgeHeight > KineticTuning::MantleMaxHeight)
	{
		return;
	}
	if (!bFalling && LedgeHeight < 55.f)
	{
		return;
	}
	// 3) Room for the capsule on top.
	const FVector Target = FVector(Probe.X, Probe.Y, TopHit.ImpactPoint.Z + HH + 3.f);
	FCollisionQueryParams OverlapParams(SCENE_QUERY_STAT(KineticMantleRoom), false, this);
	if (World->OverlapBlockingTestByChannel(Target, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(R, HH - 2.f), OverlapParams))
	{
		return;
	}

	bMantling = true;
	MantleAlpha = 0.f;
	MantleFrom = Loc;
	MantleTo = Target;
	MantleExitVelocity = Fwd * FMath::Max(FMath::Max(FwdSpeed, FVector(Vel.X, Vel.Y, 0.f).Size()), 700.f);
	LastMantleTime = Now;
	KineticMovement->StopSlide();
	KineticMovement->SetMovementMode(MOVE_Flying);
	KineticMovement->Velocity = FVector::ZeroVector;
	LandDip = 7.f;
	AddFOVKick(3.f);
	AddTrauma(0.05f);
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::MantleVault);
}

void AKineticCharacter::UpdateMantle(float DeltaSeconds)
{
	if (!bMantling || !IsValid(KineticMovement))
	{
		return;
	}
	MantleAlpha = FMath::Min(1.f, MantleAlpha + DeltaSeconds / 0.16f);
	// Up first, then over: reads as a quick vault.
	const float Up = FMath::Clamp(MantleAlpha / 0.6f, 0.f, 1.f);
	const float Over = FMath::Clamp((MantleAlpha - 0.35f) / 0.65f, 0.f, 1.f);
	const FVector P(FMath::Lerp(MantleFrom.X, MantleTo.X, Over), FMath::Lerp(MantleFrom.Y, MantleTo.Y, Over),
		FMath::Lerp(MantleFrom.Z, MantleTo.Z, FMath::InterpEaseOut(0.f, 1.f, Up, 2.f)));
	SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
	KineticMovement->Velocity = FVector::ZeroVector;
	if (MantleAlpha >= 1.f)
	{
		bMantling = false;
		KineticMovement->SetMovementMode(MOVE_Walking);
		KineticMovement->Velocity = MantleExitVelocity;
		KineticMovement->PreserveMomentum(MantleExitVelocity.Size2D());
		RestoreAirJumps();
	}
}

// ---------------------------------------------------------------------------------------------------------
// Perfect deflect reward
// ---------------------------------------------------------------------------------------------------------
void AKineticCharacter::NotifyPerfectDeflect(const FVector& Location)
{
	++AttemptPerfectDeflects;
	if (AKineticGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKineticGameMode>() : nullptr)
	{
		GM->NotifyPerfectDeflect();
	}
	PushStyleTag(TEXT("PERFECT DEFLECT"), FLinearColor(1.f, 0.9f, 0.55f, 1.f), KineticTuning::StylePoints * 2);
	if (UWorld* World = GetWorld())
	{
		LastPerfectDeflectTime = World->GetRealTimeSeconds();
	}
	SensoryEnergy = GetSensoryMax();
	if (IsValid(Cards))
	{
		const ECardType Refunded = Cards->RefundLastUsed();
		Cards->SetFeedback(Refunded != ECardType::None
			? FString::Printf(TEXT("PERFECT DEFLECT  +%s"), ShardCards::Get(Refunded).Name)
			: FString(TEXT("PERFECT DEFLECT")));
	}
}

// ---------------------------------------------------------------------------------------------------------
// Blink charges + user view settings
// ---------------------------------------------------------------------------------------------------------
float AKineticCharacter::GetBlinkRecharge01() const
{
	if (BlinkCharges >= MaxBlinkCharges)
	{
		return 1.f;
	}
	return FMath::Clamp(1.f - BlinkRechargeTimer / KineticTuning::BlinkCooldown, 0.f, 1.f);
}

void AKineticCharacter::RefillBlink()
{
	const bool bWasEmpty = BlinkCharges < MaxBlinkCharges;
	BlinkCharges = MaxBlinkCharges;
	BlinkRechargeTimer = 0.f;
	if (bWasEmpty && !bDead)
	{
		AddFOVKick(1.f);
	}
}

void AKineticCharacter::RefreshUserSettings()
{
	float FOV = KineticTuning::FOVDefault;
	float Shake = 1.f;
	if (UKineticGameInstance* GI = GetGameInstance<UKineticGameInstance>())
	{
		if (const UKineticSaveGame* Save = GI->GetSave())
		{
			FOV = Save->BaseFOV;
			Shake = Save->ShakeIntensity;
		}
	}
	BaseFOV = FMath::Clamp(FOV, KineticTuning::FOVMin, KineticTuning::FOVMax);
	MaxFOV = BaseFOV + KineticTuning::FOVSpeedBonus;
	ShakeScale = FMath::Clamp(Shake, 0.f, 1.f);
}

float AKineticCharacter::GetSensoryMax() const
{
	return KineticTuning::SensoryMaxEnergy * SensoryCapacityMultiplier;
}
