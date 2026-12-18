// Kinetic Shard - shared data types (cards, enemies, arena layouts, medals).
#pragma once

#include "CoreMinimal.h"
#include "ArenaTypes.generated.h"

/** The four Soul Card (Shard) types. */
UENUM(BlueprintType)
enum class ECardType : uint8
{
	None,
	Kunai,
	Scatter,
	Surge,
	Tether,
	Prism,
	Vortex
};

UENUM(BlueprintType)
enum class EEnemyType : uint8
{
	Sentinel,
	Rusher,
	Aegis,
	Valkyrie,
	Phantasm,
	Turret,
	Architect
};

/** Architectural block categories. Each maps to one instanced mesh batch with its own colour code. */
UENUM(BlueprintType)
enum class EBlockType : uint8
{
	Concrete,     // matte anthracite floors / platforms
	Wall,         // darker structural walls
	Wallrun,      // wall-runnable panel (cyan striped, tagged "Wallrun")
	Pillar,       // decorative monolith (non gameplay)
	Hazard        // red edged kill block (touching it kills)
};

UENUM(BlueprintType)
enum class EMedal : uint8
{
	None,
	Bronze,
	Silver,
	Gold,
	Ace
};

/** What killed / hit something. Used for shield rules and upgrade hooks. */
UENUM(BlueprintType)
enum class EKillSource : uint8
{
	Katana,
	Kunai,
	Scatter,
	Surge,
	Tether,
	Slam,
	DeflectedShot,
	Shockwave,
	Fall,
	Barrel,
	Prism,
	Vortex,
	Boss
};

USTRUCT()
struct FArenaBlock
{
	GENERATED_BODY()

	UPROPERTY() FVector Center = FVector::ZeroVector;
	UPROPERTY() FVector Size = FVector(100.f);
	UPROPERTY() EBlockType Type = EBlockType::Concrete;
	UPROPERTY() float Yaw = 0.f;
	/** Pitch tilt in degrees for sloped downhill/uphill speed ramps (positive tilts +X up, negative tilts +X down). */
	UPROPERTY() float Pitch = 0.f;
	/** Draw thin glowing trims around the top edges (platform readability). */
	UPROPERTY() bool bEdgeTrim = true;
};

USTRUCT()
struct FArenaEnemySpawn
{
	GENERATED_BODY()

	UPROPERTY() EEnemyType Type = EEnemyType::Sentinel;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	/** Card dropped on death (None = no drop). */
	UPROPERTY() ECardType Drop = ECardType::None;
	/** Type specific variant (Laser Turret: 0 = low beam, jump it / 1 = high beam, slide under it). */
	UPROPERTY() uint8 Variant = 0;
	/** Only spawned once the run loops (endless scaling density). */
	UPROPERTY() bool bLoopOnly = false;
};

USTRUCT()
struct FArenaPickupSpawn
{
	GENERATED_BODY()

	UPROPERTY() ECardType Card = ECardType::Kunai;
	UPROPERTY() FVector Location = FVector::ZeroVector;
};

USTRUCT()
struct FArenaJumpPad
{
	GENERATED_BODY()

	UPROPERTY() FVector Location = FVector::ZeroVector;
	/** Launch velocity (cm/s). Z is the vertical kick; XY is an optional forward push. */
	UPROPERTY() FVector Launch = FVector(0.f, 0.f, 2000.f);
};

USTRUCT()
struct FArenaLaserGate
{
	GENERATED_BODY()

	/** Post bases (surface height). The beams span A -> B. */
	UPROPERTY() FVector A = FVector::ZeroVector;
	UPROPERTY() FVector B = FVector::ZeroVector;
	UPROPERTY() float Height = 280.f;
	/** Cyan energy switch that shuts the gate down when slashed / hit by the thrown katana. */
	UPROPERTY() FVector Switch = FVector::ZeroVector;
};

USTRUCT()
struct FArenaAtmosphere
{
	GENERATED_BODY()

	UPROPERTY() FLinearColor FogColor = FLinearColor(0.02f, 0.025f, 0.035f);
	UPROPERTY() FLinearColor SunColor = FLinearColor(1.f, 0.93f, 0.85f);
	UPROPERTY() FLinearColor AccentColor = FLinearColor(0.f, 0.9f, 1.f);
	UPROPERTY() float SunPitch = -38.f;
	UPROPERTY() float SunYaw = 35.f;
	UPROPERTY() float SunIntensity = 6.f;
	UPROPERTY() float FogDensity = 0.012f;
};

/** Data-driven arena definition. All arenas are built at runtime from these. */
USTRUCT()
struct FArenaLayout
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() FString Hint;
	UPROPERTY() FVector PlayerSpawn = FVector::ZeroVector;
	UPROPERTY() float SpawnYaw = 0.f;
	UPROPERTY() FVector PortalLocation = FVector::ZeroVector;
	UPROPERTY() float KillZ = -2000.f;

	/** Medal thresholds in seconds. */
	UPROPERTY() float AceTime = 10.f;
	UPROPERTY() float GoldTime = 14.f;
	UPROPERTY() float SilverTime = 20.f;

	UPROPERTY() TArray<FArenaBlock> Blocks;
	UPROPERTY() TArray<FArenaEnemySpawn> Enemies;
	UPROPERTY() TArray<FArenaPickupSpawn> Pickups;
	UPROPERTY() TArray<FArenaJumpPad> JumpPads;
	UPROPERTY() TArray<FVector> GrappleAnchors;
	UPROPERTY() TArray<FVector> Barrels;
	UPROPERTY() TArray<FArenaLaserGate> LaserGates;
	/** Floating crystal cubes the thrown katana sticks into (free blink + vertical pop). */
	UPROPERTY() TArray<FVector> BlinkAnchors;
	/** Decorative Brutalist archways (SM_ArenaArchway_6m) framing mid-track speed gates & skybridges. */
	UPROPERTY() TArray<FTransform> Archways;
	UPROPERTY() FArenaAtmosphere Atmosphere;
	/** Boss arena: boss music, boss HUD, achievement checks. */
	UPROPERTY() bool bBoss = false;
};

namespace KineticMedals
{
	inline EMedal Evaluate(const FArenaLayout& Layout, float Seconds, float TimeScale = 1.f)
	{
		if (Seconds <= Layout.AceTime * TimeScale) return EMedal::Ace;
		if (Seconds <= Layout.GoldTime * TimeScale) return EMedal::Gold;
		if (Seconds <= Layout.SilverTime * TimeScale) return EMedal::Silver;
		return EMedal::Bronze;
	}

	inline const TCHAR* Name(EMedal Medal)
	{
		switch (Medal)
		{
		case EMedal::Ace: return TEXT("CYBER");
		case EMedal::Gold: return TEXT("GOLD");
		case EMedal::Silver: return TEXT("SILVER");
		case EMedal::Bronze: return TEXT("BRONZE");
		default: return TEXT("--");
		}
	}

	inline FLinearColor Color(EMedal Medal)
	{
		switch (Medal)
		{
		case EMedal::Ace: return FLinearColor(0.55f, 1.f, 0.95f);
		case EMedal::Gold: return FLinearColor(1.f, 0.78f, 0.18f);
		case EMedal::Silver: return FLinearColor(0.78f, 0.82f, 0.88f);
		case EMedal::Bronze: return FLinearColor(0.85f, 0.48f, 0.25f);
		default: return FLinearColor(0.4f, 0.4f, 0.4f);
		}
	}

	inline int32 Points(EMedal Medal)
	{
		switch (Medal)
		{
		case EMedal::Ace: return 1000;
		case EMedal::Gold: return 700;
		case EMedal::Silver: return 450;
		case EMedal::Bronze: return 250;
		default: return 0;
		}
	}
}

/** What the player was doing when a kill happened (drives style tags). Set around a hit query, then cleared. */
UENUM()
enum class EKineticKillContext : uint8
{
	None,
	Throw,
	Recall,
	Blink
};
