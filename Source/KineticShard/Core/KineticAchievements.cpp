#include "Core/KineticAchievements.h"
#include "Core/KineticGameInstance.h"
#include "Core/KineticGameMode.h"
#include "Core/KineticSaveGame.h"
#include "Core/KineticTuning.h"
#include "Arena/ArenaManager.h"
#include "Audio/KineticAudioSubsystem.h"
#include "KineticShard.h"
#include "Engine/World.h"

static_assert(KineticAchievements::Num == KineticTuning::AchievementCount, "Achievement table and tuning count differ");

namespace
{
	const FKineticAchievementDef AchievementDefs[KineticAchievements::Num] =
	{
		{ TEXT("FIRST BLOOD"),     TEXT("Shatter your first enemy.") },
		{ TEXT("SHARD HUNTER"),    TEXT("Shatter 500 enemies in total.") },
		{ TEXT("FLAWLESS"),        TEXT("Clear all 8 arenas in one run without dying.") },
		{ TEXT("MIRROR MASTER"),   TEXT("5 Perfect Deflects in a single run.") },
		{ TEXT("ARCHITECT FALLS"), TEXT("Defeat THE ARCHITECT.") },
		{ TEXT("SPEED DEMON"),     TEXT("Defeat THE ARCHITECT in under 45 seconds.") },
		{ TEXT("CYBER"),           TEXT("Earn a CYBER medal on any arena.") },
		{ TEXT("FULL CYBER"),      TEXT("CYBER medal on all 8 arenas.") },
		{ TEXT("MAX FLOW"),        TEXT("Reach Flow x4.") },
		{ TEXT("CHAIN REACTION"),  TEXT("Kill 2+ enemies with one barrel chain.") },
	};

	UKineticSaveGame* SaveOf(const UObject* WorldContext)
	{
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		AKineticGameMode* GM = World ? World->GetAuthGameMode<AKineticGameMode>() : nullptr;
		return GM ? GM->GetStatsSave() : nullptr;
	}
}

const FKineticAchievementDef& KineticAchievements::Get(int32 Index)
{
	return AchievementDefs[FMath::Clamp(Index, 0, Num - 1)];
}

bool KineticAchievements::IsUnlocked(const UObject* WorldContext, EKineticAchievement Id)
{
	const UKineticSaveGame* Save = SaveOf(WorldContext);
	return Save && (Save->AchievementBits & (1 << static_cast<int32>(Id))) != 0;
}

int32 KineticAchievements::CountUnlocked(const UObject* WorldContext)
{
	const UKineticSaveGame* Save = SaveOf(WorldContext);
	return Save ? static_cast<int32>(FMath::CountBits64(static_cast<uint64>(static_cast<uint32>(Save->AchievementBits)))) : 0;
}

bool KineticAchievements::Unlock(const UObject* WorldContext, EKineticAchievement Id)
{
	UKineticSaveGame* Save = SaveOf(WorldContext);
	const int32 Bit = 1 << static_cast<int32>(Id);
	if (!Save || (Save->AchievementBits & Bit) != 0)
	{
		return false;
	}
	Save->AchievementBits |= Bit;
	const UWorld* World = WorldContext->GetWorld();
	AKineticGameMode* GM = World ? World->GetAuthGameMode<AKineticGameMode>() : nullptr;
	UE_LOG(LogKinetic, Log, TEXT("Achievement unlocked: %s"), Get(static_cast<int32>(Id)).Name);
	if (GM)
	{
		if (AArenaManager* Arena = GM->GetArena())
		{
			Arena->Announce(FString::Printf(TEXT("ACHIEVEMENT  //  %s"), Get(static_cast<int32>(Id)).Name));
		}
		UKineticAudioSubsystem::Play2D(WorldContext, EKineticSFX::MedalUnlock);
		if (!GM->IsAutomation())
		{
			if (UKineticGameInstance* GI = World->GetGameInstance<UKineticGameInstance>())
			{
				GI->Persist();
			}
		}
	}
	return true;
}
