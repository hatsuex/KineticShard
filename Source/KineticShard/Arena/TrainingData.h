// Kinetic Shard - ARENA 00 // TRAINING: shared coordinates for the layout (ArenaLayouts) and the stage
// director (TrainingDirector). Five rooms run along +X; each room ends in a door that only opens once the
// stage is done. Death is never a run reset here: the player is put back at the stage checkpoint instantly.
#pragma once

#include "CoreMinimal.h"

namespace KineticTraining
{
	constexpr int32 NumStages = 5;

	// --- Stage 1: MOVEMENT (run, wallrun gap, slide-jump gap) --------------------------------------------------
	const FVector Spawn1(0.f, 0.f, 100.f);
	constexpr float P1MinX = -400.f, P1MaxX = 1200.f;
	constexpr float Gap1MaxX = 3600.f;                   // 2400cm gap, cyan wallrun panel along +Y side
	constexpr float WallrunY = 560.f;
	constexpr float P2MinX = 3600.f, P2MaxX = 4600.f;    // mid checkpoint
	constexpr float P3MinX = 6200.f;                     // 1600cm gap: slide-jump (+ air jump)
	constexpr float PlatHalfY = 600.f;

	// --- Stage 2: SWORD & DEFLECT (static Sentinel across a side void) -----------------------------------------
	constexpr float Door1X = 7000.f;
	const FVector Spawn2(7250.f, 0.f, 100.f);
	const FVector Sentinel2(8400.f, 3300.f, 350.f);      // surface (top of its pillar)
	constexpr float Door2X = 9300.f;
	constexpr float P3MaxX = 9800.f;

	// --- Stage 3: THROW & BLINK (crystal over a void, enemy on the far side) ------------------------------------
	const FVector Spawn3(9500.f, 0.f, 100.f);
	const FVector Anchor3(11050.f, 0.f, 420.f);
	constexpr float P4MinX = 12300.f;
	const FVector Enemy3(13200.f, 0.f, 0.f);
	constexpr float Door3X = 13900.f;

	// --- Stage 4: SOUL CARD (Kunai: F shoots the tower Sentinel, RMB air-dashes the gap) ------------------------
	const FVector Spawn4(14150.f, 0.f, 100.f);
	const FVector Card4A(14400.f, -320.f, 0.f);
	const FVector Card4B(14400.f, 320.f, 0.f);
	const FVector Sentinel4(15200.f, 2700.f, 1300.f);
	constexpr float P4MaxX = 15600.f;
	constexpr float P5MinX = 17400.f;                    // 1800cm gap: jump + Kunai air dash
	constexpr float Door4X = 17900.f;

	// --- Stage 5: SENSORY BOOST (jump pad flight past Sentinels into the portal) --------------------------------
	const FVector Spawn5(18150.f, 0.f, 100.f);
	constexpr float P5MaxX = 18800.f;
	const FVector Pad5(18500.f, 0.f, 0.f);
	const FVector Pad5Launch(1400.f, 0.f, 2300.f);
	constexpr float P6MinX = 20600.f, P6MaxX = 23400.f;
	constexpr float P6TopZ = 400.f;
	const FVector Sentinel5A(20300.f, 1900.f, 1500.f);
	const FVector Sentinel5B(20300.f, -1900.f, 1500.f);
	const FVector Portal(22700.f, 0.f, 400.f);

	constexpr float DoorHeight = 700.f;
	constexpr float EnemySpeedScale = 0.6f;              // training enemies aim / fire slower (min 0.5)
}
