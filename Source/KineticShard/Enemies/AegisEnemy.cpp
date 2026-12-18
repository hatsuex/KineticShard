#include "Enemies/AegisEnemy.h"
#include "Player/KineticCharacter.h"
#include "FX/KineticFX.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"

AAegisEnemy::AAegisEnemy()
{
	EnemyType = EEnemyType::Aegis;
	GetCapsuleComponent()->InitCapsuleSize(48.f, 100.f);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = WalkSpeed;
		Move->MaxAcceleration = 1200.f;
		Move->bCanWalkOffLedges = false;
	}
}

void AAegisEnemy::BuildVisual()
{
	ShieldMID = KineticVisuals::MakeShield(this, KineticPalette::Aegis, 3.5f);

	UStaticMesh* BodyAsset = KineticVisuals::GetAssetMesh(TEXT("SM_Enemy_Aegis"));
	UStaticMesh* ShieldAsset = KineticVisuals::GetAssetMesh(TEXT("SM_Aegis_Shield"));

	if (BodyAsset)
	{
		if (UStaticMeshComponent* BodyComp = KineticVisuals::AddStaticMesh(this, VisualRoot, BodyAsset,
			FVector(0.f, 0.f, -100.f), FVector(1.04f), FRotator(0.f, -90.f, 0.f), false, true))
		{
			FCyberMaterialOverrides Ov;
			Ov.ArmorPlate = BodyMID;
			Ov.EmissiveDefault = AccentMID;
			KineticVisuals::ApplyCyberMaterials(BodyComp, this, Ov);
		}
		// Back weak point (warm white = "hit here")
		UMaterialInstanceDynamic* Core = KineticVisuals::MakeGlow(this, FLinearColor(1.f, 0.85f, 0.6f), 10.f);
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Sphere, FVector(-50.f, 0.f, 24.f), FVector(0.28f), FRotator::ZeroRotator, Core, false, false);
	}
	else
	{
		// Heavy block body fallback, glowing weak-point core on the back.
		AddBodyPart(EKineticShape::Cube, FVector(0, 0, 0.f), FVector(0.8f, 0.8f, 1.55f), FRotator::ZeroRotator, false);
		AddBodyPart(EKineticShape::Cube, FVector(0, 0, 86.f), FVector(0.5f, 0.6f, 0.3f), FRotator::ZeroRotator, false);
		AddBodyPart(EKineticShape::Cube, FVector(26.f, 0, 86.f), FVector(0.04f, 0.42f, 0.06f), FRotator::ZeroRotator, true);
		UMaterialInstanceDynamic* Core = KineticVisuals::MakeGlow(this, FLinearColor(1.f, 0.85f, 0.6f), 10.f);
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Sphere, FVector(-42.f, 0, 20.f), FVector(0.3f), FRotator::ZeroRotator, Core, false, false);
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector(-41.f, 0, 20.f), FVector(0.02f, 0.5f, 0.5f), FRotator::ZeroRotator, DarkMID, false, true);
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector(58.f, 0, 10.f), FVector(0.4f, 0.12f, 0.12f), FRotator::ZeroRotator, DarkMID, false, true);
	}

	if (ShieldAsset)
	{
		// Separate Brutalist cyber shield component held in front + fresnel energy field pane.
		if (UStaticMeshComponent* ShieldFrame = KineticVisuals::AddStaticMesh(this, VisualRoot, ShieldAsset,
			FVector(78.f, 0.f, 10.f), FVector(1.22f, 1.15f, 1.18f), FRotator(0.f, -90.f, 0.f), false, true))
		{
			FCyberMaterialOverrides Ov;
			Ov.ArmorPlate = BodyMID;
			Ov.EmissiveDefault = AccentMID;
			KineticVisuals::ApplyCyberMaterials(ShieldFrame, this, Ov);
		}
		ShieldMesh = KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector(88.f, 0.f, 10.f), FVector(0.03f, 1.18f, 1.85f), FRotator::ZeroRotator, ShieldMID, false, false);
	}
	else
	{
		// Shield fallback: translucent fresnel slab + glowing frame.
		ShieldMesh = KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector(78.f, 0, 10.f), FVector(0.06f, 1.55f, 2.05f), FRotator::ZeroRotator, ShieldMID, false, false);
		AddBodyPart(EKineticShape::Cube, FVector(80.f, 0, 113.f), FVector(0.05f, 1.6f, 0.05f), FRotator::ZeroRotator, true);
		AddBodyPart(EKineticShape::Cube, FVector(80.f, 0, -93.f), FVector(0.05f, 1.6f, 0.05f), FRotator::ZeroRotator, true);
		AddBodyPart(EKineticShape::Cube, FVector(80.f, 78.f, 10.f), FVector(0.05f, 0.05f, 2.1f), FRotator::ZeroRotator, true);
		AddBodyPart(EKineticShape::Cube, FVector(80.f, -78.f, 10.f), FVector(0.05f, 0.05f, 2.1f), FRotator::ZeroRotator, true);
	}
}

FVector AAegisEnemy::GetAimPoint() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 20.f);
}

bool AAegisEnemy::IsShieldBlocking(const FKineticHit& Hit) const
{
	const FVector ToAttacker = (Hit.From - GetActorLocation()).GetSafeNormal2D();
	const bool bFront = FVector::DotProduct(GetActorForwardVector(), ToAttacker) > 0.15f;
	if (bFront)
	{
		ShieldFlash = 1.f;
	}
	return bFront;
}

void AAegisEnemy::OnStunned()
{
	State = EState::Recover;
	StateTime = 0.f;
}

void AAegisEnemy::TickAI(float DeltaSeconds, AKineticCharacter* Player)
{
	StateTime += DeltaSeconds;
	ShieldFlash = FMath::FInterpTo(ShieldFlash, 0.f, DeltaSeconds, 6.f);
	KineticVisuals::SetStrength(ShieldMID, 3.5f + ShieldFlash * 14.f);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	const FVector Me = GetActorLocation();
	const FVector PlayerLoc = Player->GetActorLocation();
	const float Dist = FVector::Dist2D(Me, PlayerLoc);
	const float DZ = FMath::Abs(PlayerLoc.Z - Me.Z);
	const FVector ToPlayer = (PlayerLoc - Me).GetSafeNormal2D();
	const bool bInFront = FVector::DotProduct(GetActorForwardVector(), ToPlayer) > 0.55f;

	switch (State)
	{
	case EState::Advance:
		bTelegraphing = false;
		SetAccentStrength(BaseAccentStrength);
		TurnToward(PlayerLoc, DeltaSeconds, TurnRate * SpeedScale);
		if (Move)
		{
			const bool bAdvance = Dist > 150.f && DZ < 600.f && HasLineOfSight(Player, Me + FVector(0.f, 0.f, 60.f));
			Move->MaxWalkSpeed = bAdvance ? WalkSpeed * SpeedScale : 0.f;
			if (bAdvance)
			{
				AddMovementInput(GetActorForwardVector(), 1.f);
			}
		}
		if (Dist < BashRange && DZ < 200.f && bInFront)
		{
			State = EState::WindUp;
			StateTime = 0.f;
		}
		break;

	case EState::WindUp:
	{
		bTelegraphing = true;
		if (Move)
		{
			Move->MaxWalkSpeed = 0.f;
		}
		const float A = StateTime / (WindUpTime / SpeedScale);
		SetAccentStrength(BaseAccentStrength + 30.f * A);
		ShieldFlash = FMath::Max(ShieldFlash, A);
		VisualRoot->SetRelativeLocation(FVector(-14.f * A, 0.f, 0.f));
		if (A >= 1.f)
		{
			VisualRoot->SetRelativeLocation(FVector(26.f, 0.f, 0.f));
			AKineticFX::SpawnRing(GetWorld(), Me + GetActorForwardVector() * 110.f, KineticPalette::Aegis, 220.f, 0.2f);
			if (Dist < BashRange + 50.f && DZ < 220.f && FVector::DotProduct(GetActorForwardVector(), ToPlayer) > 0.4f)
			{
				Player->Kill(Me, EKillSource::Katana, TEXT("AEGIS SHIELD BASH  (HIT IT FROM BEHIND)"));
			}
			State = EState::Recover;
			StateTime = 0.f;
		}
		break;
	}

	case EState::Recover:
		bTelegraphing = false;
		SetAccentStrength(BaseAccentStrength * 0.5f);
		VisualRoot->SetRelativeLocation(FMath::VInterpTo(VisualRoot->GetRelativeLocation(), FVector::ZeroVector, DeltaSeconds, 8.f));
		if (Move)
		{
			Move->MaxWalkSpeed = 0.f;
		}
		if (StateTime >= RecoverTime / SpeedScale)
		{
			State = EState::Advance;
			StateTime = 0.f;
		}
		break;
	}
}
