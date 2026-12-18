// Kinetic Shard - the 10 achievements (static data) and the unlock helper that writes them to the save.
#pragma once

#include "CoreMinimal.h"

class UObject;

enum class EKineticAchievement : uint8
{
	FirstBlood,      // first kill
	ShardHunter,     // 500 total kills
	Flawless,        // clear all 8 arenas in one run (started at arena 1) without dying
	MirrorMaster,    // 5 perfect deflects in one run
	ArchitectFalls,  // defeat THE ARCHITECT
	SpeedDemon,      // defeat THE ARCHITECT in under 45 seconds
	CyberMedal,      // earn a CYBER medal
	FullCyber,       // CYBER medal on all 8 arenas
	MaxFlow,         // reach Flow x4
	ChainReaction,   // barrel multi-kill
	Count
};

struct FKineticAchievementDef
{
	const TCHAR* Name;
	const TCHAR* Description;
};

namespace KineticAchievements
{
	constexpr int32 Num = static_cast<int32>(EKineticAchievement::Count);
	const FKineticAchievementDef& Get(int32 Index);
	bool IsUnlocked(const UObject* WorldContext, EKineticAchievement Id);
	int32 CountUnlocked(const UObject* WorldContext);
	/** Sets the bit in the save, announces it and persists (automation runs never persist). Returns true if new. */
	bool Unlock(const UObject* WorldContext, EKineticAchievement Id);
}
