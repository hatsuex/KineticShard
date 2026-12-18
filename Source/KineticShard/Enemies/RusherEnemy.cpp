#include "Enemies/RusherEnemy.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Player/KineticCharacter.h"
#include "Player/FirstPersonKatanaComponent.h"
#include "Core/KineticCombat.h"
#include "FX/KineticFX.h"
#include "Core/KineticTuning.h"
#include "Core/KineticVisuals.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

ARusherEnemy::ARusherEnemy()
{
	EnemyType = EEnemyType::Rusher;
	GetCapsuleComponent()->InitCapsuleSize(46.f, 62.f);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = 380.f;
		Move->MaxAcceleration = 6000.f;
		Move->BrakingDecelerationWalking = 3000.f;
		Move->bCanWalkOffLedges = false;
	}
}

void ARusherEnemy::BuildVisual()
{
	if (UStaticMesh* EnemyAsset = KineticVisuals::GetAssetMesh(TEXT("SM_Enemy_Rusher")))
	{
		if (UStaticMeshComponent* Comp = KineticVisuals::AddStaticMesh(this, VisualRoot, EnemyAsset,
			FVector(0.f, 0.f, -62.f), FVector(0.95f), FRotator(0.f, -90.f, 0.f), false, true))
		{
			FCyberMaterialOverrides Ov;
			Ov.ArmorPlate = BodyMID;
			Ov.EmissiveDefault = AccentMID;
			KineticVisuals::ApplyCyberMaterials(Comp, this, Ov);
		}
		return;
	}
	// Low aggressive wedge fallback with a forward spike and glowing side blades.
	AddBodyPart(EKineticShape::Cube, FVector(0, 0, -10.f), FVector(0.95f, 0.72f, 0.55f), FRotator::ZeroRotator, false);
	AddBodyPart(EKineticShape::Cube, FVector(-10.f, 0, 26.f), FVector(0.6f, 0.5f, 0.22f), FRotator(-8.f, 0.f, 0.f), false);
	AddBodyPart(EKineticShape::Cone, FVector(62.f, 0, -6.f), FVector(0.34f, 0.34f, 0.5f), FRotator(-90.f, 0.f, 0.f), true);
	AddBodyPart(EKineticShape::Cube, FVector(30.f, 0, 22.f), FVector(0.05f, 0.46f, 0.06f), FRotator::ZeroRotator, true);
	AddBodyPart(EKineticShape::Cube, FVector(0.f, 40.f, 0.f), FVector(0.9f, 0.04f, 0.12f), FRotator(0.f, 0.f, 0.f), true);
	AddBodyPart(EKineticShape::Cube, FVector(0.f, -40.f, 0.f), FVector(0.9f, 0.04f, 0.12f), FRotator(0.f, 0.f, 0.f), true);
	// Legs
	KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector(25.f, 28.f, -45.f), FVector(0.14f, 0.14f, 0.36f), FRotator(15.f, 0.f, 0.f), DarkMID, false, true);
	KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector(25.f, -28.f, -45.f), FVector(0.14f, 0.14f, 0.36f), FRotator(15.f, 0.f, 0.f), DarkMID, false, true);
	KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector(-28.f, 28.f, -45.f), FVector(0.14f, 0.14f, 0.36f), FRotator(-15.f, 0.f, 0.f), DarkMID, false, true);
	KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector(-28.f, -28.f, -45.f), FVector(0.14f, 0.14f, 0.36f), FRotator(-15.f, 0.f, 0.f), DarkMID, false, true);
}

FVector ARusherEnemy::GetAimPoint() const
{
	return GetActorLocation();
}

void ARusherEnemy::OnStunned()
{
	State = EState::Recover;
	StateTime = 0.f;
	VisualRoot->SetRelativeScale3D(FVector::OneVector);
	KineticVisuals::SetColor(AccentMID, KineticPalette::Rusher);
}

void ARusherEnemy::TickAI(float DeltaSeconds, AKineticCharacter* Player)
{
	StateTime += DeltaSeconds;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const FVector Me = GetActorLocation();
	const FVector PlayerLoc = Player->GetActorLocation();
	const float Dist = FVector::Dist(Me, PlayerLoc);

	// Lethal contact in any state except recovering.
	if (State == EState::Charge && Dist < KineticTuning::RusherContactRadius + 40.f)
	{
		// Player priority: a slash swung right at the impact (and facing the Rusher) wins the trade.
		const UFirstPersonKatanaComponent* K = Player->GetKatana();
		const FVector ToMe = (Me - Player->GetViewLocation()).GetSafeNormal();
		if (K && K->IsSlashing() && K->GetSlashElapsed() <= KineticTuning::RusherParryWindow && FVector::DotProduct(ToMe, Player->GetViewDirection()) > 0.35f)
		{
			FKineticHit Hit;
			Hit.Source = EKillSource::Katana;
			Hit.From = Player->GetViewLocation();
			ReceiveHit(Hit);
			return;
		}
		Player->Kill(Me, EKillSource::Katana, TEXT("RUSHER SLASH  (SLASH IT FIRST)"));
	}

	switch (State)
	{
	case EState::Idle:
	{
		bTelegraphing = false;
		SetAccentStrength(BaseAccentStrength);
		TurnToward(PlayerLoc, DeltaSeconds, KineticTuning::RusherIdleTurnRate * SpeedScale);
		const bool bSees = Dist < SightRange && FMath::Abs(PlayerLoc.Z - Me.Z) < 900.f && HasLineOfSight(Player, Me + FVector(0.f, 0.f, 30.f));
		// A gap between us: hold at the edge, facing the player (no charge -> no ledge jitter).
		if (bSees)
		{
			HoldCheckTimer -= DeltaSeconds;
			if (HoldCheckTimer <= 0.f)
			{
				HoldCheckTimer = KineticTuning::RusherPathCheckInterval;
				bHolding = !IsChargePathSolid(Me, PlayerLoc);
			}
		}
		if (bSees && bHolding)
		{
			if (Move)
			{
				Move->MaxWalkSpeed = 0.f;
				Move->StopMovementImmediately();
			}
			break;
		}
		if (bSees)
		{
			State = EState::Telegraph;
			StateTime = 0.f;
			UKineticAudioSubsystem::Play(this, EKineticSFX::EnemyRusherTelegraph, Me, KineticTuning::RusherTelegraphVolume);
			AKineticFX::SpawnRing(GetWorld(), Me, FLinearColor(1.f, 0.6f, 0.2f), 260.f, 0.3f);
		}
		else if (Move)
		{
			Move->MaxWalkSpeed = 0.f;
		}
		break;
	}
	case EState::Telegraph:
	{
		bTelegraphing = true;
		TurnToward(PlayerLoc, DeltaSeconds, 400.f * SpeedScale);
		// Rapid strobe + crouch/pop squash.
		// Bright white / orange strobe: the charge is coming.
		const bool bWhite = FMath::Fmod(StateTime * KineticTuning::RusherFlashRate, 1.f) > 0.5f;
		KineticVisuals::SetColor(AccentMID, bWhite ? FLinearColor(1.f, 0.95f, 0.85f) : KineticPalette::Rusher);
		const float Strobe = bWhite ? KineticTuning::RusherFlashStrength : 10.f;
		SetAccentStrength(Strobe);
		const float S = 1.f + 0.12f * FMath::Sin(StateTime * 40.f);
		VisualRoot->SetRelativeScale3D(FVector(1.f / S, 1.f * S, 0.85f));
		if (StateTime >= (TelegraphTime + KineticTuning::RusherExtraWindup) / SpeedScale)
		{
			ChargeDir = (PlayerLoc - Me).GetSafeNormal2D();
			if (ChargeDir.IsNearlyZero())
			{
				ChargeDir = GetActorForwardVector();
			}
			VisualRoot->SetRelativeScale3D(FVector::OneVector);
			KineticVisuals::SetColor(AccentMID, KineticPalette::Rusher);
			State = EState::Charge;
			StateTime = 0.f;
			AKineticFX::SpawnSpark(GetWorld(), Me, KineticPalette::Rusher, 1.2f);
		}
		break;
	}
	case EState::Charge:
	{
		bTelegraphing = true;
		SetAccentStrength(26.f);
		// Slight homing so circling the Rusher is the answer, not side-stepping forever.
		const FVector Want = (PlayerLoc - Me).GetSafeNormal2D();
		ChargeDir = FMath::VInterpNormalRotationTo(ChargeDir, Want, DeltaSeconds, 70.f);
		// Never run off a ledge: stop dead at the edge instead of sliding / spinning along it.
		if (!HasFloorAt(Me, ChargeDir, KineticTuning::RusherLedgeProbe))
		{
			if (Move)
			{
				Move->StopMovementImmediately();
				Move->MaxWalkSpeed = 0.f;
			}
			State = EState::Recover;
			StateTime = 0.f;
			bHolding = true;
			HoldCheckTimer = KineticTuning::RusherPathCheckInterval;
			break;
		}
		TurnToward(Me + ChargeDir * 500.f, DeltaSeconds, KineticTuning::RusherChargeTurnRate);
		if (Move)
		{
			Move->MaxWalkSpeed = ChargeSpeed * SpeedScale;
			AddMovementInput(ChargeDir, 1.f);
		}
		const bool bStalled = StateTime > 0.25f && GetVelocity().Size2D() < 250.f;
		if (StateTime >= ChargeTime || bStalled)
		{
			State = EState::Recover;
			StateTime = 0.f;
		}
		break;
	}
	case EState::Recover:
		bTelegraphing = false;
		TurnToward(PlayerLoc, DeltaSeconds, KineticTuning::RusherIdleTurnRate); // keep facing the player, smoothly
		SetAccentStrength(BaseAccentStrength * 0.4f);
		if (Move)
		{
			Move->MaxWalkSpeed = 0.f;
		}
		if (StateTime >= RecoverTime / SpeedScale)
		{
			State = EState::Idle;
			StateTime = 0.f;
		}
		break;
	}
}

bool ARusherEnemy::HasFloorAt(const FVector& Me, const FVector& Dir, float Distance) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return true;
	}
	const float Half = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 62.f;
	const FVector Start = Me + Dir.GetSafeNormal2D() * Distance + FVector(0.f, 0.f, 20.f);
	const FVector End = Start - FVector(0.f, 0.f, Half + KineticTuning::RusherMaxStepDown + 20.f);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RusherFloor), false, this);
	return World->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
}

bool ARusherEnemy::IsChargePathSolid(const FVector& Me, const FVector& Target) const
{
	const FVector Flat = FVector(Target.X - Me.X, Target.Y - Me.Y, 0.f);
	const float Len = FMath::Min(Flat.Size(), ChargeSpeed * ChargeTime);
	const FVector Dir = Flat.GetSafeNormal();
	for (float D = KineticTuning::RusherLedgeProbe; D < Len; D += 120.f)
	{
		if (!HasFloorAt(Me, Dir, D))
		{
			return false;
		}
	}
	return true;
}
