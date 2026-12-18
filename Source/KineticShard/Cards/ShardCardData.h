// Kinetic Shard - static Soul Card definitions (names, colours, labels shown on HUD).
#pragma once

#include "CoreMinimal.h"
#include "Core/ArenaTypes.h"
#include "Core/KineticVisuals.h"

struct FShardCardInfo
{
	const TCHAR* Name = TEXT("");
	const TCHAR* AttackName = TEXT("");
	const TCHAR* SacrificeName = TEXT("");
	const TCHAR* Glyph = TEXT("");
	FLinearColor Color = FLinearColor::White;
};

namespace ShardCards
{
	inline FShardCardInfo Get(ECardType Type)
	{
		FShardCardInfo I;
		I.Color = KineticPalette::CardColor(Type);
		switch (Type)
		{
		case ECardType::Kunai:
			I.Name = TEXT("KUNAI"); I.AttackName = TEXT("PIERCING THROW"); I.SacrificeName = TEXT("AIR DASH"); I.Glyph = TEXT("K");
			break;
		case ECardType::Scatter:
			I.Name = TEXT("SCATTER"); I.AttackName = TEXT("KINETIC BLAST"); I.SacrificeName = TEXT("BLAST JUMP"); I.Glyph = TEXT("S");
			break;
		case ECardType::Surge:
			I.Name = TEXT("SURGE"); I.AttackName = TEXT("ENERGY CLEAVE"); I.SacrificeName = TEXT("METEOR SLAM"); I.Glyph = TEXT("V");
			break;
		case ECardType::Prism:
			I.Name = TEXT("PRISM"); I.AttackName = TEXT("REFRACTOR BEAM"); I.SacrificeName = TEXT("PHASE DASH"); I.Glyph = TEXT("P");
			break;
		case ECardType::Vortex:
			I.Name = TEXT("VORTEX"); I.AttackName = TEXT("GRAVITY WELL"); I.SacrificeName = TEXT("REPULSE WAVE"); I.Glyph = TEXT("@");
			break;
		case ECardType::Tether:
			I.Name = TEXT("TETHER"); I.AttackName = TEXT("TRIPLE BURST"); I.SacrificeName = TEXT("GRAPPLE ZIP"); I.Glyph = TEXT("T");
			break;
		default:
			I.Name = TEXT("EMPTY"); I.AttackName = TEXT("-"); I.SacrificeName = TEXT("-"); I.Glyph = TEXT("-");
			break;
		}
		return I;
	}

	inline ECardType Random()
	{
		return static_cast<ECardType>(FMath::RandRange(1, 6));
	}
}
