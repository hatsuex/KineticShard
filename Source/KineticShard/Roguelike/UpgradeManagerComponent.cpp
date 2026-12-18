#include "Roguelike/UpgradeManagerComponent.h"
#include "Player/KineticCharacter.h"
#include "Player/KineticMovementComponent.h"
#include "Player/FirstPersonKatanaComponent.h"
#include "Cards/CardInventoryComponent.h"
#include "Cards/ShardCardData.h"
#include "FX/KineticFX.h"
#include "Core/KineticVisuals.h"
#include "Core/KineticTuning.h"
#include "Arena/EnergyBarrelActor.h"

UUpgradeManagerComponent::UUpgradeManagerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

AKineticCharacter* UUpgradeManagerComponent::GetCharacter() const
{
	return Cast<AKineticCharacter>(GetOwner());
}

void UUpgradeManagerComponent::Grant(uint8 Id)
{
	if (Id >= Upgrades::Num || Owned.Contains(Id))
	{
		return;
	}
	Owned.Add(Id);
	ApplyAll();
}

TArray<uint8> UUpgradeManagerComponent::RollDraft(int32 Count) const
{
	TArray<uint8> Pool;
	for (int32 i = 0; i < Upgrades::Num; ++i)
	{
		if (!Owned.Contains(static_cast<uint8>(i)))
		{
			Pool.Add(static_cast<uint8>(i));
		}
	}
	TArray<uint8> Result;
	while (Result.Num() < Count && Pool.Num() > 0)
	{
		const int32 Pick = FMath::RandRange(0, Pool.Num() - 1);
		Result.Add(Pool[Pick]);
		Pool.RemoveAtSwap(Pick);
	}
	return Result;
}

void UUpgradeManagerComponent::ResetRun()
{
	Owned.Reset();
	ApplyAll();
	OnAttemptStart();
}

void UUpgradeManagerComponent::OnAttemptStart()
{
	OverdriveStacks = 0;
	OverdriveTimer = 0.f;
	VampireKills = 0;
	bSecondWindArmed = Has(EUpgradeId::SecondWind);
	ApplySpeed();
}

void UUpgradeManagerComponent::ApplyAll()
{
	AKineticCharacter* Char = GetCharacter();
	if (!IsValid(Char))
	{
		return;
	}
	Char->bTimeDilator = Has(EUpgradeId::TimeDilator);
	Char->bBloodReset = Has(EUpgradeId::BloodReset);
	Char->bPhantomDash = Has(EUpgradeId::PhantomDash);
	Char->bMeteorRadius = Has(EUpgradeId::MeteorRadius);
	Char->ThrowSpeedMultiplier = Has(EUpgradeId::VelocityThrow) ? KineticTuning::UpVelocityThrowSpeed : 1.f;
	Char->ThrowWidthMultiplier = Has(EUpgradeId::VelocityThrow) ? KineticTuning::UpVelocityThrowWidth : 1.f;
	Char->RecallWidthMultiplier = Has(EUpgradeId::RecallStorm) ? KineticTuning::UpRecallStormWidth : 1.f;
	Char->BlinkExitMultiplier = Has(EUpgradeId::BlinkMomentum) ? KineticTuning::UpBlinkMomentumExit : 1.f;
	Char->SensoryCapacityMultiplier = Has(EUpgradeId::DeepFocus) ? KineticTuning::UpDeepFocusCapacity : 1.f;
	Char->FlowWindowBonus = Has(EUpgradeId::FlowState) ? KineticTuning::UpFlowStateBonus : 0.f;
	Char->MaxBlinkCharges = Has(EUpgradeId::TwinBlink) ? KineticTuning::UpTwinBlinkCharges : KineticTuning::BlinkCharges;
	Char->bAfterburner = Has(EUpgradeId::Afterburner);
	AEnergyBarrelActor::RadiusMultiplier = Has(EUpgradeId::Volatile) ? KineticTuning::UpVolatileRadius : 1.f;

	if (UFirstPersonKatanaComponent* K = Char->GetKatana())
	{
		K->bHomingDeflect = Has(EUpgradeId::HomingDeflect);
		K->bShieldBreaker = Has(EUpgradeId::ShieldBreaker);
		K->RangeMultiplier = Has(EUpgradeId::WideCleave) ? 1.4f : 1.f;
		K->DeflectWindowMultiplier = Has(EUpgradeId::AceReflex) ? 1.5f : 1.f;
		K->PerfectWindowMultiplier = Has(EUpgradeId::PerfectTiming) ? KineticTuning::UpPerfectTimingWindow : 1.f;
		K->DeflectSpeedMultiplier = Has(EUpgradeId::AceReflex) ? 3.f : 1.5f;
	}
	if (UCardInventoryComponent* C = Char->GetCards())
	{
		C->SetMaxSlots(Has(EUpgradeId::TriplePocket) ? 3 : 2);
		C->bRicochetKunai = Has(EUpgradeId::RicochetKunai);
		C->bShatterWave = Has(EUpgradeId::ShatterWave);
		C->bCardEcho = Has(EUpgradeId::CardEcho);
	}
	if (UKineticMovementComponent* M = Char->GetKineticMovement())
	{
		M->WallRunMultiplier = Has(EUpgradeId::WallrunSurge) ? 1.3f : 1.f;
	}
	ApplySpeed();
}

void UUpgradeManagerComponent::ApplySpeed()
{
	if (AKineticCharacter* Char = GetCharacter())
	{
		if (UKineticMovementComponent* M = Char->GetKineticMovement())
		{
			M->SpeedMultiplier = 1.f + 0.15f * OverdriveStacks;
		}
	}
}

void UUpgradeManagerComponent::OnKill(EKillSource Source)
{
	AKineticCharacter* Char = GetCharacter();
	if (!IsValid(Char))
	{
		return;
	}
	if (Has(EUpgradeId::KineticOverdrive))
	{
		OverdriveStacks = FMath::Min(OverdriveStacks + 1, 3);
		OverdriveTimer = 3.f;
		ApplySpeed();
		Char->AddFOVKick(3.f);
	}
	if (Has(EUpgradeId::VampireShard))
	{
		++VampireKills;
		if (VampireKills >= 3)
		{
			VampireKills = 0;
			if (UCardInventoryComponent* C = Char->GetCards())
			{
				const ECardType Card = ShardCards::Random();
				if (C->AddCard(Card))
				{
					C->SetFeedback(FString::Printf(TEXT("VAMPIRE SHARD  +%s"), ShardCards::Get(Card).Name));
					AKineticFX::SpawnRing(GetWorld(), Char->GetActorLocation(), ShardCards::Get(Card).Color, 220.f, 0.3f);
				}
			}
		}
	}
}

bool UUpgradeManagerComponent::TryConsumeSecondWind()
{
	if (!bSecondWindArmed)
	{
		return false;
	}
	bSecondWindArmed = false;
	return true;
}

void UUpgradeManagerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (OverdriveStacks > 0)
	{
		OverdriveTimer -= DeltaTime;
		if (OverdriveTimer <= 0.f)
		{
			OverdriveStacks = 0;
			OverdriveTimer = 0.f;
			ApplySpeed();
		}
	}
}
