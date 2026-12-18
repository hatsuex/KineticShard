// Kinetic Shard - Flow multiplier (chained kills -> speed) and style tags (AIR SLASH, WALLRUN KILL...).
#include "Player/KineticCharacter.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Player/KineticMovementComponent.h"
#include "Core/KineticTuning.h"
#include "Core/KineticGameMode.h"
#include "Core/KineticAchievements.h"
#include "Core/KineticVisuals.h"
#include "Enemies/BaseEnemy.h"
#include "Engine/World.h"

float AKineticCharacter::GetFlow01() const
{
	return FlowLevel > 0 ? FMath::Clamp(FlowTimer / GetFlowWindow(), 0.f, 1.f) : 0.f;
}

void AKineticCharacter::ResetFlow()
{
	FlowLevel = 0;
	FlowTimer = 0.f;
	if (IsValid(KineticMovement))
	{
		KineticMovement->FlowMultiplier = 1.f;
	}
}

void AKineticCharacter::UpdateFlow(float DeltaSeconds)
{
	if (FlowLevel > 0)
	{
		FlowTimer -= DeltaSeconds;
		if (FlowTimer <= 0.f)
		{
			ResetFlow();
		}
	}
	// Expire old style tags (real time so slow-mo doesn't freeze the feed).
	if (const UWorld* World = GetWorld())
	{
		const float Now = World->GetRealTimeSeconds();
		StyleTags.RemoveAll([Now](const FStyleTag& T) { return Now - T.RealTime > KineticTuning::StyleTagLifetime; });
	}
}

void AKineticCharacter::PushStyleTag(const FString& Text, const FLinearColor& Color, int32 Points)
{
	const UWorld* World = GetWorld();
	FStyleTag Tag;
	Tag.Text = Text;
	Tag.Color = Color;
	Tag.Points = Points * FMath::Max(1, FlowLevel);
	Tag.RealTime = World ? World->GetRealTimeSeconds() : 0.f;
	StyleTags.Insert(Tag, 0);
	if (StyleTags.Num() > KineticTuning::StyleTagMax)
	{
		StyleTags.SetNum(KineticTuning::StyleTagMax);
	}
	if (AKineticGameMode* GM = World ? World->GetAuthGameMode<AKineticGameMode>() : nullptr)
	{
		GM->AddStylePoints(Tag.Points);
	}
}

void AKineticCharacter::OnKillForStyle(ABaseEnemy* Enemy, EKillSource Source)
{
	// Flow chain.
	const int32 PrevFlow = FlowLevel;
	FlowLevel = FMath::Min(FlowLevel + 1, KineticTuning::FlowMaxLevel);
	FlowTimer = GetFlowWindow();
	if (FlowLevel > PrevFlow)
	{
		UKineticAudioSubsystem::Play2D(this, EKineticSFX::FlowComboUp);
	}
	if (FlowLevel >= KineticTuning::FlowMaxLevel)
	{
		KineticAchievements::Unlock(this, EKineticAchievement::MaxFlow);
	}
	if (IsValid(KineticMovement))
	{
		KineticMovement->FlowMultiplier = 1.f + KineticTuning::FlowSpeedPerLevel * FlowLevel;
	}

	// Style tag: the most specific context wins.
	const bool bAir = IsValid(KineticMovement) && KineticMovement->IsFalling();
	const bool bWall = IsValid(KineticMovement) && KineticMovement->IsWallRunning();
	const FLinearColor Cyan = KineticPalette::BladeEdge;
	const FLinearColor Gold(1.f, 0.8f, 0.3f, 1.f);
	switch (KillContext)
	{
	case EKineticKillContext::Blink:  PushStyleTag(TEXT("BLINK STRIKE"), Cyan, KineticTuning::StylePoints * 2); return;
	case EKineticKillContext::Recall: PushStyleTag(TEXT("RECALL KILL"), Cyan, KineticTuning::StylePoints * 2); return;
	case EKineticKillContext::Throw:  PushStyleTag(TEXT("KATANA THROW"), Cyan, KineticTuning::StylePoints); return;
	default: break;
	}
	if (Source == EKillSource::Katana)
	{
		if (bWall)
		{
			PushStyleTag(TEXT("WALLRUN KILL"), KineticPalette::Wallrun, KineticTuning::StylePoints * 2);
		}
		else if (bAir)
		{
			PushStyleTag(TEXT("AIR SLASH"), Cyan, KineticTuning::StylePoints);
		}
	}
	else if (Source == EKillSource::DeflectedShot)
	{
		PushStyleTag(TEXT("RETURN TO SENDER"), Gold, KineticTuning::StylePoints);
	}
	else if (Source == EKillSource::Slam)
	{
		PushStyleTag(TEXT("METEOR"), Gold, KineticTuning::StylePoints);
	}
	else if (Source == EKillSource::Barrel)
	{
		const UWorld* World = GetWorld();
		const float Now = World ? World->GetRealTimeSeconds() : 0.f;
		BarrelChainKills = (Now - LastBarrelKillTime <= KineticTuning::BarrelMultiKillWindow) ? BarrelChainKills + 1 : 1;
		LastBarrelKillTime = Now;
		if (BarrelChainKills == 2)
		{
			PushStyleTag(TEXT("BARREL MULTI-KILL"), FLinearColor(1.f, 0.4f, 0.05f, 1.f), KineticTuning::StylePoints * 2);
			KineticAchievements::Unlock(this, EKineticAchievement::ChainReaction);
		}
	}
}

float AKineticCharacter::GetFlowWindow() const
{
	return KineticTuning::FlowWindow + FlowWindowBonus;
}
