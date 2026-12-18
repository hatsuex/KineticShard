// Kinetic Shard - the 8 hand designed, data-driven parkour arenas.
#pragma once

#include "CoreMinimal.h"
#include "Core/ArenaTypes.h"

namespace ArenaLayouts
{
	/** Builds all base arenas (index 0..7). Endless mode loops over them with scaling. */
	TArray<FArenaLayout> BuildAll();
	/** ARENA 00 // TRAINING (appended after the run arenas, never part of a run). */
	FArenaLayout BuildTraining();
}
