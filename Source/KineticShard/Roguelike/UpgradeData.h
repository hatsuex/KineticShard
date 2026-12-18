// Kinetic Shard - the 25 roguelike upgrades (static data: name, description, glyph, accent colour).
#pragma once

#include "CoreMinimal.h"

enum class EUpgradeId : uint8
{
	HomingDeflect,
	PhantomDash,
	BloodReset,
	TriplePocket,
	WideCleave,
	KineticOverdrive,
	ShatterWave,
	TimeDilator,
	WallrunSurge,
	RicochetKunai,
	ShieldBreaker,
	SecondWind,
	VampireShard,
	MeteorRadius,
	AceReflex,
	VelocityThrow,
	BlinkMomentum,
	PerfectTiming,
	DeepFocus,
	FlowState,
	Volatile,
	Afterburner,
	TwinBlink,
	RecallStorm,
	CardEcho,
	Count
};

struct FUpgradeDef
{
	const TCHAR* Name;
	const TCHAR* Description;
	const TCHAR* Glyph;
	const TCHAR* Category;
	FLinearColor Color;
};

namespace Upgrades
{
	constexpr int32 Num = static_cast<int32>(EUpgradeId::Count);
	const FUpgradeDef& Get(EUpgradeId Id);
	inline const FUpgradeDef& Get(uint8 Id) { return Get(static_cast<EUpgradeId>(FMath::Min<int32>(Id, Num - 1))); }
}
