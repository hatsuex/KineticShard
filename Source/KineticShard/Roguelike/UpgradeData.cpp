#include "Roguelike/UpgradeData.h"
#include "Core/KineticVisuals.h"

namespace
{
	const FLinearColor UpBlade(0.85f, 0.95f, 1.f);
	const FLinearColor UpMove(0.2f, 0.95f, 1.f);
	const FLinearColor UpCard(1.f, 0.72f, 0.18f);
	const FLinearColor UpSurv(0.35f, 1.f, 0.55f);
	const FLinearColor UpSlam(0.62f, 0.45f, 1.f);

	const FUpgradeDef Defs[Upgrades::Num] =
	{
		{ TEXT("HOMING DEFLECT"),    TEXT("Deflected shots seek the nearest enemy."),                         TEXT("<>"),  TEXT("BLADE"),    UpBlade },
		{ TEXT("PHANTOM DASH"),      TEXT("Air Dash leaves a trail that detonates after 1s."),                 TEXT(">>"),  TEXT("MOVEMENT"), UpMove },
		{ TEXT("BLOOD RESET"),       TEXT("Airborne katana kills refund your double jump."),                   TEXT("^"),   TEXT("BLADE"),    UpBlade },
		{ TEXT("TRIPLE POCKET"),     TEXT("Hold 3 Soul Cards instead of 2."),                                  TEXT("III"), TEXT("CARDS"),    UpCard },
		{ TEXT("WIDE CLEAVE"),       TEXT("Katana reach and arc +40%."),                                       TEXT("()"),  TEXT("BLADE"),    UpBlade },
		{ TEXT("KINETIC OVERDRIVE"), TEXT("Each kill: +15% speed for 3s. Stacks 3x."),                         TEXT("+"),   TEXT("MOVEMENT"), UpMove },
		{ TEXT("SHATTER WAVE"),      TEXT("Sacrificing a card releases a shockwave that kills nearby enemies."), TEXT("*"), TEXT("CARDS"),    UpCard },
		{ TEXT("TIME DILATOR"),      TEXT("Hold RMB in the air: time slows to 30%."),                           TEXT("~"),   TEXT("SURVIVAL"), UpSurv },
		{ TEXT("WALLRUN SURGE"),     TEXT("Wallrun speed and wall-jump power +30%."),                           TEXT("||"),  TEXT("MOVEMENT"), UpMove },
		{ TEXT("RICOCHET KUNAI"),    TEXT("Kunai bounce to 2 more enemies."),                                   TEXT("/\\"), TEXT("CARDS"),    UpCard },
		{ TEXT("SHIELD BREAKER"),    TEXT("Katana slashes cut straight through Aegis shields."),                 TEXT("#"),   TEXT("BLADE"),    UpBlade },
		{ TEXT("SECOND WIND"),       TEXT("Survive one lethal hit per attempt."),                               TEXT("+1"),  TEXT("SURVIVAL"), UpSurv },
		{ TEXT("VAMPIRE SHARD"),     TEXT("Every 3rd kill grants a random Soul Card."),                         TEXT("3"),   TEXT("CARDS"),    UpCard },
		{ TEXT("METEOR RADIUS"),     TEXT("Meteor Slam radius +60% and bounces you back up."),                  TEXT("O"),   TEXT("SLAM"),     UpSlam },
		{ TEXT("ACE REFLEX"),        TEXT("Deflect window +50%, deflected shots fly 2x faster."),               TEXT("!"),   TEXT("BLADE"),    UpBlade },
		{ TEXT("VELOCITY THROW"),    TEXT("Thrown katana flies 35% faster with a 40% wider cut."),              TEXT("->"),  TEXT("BLADE"),    UpBlade },
		{ TEXT("BLINK MOMENTUM"),    TEXT("Blink-Strike launches you out 80% faster."),                         TEXT(">|"),  TEXT("MOVEMENT"), UpMove },
		{ TEXT("PERFECT TIMING"),    TEXT("Perfect Deflect window +60%."),                                      TEXT("o!"),  TEXT("BLADE"),    UpBlade },
		{ TEXT("DEEP FOCUS"),        TEXT("Sensory Boost energy +50% and refills 50% faster."),                 TEXT("(~)"), TEXT("SURVIVAL"), UpSurv },
		{ TEXT("FLOW STATE"),        TEXT("Flow chain window +2 seconds."),                                     TEXT("FX"),  TEXT("MOVEMENT"), UpMove },
		{ TEXT("VOLATILE"),          TEXT("Energy barrel blast radius +40%."),                                  TEXT("(*)"), TEXT("SLAM"),     UpSlam },
		{ TEXT("AFTERBURNER"),       TEXT("After your double jump, press jump again for a free Air Dash."),     TEXT("^>"),  TEXT("MOVEMENT"), UpMove },
		{ TEXT("TWIN BLINK"),        TEXT("Blink-Strike holds 2 charges."),                                     TEXT("EE"),  TEXT("MOVEMENT"), UpMove },
		{ TEXT("RECALL STORM"),      TEXT("The returning katana cuts a 2x wider path."),                       TEXT("<<"),  TEXT("BLADE"),    UpBlade },
		{ TEXT("CARD ECHO"),         TEXT("25% chance a used Soul Card is not consumed."),                     TEXT("x2"),  TEXT("CARDS"),    UpCard },
	};
}

const FUpgradeDef& Upgrades::Get(EUpgradeId Id)
{
	return Defs[FMath::Clamp(static_cast<int32>(Id), 0, Num - 1)];
}
