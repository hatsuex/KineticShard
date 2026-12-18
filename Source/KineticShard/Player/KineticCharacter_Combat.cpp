// Kinetic Shard - player combat: katana input, card input, death handling, kill notifications.
#include "Player/KineticCharacter.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Player/KineticMovementComponent.h"
#include "Player/FirstPersonKatanaComponent.h"
#include "Core/KineticGameMode.h"
#include "Core/KineticTimeSubsystem.h"
#include "Core/KineticVisuals.h"
#include "FX/KineticFX.h"
#include "KineticShard.h"
#include "Engine/World.h"
#include "Cards/CardInventoryComponent.h"
#include "Enemies/BaseEnemy.h"
#include "Roguelike/UpgradeManagerComponent.h"
#include "Core/KineticTuning.h"

void AKineticCharacter::InputSlash()
{
	if (bDead || !IsValid(Katana))
	{
		return;
	}
	bHasMovedThisAttempt = true;
	Katana->TrySlash();
}

bool AKineticCharacter::Kill(const FVector& FromLocation, EKillSource Source, const TCHAR* Cause)
{
	if (bDead)
	{
		return false;
	}
	if (IsInvulnerable() && Source != EKillSource::Fall)
	{
		return false;
	}
	// Second Wind: the first lethal hit of an attempt is shrugged off (not the void).
	if (Source != EKillSource::Fall && IsValid(Upgrades) && Upgrades->TryConsumeSecondWind())
	{
		GrantInvulnerability(1.2f);
		AddTrauma(0.5f);
		AddFOVKick(10.f);
		if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
		{
			Time->RequestSlowMo(TEXT("SecondWind"), 0.25f, 0.35f);
		}
		AKineticFX::SpawnRing(GetWorld(), GetActorLocation(), FLinearColor(0.35f, 1.f, 0.55f), 520.f, 0.35f);
		if (IsValid(Cards))
		{
			Cards->SetFeedback(TEXT("SECOND WIND"));
		}
		return false;
	}

	bDead = true;
	if (Cause)
	{
		DeathCause = Cause;
	}
	else
	{
		switch (Source)
		{
		case EKillSource::Fall: DeathCause = TEXT("FALL"); break;
		case EKillSource::DeflectedShot: DeathCause = TEXT("ENEMY SHOT  (DEFLECT WITH LMB)"); break;
		case EKillSource::Boss: DeathCause = TEXT("THE ARCHITECT"); break;
		default: DeathCause = TEXT("ENEMY ATTACK"); break;
		}
	}
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::PlayerDeath);
	UE_LOG(LogKinetic, Log, TEXT("Player killed: source=%d from %.0f cm"), static_cast<int32>(Source), FVector::Dist(FromLocation, GetActorLocation()));
	ResetFlow();
	AddTrauma(0.6f);
	if (IsValid(KineticMovement))
	{
		KineticMovement->StopSlide();
		KineticMovement->EndWallRun(0.f);
	}
	AKineticFX::SpawnRing(GetWorld(), GetActorLocation(), KineticPalette::Hostile, 300.f, 0.25f);
	if (AKineticGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKineticGameMode>() : nullptr)
	{
		GM->OnPlayerDied();
	}
	return true;
}

void AKineticCharacter::InputCardAttack()
{
	if (bDead || !IsValid(Cards))
	{
		return;
	}
	bHasMovedThisAttempt = true;
	Cards->UseAttack();
}

void AKineticCharacter::InputSacrificePressed()
{
	if (bDead || !IsValid(Cards))
	{
		return;
	}
	bHasMovedThisAttempt = true;
	if (bTimeDilator && Cards->HasAnyCard() && IsValid(KineticMovement) && !KineticMovement->IsMovingOnGround())
	{
		// Time Dilator: hold to aim in slow motion, the sacrifice fires on release.
		bSacrificeHeld = true;
		SacrificeHeldTime = 0.f;
		if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
		{
			Time->RequestSlowMo(TEXT("TimeDilator"), 0.3f, 1.6f);
		}
		return;
	}
	Cards->Sacrifice();
}

void AKineticCharacter::InputSacrificeReleased()
{
	if (!bSacrificeHeld)
	{
		return;
	}
	bSacrificeHeld = false;
	if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
	{
		Time->ClearSlowMo(TEXT("TimeDilator"));
	}
	if (!bDead && IsValid(Cards))
	{
		Cards->Sacrifice();
	}
}

void AKineticCharacter::InputCycleCard(int32 Direction)
{
	if (IsValid(Cards))
	{
		Cards->Cycle(Direction);
	}
}

void AKineticCharacter::NotifyHitFeedback()
{
	if (const UWorld* World = GetWorld())
	{
		LastHitRealTime = World->GetRealTimeSeconds();
	}
}

void AKineticCharacter::NotifyEnemyKilled(ABaseEnemy* Enemy, EKillSource Source)
{
	// A slash or a perfect-deflect kill makes the throw ready again at once.
	if (Source == EKillSource::Katana || Source == EKillSource::DeflectedShot)
	{
		ThrowCooldown = 0.f;
	}
	if (const UWorld* World = GetWorld())
	{
		LastKillRealTime = World->GetRealTimeSeconds();
		LastHitRealTime = LastKillRealTime;
	}
	if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
	{
		Time->Hitstop(0.04f, 0.05f);
	}
	AddTrauma(Source == EKillSource::Katana ? 0.28f : 0.18f);
	SensoryEnergy = FMath::Min(GetSensoryMax(), SensoryEnergy + KineticTuning::SensoryKillRefill);
	RefillBlink();
	OnKillForStyle(Enemy, Source);
	if (AKineticGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKineticGameMode>() : nullptr)
	{
		GM->NotifyKill(Source);
	}
	if (IsValid(Katana) && Katana->IsArmed() && Source == EKillSource::Katana)
	{
		Katana->PlayFlourish(KineticPalette::BladeEdge);
	}
	// Blood Reset: an airborne katana kill refunds the air jump.
	if (bBloodReset && Source == EKillSource::Katana && IsValid(KineticMovement) && !KineticMovement->IsMovingOnGround())
	{
		RestoreAirJumps();
		bJumpedSinceGrounded = true;
		KineticMovement->Velocity.Z = FMath::Max(KineticMovement->Velocity.Z, 350.f);
	}
	if (IsValid(Upgrades))
	{
		Upgrades->OnKill(Source);
	}
}

void AKineticCharacter::PlayFinisher(const FVector& KillLocation)
{
	if (bDead)
	{
		return;
	}
	if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
	{
		Time->RequestSlowMo(TEXT("Finisher"), KineticTuning::FinisherTimeScale, KineticTuning::FinisherDuration);
	}
	FinisherZoomTimer = KineticTuning::FinisherDuration;
	AddTrauma(0.2f);
	AKineticFX::SpawnRing(GetWorld(), KillLocation, FLinearColor(1.f, 1.f, 1.f), 380.f, 0.45f);
}
