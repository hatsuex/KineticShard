#include "Arena/ArenaLayouts.h"
#include "Core/KineticTuning.h"
#include "Arena/TrainingData.h"

// Movement reference (see KineticMovementComponent / KineticCharacter):
//   ground run ~1200cm/s, slide-jump ~1650-1900cm/s, Flow x4 + Unarmed ~2000-2400cm/s
//   ground jump ~177cm high, air jump +~150cm, ~1400-1900cm horizontal on flat (2400cm+ downhill)
//   Blast Jump ~1220cm high, Air Dash ~450cm burst + 1450cm/s carry, wallrun 2200-3500cm+, jump pads 1800-2400 up.
// Conventions: +X is "forward" through every arena. Platform helpers take the TOP surface height.
// Ground enemies / cards are given on the surface; the arena manager lifts them by their own size.

namespace
{
	struct FArenaBuilder
	{
		FArenaLayout& L;
		explicit FArenaBuilder(FArenaLayout& InL) : L(InL) {}

		void Block(const FVector& Center, const FVector& Size, EBlockType Type, float Yaw = 0.f, bool bTrim = true, float Pitch = 0.f)
		{
			FArenaBlock B;
			B.Center = Center;
			B.Size = Size;
			B.Type = Type;
			B.Yaw = Yaw;
			B.Pitch = Pitch;
			B.bEdgeTrim = bTrim;
			L.Blocks.Add(B);
		}

		/** Floating concrete platform with a support pillar sinking into the fog. */
		void Plat(float X, float Y, float TopZ, float SX, float SY, float Thick = 120.f, bool bSupport = true)
		{
			Block(FVector(X, Y, TopZ - Thick * 0.5f), FVector(SX, SY, Thick), EBlockType::Concrete);
			if (bSupport)
			{
				const float W = FMath::Min(SX, SY) * 0.28f;
				const float H = 5600.f;
				Block(FVector(X, Y, TopZ - Thick - H * 0.5f), FVector(W, W, H), EBlockType::Pillar, 0.f, false);
			}
		}

		/** Sleek elevated Brutalist sky-bridge (auto-skinned with SM_BridgeSegment_4m when Width <= 450). */
		void Bridge(float StartX, float EndX, float Y, float TopZ, float Width = 420.f, float Thick = 96.f)
		{
			const float Len = FMath::Abs(EndX - StartX);
			Block(FVector((StartX + EndX) * 0.5f, Y, TopZ - Thick * 0.5f), FVector(Len, Width, Thick), EBlockType::Concrete);
		}

		/** Smooth sloped downhill or uphill speed-ramp connecting (StartX, StartZ) to (EndX, EndZ) along +X. */
		void Ramp(float StartX, float EndX, float Y, float StartZ, float EndZ, float Width = 900.f, float Thick = 110.f)
		{
			const float DX = EndX - StartX;
			const float DZ = EndZ - StartZ;
			const float SlopeLen = FMath::Sqrt(DX * DX + DZ * DZ) + 48.f;
			const float PitchDeg = FMath::RadiansToDegrees(FMath::Atan2(DZ, DX));
			const FVector UpNormal = FRotator(PitchDeg, 0.f, 0.f).Quaternion().GetUpVector();
			const FVector SurfMid((StartX + EndX) * 0.5f, Y, (StartZ + EndZ) * 0.5f);
			Block(SurfMid - UpNormal * (Thick * 0.5f), FVector(SlopeLen, Width, Thick), EBlockType::Concrete, 0.f, true, PitchDeg);
		}

		/** Monumental Brutalist archway (SM_ArenaArchway_6m) framing a speed gate or skybridge. */
		void Arch(float X, float Y, float BaseZ, float Yaw = 0.f, float Scale = 1.25f)
		{
			const FQuat Q = FRotator(0.f, Yaw + 90.f, 0.f).Quaternion();
			L.Archways.Add(FTransform(Q, FVector(X, Y, BaseZ), FVector(Scale, Scale * 0.85f, Scale)));
		}

		/** Decorative near-field Brutalist monolith tower flanking the track for intense parallax speed. */
		void Tower(float X, float Y, float TopZ, float W = 900.f, float D = 900.f, float H = 7200.f, float Yaw = 0.f)
		{
			Block(FVector(X, Y, TopZ - H * 0.5f), FVector(W, D, H), EBlockType::Pillar, Yaw, false);
		}

		/** Low cover wall standing on a surface. */
		void Cover(float X, float Y, float BaseZ, float SX, float SY, float H)
		{
			Block(FVector(X, Y, BaseZ + H * 0.5f), FVector(SX, SY, H), EBlockType::Wall);
		}

		/** Wall-runnable panel. bAlongX = panel runs along the X axis (supports optional Yaw for curved turns). */
		void RunWall(float X, float Y, float BottomZ, float Length, float Height, bool bAlongX = true, float Yaw = 0.f)
		{
			const FVector Size = bAlongX ? FVector(Length, 60.f, Height) : FVector(60.f, Length, Height);
			Block(FVector(X, Y, BottomZ + Height * 0.5f), Size, EBlockType::Wallrun, Yaw, false);
		}

		void Hazard(float X, float Y, float TopZ, float SX, float SY, float H = 36.f)
		{
			Block(FVector(X, Y, TopZ - H * 0.5f), FVector(SX, SY, H), EBlockType::Hazard);
		}

		void Enemy(EEnemyType Type, float X, float Y, float Z, float Yaw = 180.f, ECardType Drop = ECardType::None, bool bLoopOnly = false)
		{
			FArenaEnemySpawn E;
			E.Type = Type;
			E.Location = FVector(X, Y, Z);
			E.Yaw = Yaw;
			E.Drop = Drop;
			E.bLoopOnly = bLoopOnly;
			L.Enemies.Add(E);
		}

		void Turret(float X, float Y, float SurfaceZ, bool bHighBeam, float Yaw = 0.f)
		{
			Enemy(EEnemyType::Turret, X, Y, SurfaceZ, Yaw);
			L.Enemies.Last().Variant = bHighBeam ? 1 : 0;
		}

		void Card(ECardType Type, float X, float Y, float SurfaceZ, float Lift = 95.f)
		{
			FArenaPickupSpawn P;
			P.Card = Type;
			P.Location = FVector(X, Y, SurfaceZ + Lift);
			L.Pickups.Add(P);
		}

		void Pad(float X, float Y, float SurfaceZ, const FVector& Launch)
		{
			FArenaJumpPad P;
			P.Location = FVector(X, Y, SurfaceZ);
			P.Launch = Launch;
			L.JumpPads.Add(P);
		}

		void Anchor(float X, float Y, float Z)
		{
			L.GrappleAnchors.Add(FVector(X, Y, Z));
		}

		void Barrel(float X, float Y, float SurfaceZ)
		{
			L.Barrels.Add(FVector(X, Y, SurfaceZ));
		}

		/** Laser gate between two surface points + the cyan switch that powers it down. */
		void Gate(float AX, float AY, float BX, float BY, float SurfaceZ, float SX, float SY, float SwitchZ, float Height = 300.f)
		{
			FArenaLaserGate G;
			G.A = FVector(AX, AY, SurfaceZ);
			G.B = FVector(BX, BY, SurfaceZ);
			G.Height = Height;
			G.Switch = FVector(SX, SY, SwitchZ);
			L.LaserGates.Add(G);
		}

		void BlinkAnchor(float X, float Y, float Z)
		{
			L.BlinkAnchors.Add(FVector(X, Y, Z));
		}

		void Spawn(float X, float Y, float SurfaceZ, float Yaw = 0.f)
		{
			L.PlayerSpawn = FVector(X, Y, SurfaceZ + 100.f);
			L.SpawnYaw = Yaw;
		}

		void Portal(float X, float Y, float SurfaceZ)
		{
			L.PortalLocation = FVector(X, Y, SurfaceZ);
		}

		void Medals(float Ace, float Gold, float Silver)
		{
			L.AceTime = Ace;
			L.GoldTime = Gold;
			L.SilverTime = Silver;
		}

		/** Layered Brutalist cyber-megastructure skyline (mid-field parallax towers + colossal far monoliths). */
		void Skyline(const FVector& Center, int32 Seed, float SpanScale = 1.f)
		{
			FRandomStream R(Seed);
			for (int32 i = 0; i < 24; ++i)
			{
				const bool bNear = (i < 8);
				const float Angle = (i / (bNear ? 8.f : 16.f)) * 2.f * PI + R.FRandRange(-0.18f, 0.18f);
				const float Dist = (bNear ? R.FRandRange(5200.f, 8800.f) : R.FRandRange(11500.f, 19500.f)) * SpanScale;
				const float W = bNear ? R.FRandRange(850.f, 1500.f) : R.FRandRange(1200.f, 2600.f);
				const float D = bNear ? R.FRandRange(850.f, 1500.f) : R.FRandRange(1200.f, 2600.f);
				const float H = bNear ? R.FRandRange(6500.f, 11000.f) : R.FRandRange(8500.f, 17500.f);
				const FVector P = Center + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, -6200.f + H * 0.5f + R.FRandRange(-1400.f, 1800.f));
				Block(P, FVector(W, D, H), EBlockType::Pillar, R.FRandRange(0.f, 90.f), false);
			}
		}
	};

	FLinearColor KineticPalette_Default()
	{
		return FLinearColor(0.f, 0.9f, 1.f);
	}

	FArenaAtmosphere Atmo(const FLinearColor& Fog, const FLinearColor& Sun, const FLinearColor& Accent, float Pitch, float Yaw, float Intensity, float Density)
	{
		FArenaAtmosphere A;
		A.FogColor = Fog;
		A.SunColor = Sun;
		A.AccentColor = Accent;
		A.SunPitch = Pitch;
		A.SunYaw = Yaw;
		A.SunIntensity = Intensity;
		A.FogDensity = Density;
		return A;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 01 - WAKE // SKYWAY DROP (~135m high-speed downhill sky-highway, wallrun split & plaza breach)
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena01()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("WAKE");
		L.Hint = TEXT("CTRL+SPACE SLIDE-JUMP DOWN RAMPS    WALLRUN CYAN BILLBOARDS    RMB KUNAI = AIR DASH");

		// Launch Deck + Downhill Slide-Boost Chute (instant momentum out of spawn)
		B.Spawn(-350.f, 0.f, 300.f, 0.f);
		B.Plat(-100.f, 0.f, 300.f, 900.f, 1100.f);
		B.Ramp(350.f, 1150.f, 0.f, 300.f, 60.f, 960.f);

		// Sector 1 Landing Deck across launch gap (Rusher holds ledge at X=1850)
		B.Plat(2400.f, 0.f, 0.f, 1700.f, 1200.f);
		B.Cover(2500.f, 340.f, 0.f, 140.f, 320.f, 170.f);
		B.Pad(3050.f, 360.f, 0.f, FVector(1250.f, -160.f, 1450.f));

		// Sector 2: High-Speed Skybridge + Flanking 28m Cyan Wallrun High-Route
		B.Bridge(3550.f, 6350.f, 0.f, 0.f, 440.f);
		B.Hazard(4950.f, 0.f, 18.f, 360.f, 420.f); // slide-jump right over it
		B.RunWall(4900.f, -520.f, -120.f, 2800.f, 950.f);
		B.Arch(3850.f, 0.f, 0.f, 0.f, 1.35f);
		B.Arch(6050.f, 0.f, 0.f, 0.f, 1.35f);

		// Sector 3: Relay Platform -> Second Mega Downhill Chute -> Launch Gap
		B.Plat(7150.f, 0.f, 0.f, 1600.f, 1300.f);
		B.Ramp(7950.f, 9450.f, 0.f, 0.f, -420.f, 1000.f);
		B.Arch(8700.f, 0.f, -210.f, 0.f, 1.45f);
		B.Pad(9300.f, 0.f, -380.f, FVector(1350.f, 0.f, 1750.f));
		B.RunWall(9950.f, 580.f, -500.f, 2000.f, 1000.f);

		// Sector 4: Elevated Finale Sky-Plaza + Sniper Overlook
		B.Plat(12000.f, 0.f, 0.f, 2900.f, 1800.f);
		B.Plat(11700.f, -1250.f, 480.f, 520.f, 520.f);
		B.Cover(11300.f, 340.f, 0.f, 140.f, 360.f, 180.f);
		B.Cover(11300.f, -340.f, 0.f, 140.f, 360.f, 180.f);

		// Near-field parallax megastructure towers framing the skyway
		B.Tower(4800.f, 2400.f, 3200.f, 1100.f, 1100.f, 8000.f, 12.f);
		B.Tower(8800.f, -2600.f, 2800.f, 1200.f, 1200.f, 8200.f, -15.f);

		// Enemies (7 base + 2 loop)
		B.Enemy(EEnemyType::Rusher, 1850.f, 0.f, 0.f);
		B.Enemy(EEnemyType::Sentinel, 2950.f, -320.f, 0.f);
		B.Enemy(EEnemyType::Sentinel, 7450.f, 300.f, 0.f);
		B.Enemy(EEnemyType::Valkyrie, 5200.f, 350.f, 760.f);
		B.Enemy(EEnemyType::Rusher, 11750.f, -240.f, 0.f);
		B.Enemy(EEnemyType::Sentinel, 12450.f, 360.f, 0.f);
		B.Enemy(EEnemyType::Sentinel, 11700.f, -1250.f, 480.f, 130.f);
		B.Enemy(EEnemyType::Phantasm, 12300.f, -380.f, 0.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Valkyrie, 8900.f, -300.f, 500.f, 180.f, ECardType::None, true);

		// Flow Pickups, Barrels, Crystals & Portal
		B.Card(ECardType::Kunai, 750.f, 0.f, 180.f);
		B.Card(ECardType::Kunai, 2350.f, -260.f, 0.f);
		B.Card(ECardType::Kunai, 7000.f, -260.f, 0.f);
		B.Card(ECardType::Surge, 10850.f, 0.f, 0.f);
		B.Barrel(2850.f, -180.f, 0.f);
		B.Barrel(7350.f, 160.f, 0.f);
		B.Barrel(12150.f, 120.f, 0.f);
		B.Barrel(12250.f, -180.f, 0.f);
		B.BlinkAnchor(5000.f, -200.f, 580.f);
		B.BlinkAnchor(10150.f, 0.f, 420.f);
		B.Portal(13250.f, 0.f, 0.f);

		L.KillZ = -1800.f;
		B.Medals(16.f, 22.f, 30.f);
		B.Skyline(FVector(6500.f, 0.f, 0.f), 101, 1.35f);
		L.Atmosphere = Atmo(FLinearColor(0.032f, 0.042f, 0.055f), FLinearColor(1.f, 0.92f, 0.82f), KineticPalette_Default(), -30.f, 38.f, 6.f, 0.007f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 02 - CORRIDOR // NEON CANYON (~165m high-speed alternating wallrun canyon + switch-on-the-run)
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena02()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("CORRIDOR");
		L.Hint = TEXT("CHAIN LEFT-RIGHT WALLRUNS    SLASH CYAN SWITCH MID-RUN TO DROP LASER GATE");

		// Launch Deck + Downhill Entry into the Neon Canyon
		B.Spawn(-300.f, 0.f, 260.f, 0.f);
		B.Plat(0.f, 0.f, 260.f, 950.f, 1000.f);
		B.Ramp(475.f, 1175.f, 0.f, 260.f, 40.f, 840.f);

		// Sector 1: 42m Alternating Wallrun Pinball Canyon (Right -> Left -> Right) + Narrow Center Safety Catwalk
		B.RunWall(2400.f, 460.f, -350.f, 2400.f, 1100.f);
		B.RunWall(3900.f, -460.f, -300.f, 2400.f, 1100.f);
		B.RunWall(5250.f, 460.f, -200.f, 1800.f, 1100.f);
		B.Bridge(2700.f, 4400.f, 0.f, -220.f, 340.f);
		B.Arch(1350.f, 0.f, 40.f, 0.f, 1.4f);

		// Sector 2: Laser-Gated Relay Deck (Switch sits right beside flanking wallrun for zero-stop slashing)
		B.Plat(7300.f, 0.f, 100.f, 2600.f, 1500.f);
		B.RunWall(7100.f, -720.f, 100.f, 1800.f, 750.f);
		B.Cover(6900.f, 260.f, 100.f, 140.f, 340.f, 170.f);
		B.Gate(8520.f, -520.f, 8520.f, 520.f, 100.f, 7150.f, -640.f, 320.f);

		// Sector 3: Sweeping S-Curve Angled Wallrun Chasm (Yaw ±10 deg) + Blink Shortcut
		B.RunWall(10100.f, -540.f, -150.f, 2600.f, 1150.f, true, 10.f);
		B.RunWall(12200.f, 640.f, -50.f, 2600.f, 1150.f, true, -10.f);
		B.Plat(11200.f, 60.f, 100.f, 900.f, 800.f);
		B.Pad(11450.f, 60.f, 100.f, FVector(1350.f, 120.f, 1500.f));

		// Sector 4: Terminal Courtyard
		B.Plat(15200.f, 150.f, 300.f, 2800.f, 1700.f);
		B.Arch(14050.f, 150.f, 300.f, 0.f, 1.4f);
		B.Cover(14900.f, -320.f, 300.f, 140.f, 340.f, 180.f);

		// Near-field canyon megastructure walls
		B.Tower(3600.f, 2500.f, 3500.f, 1200.f, 1200.f, 9000.f, 0.f);
		B.Tower(3600.f, -2500.f, 3200.f, 1200.f, 1200.f, 9000.f, 0.f);
		B.Tower(11200.f, 2700.f, 3800.f, 1300.f, 1300.f, 9200.f, 15.f);

		// Enemies (8 base + 2 loop)
		B.Enemy(EEnemyType::Valkyrie, 3800.f, 0.f, 750.f);
		B.Enemy(EEnemyType::Rusher, 7000.f, -200.f, 100.f);
		B.Enemy(EEnemyType::Sentinel, 7800.f, 340.f, 100.f);
		B.Enemy(EEnemyType::Sentinel, 7950.f, -320.f, 100.f);
		B.Enemy(EEnemyType::Valkyrie, 11300.f, -200.f, 920.f);
		B.Enemy(EEnemyType::Phantasm, 14800.f, 450.f, 300.f);
		B.Enemy(EEnemyType::Sentinel, 15650.f, -280.f, 300.f);
		B.Enemy(EEnemyType::Rusher, 15400.f, 180.f, 300.f);
		B.Enemy(EEnemyType::Sentinel, 15850.f, 520.f, 300.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Valkyrie, 12800.f, 0.f, 950.f, 180.f, ECardType::None, true);

		// Cards, Barrels, Crystals, Portal
		B.Card(ECardType::Kunai, 420.f, 0.f, 260.f);
		B.Card(ECardType::Kunai, 6500.f, 280.f, 100.f);
		B.Card(ECardType::Kunai, 11100.f, 60.f, 100.f);
		B.Card(ECardType::Prism, 14300.f, -350.f, 300.f);
		B.Barrel(7750.f, 120.f, 100.f);
		B.Barrel(15550.f, 150.f, 300.f);
		B.BlinkAnchor(4650.f, 0.f, 680.f);
		B.BlinkAnchor(13200.f, 150.f, 880.f);
		B.Portal(16400.f, 150.f, 300.f);

		L.KillZ = -1800.f;
		B.Medals(20.f, 27.f, 36.f);
		B.Skyline(FVector(8000.f, 0.f, 0.f), 202, 1.45f);
		L.Atmosphere = Atmo(FLinearColor(0.02f, 0.036f, 0.048f), FLinearColor(0.85f, 0.93f, 1.f), KineticPalette_Default(), -45.f, -28.f, 5.2f, 0.008f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 03 - SPIRE // ASCENSION (~140m horizontal + 38m vertical spiral climb around a colossal monolith)
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena03()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("SPIRE");
		L.Hint = TEXT("SCATTER = BLAST JUMP    SPIRAL UP THE MONOLITH WITH WALLRUNS, PADS & BLINK CRYSTALS");

		// Central Colossal Brutalist Spire Core (14m x 14m, 55m tall)
		B.Block(FVector(4200.f, 0.f, 1800.f), FVector(1400.f, 1400.f, 5800.f), EBlockType::Wall, 0.f, false);

		// Base Launch Deck + Launch Ramp into Tier 1
		B.Spawn(-350.f, 0.f, 0.f, 0.f);
		B.Plat(150.f, 0.f, 0.f, 1300.f, 1200.f);
		B.Pad(650.f, 0.f, 0.f, FVector(950.f, 0.f, 1950.f));

		// Tier 1 Terrace (Z = 950) + South Exterior Wallrun Highway climbing around the monolith
		B.Plat(2200.f, 0.f, 950.f, 1800.f, 1400.f);
		B.RunWall(4100.f, -1050.f, 800.f, 2800.f, 1100.f);
		B.Bridge(2900.f, 5500.f, -1250.f, 1250.f, 440.f);

		// Tier 2 East Terrace (Z = 1850) + High-Velocity Launch & North Wallrun Ascent
		B.Plat(6400.f, -650.f, 1850.f, 1900.f, 1700.f);
		B.Cover(6100.f, -900.f, 1850.f, 140.f, 340.f, 180.f);
		B.Pad(7050.f, -100.f, 1850.f, FVector(1100.f, 450.f, 2150.f));
		B.RunWall(8100.f, 1050.f, 1950.f, 2600.f, 1200.f);

		// Tier 3 Upper Skybridge (Z = 2950) -> Uphill Summit Ramp (Z = 2950 -> 3550)
		B.Plat(9600.f, 400.f, 2950.f, 1900.f, 1400.f);
		B.Ramp(10550.f, 12150.f, 400.f, 2950.f, 3550.f, 860.f);
		B.Arch(11350.f, 400.f, 3250.f, 0.f, 1.4f);

		// Summit Crown Plaza (Z = 3550) overlooking the golden city
		B.Plat(13450.f, 400.f, 3550.f, 2700.f, 2100.f);
		B.Cover(12900.f, 0.f, 3550.f, 150.f, 420.f, 190.f);

		// Enemies (9 base + 2 loop)
		B.Enemy(EEnemyType::Rusher, 2400.f, -200.f, 950.f);
		B.Enemy(EEnemyType::Valkyrie, 3800.f, -1550.f, 1850.f);
		B.Enemy(EEnemyType::Sentinel, 6650.f, -350.f, 1850.f);
		B.Enemy(EEnemyType::Aegis, 6400.f, -950.f, 1850.f);
		B.Enemy(EEnemyType::Valkyrie, 8400.f, 200.f, 3150.f);
		B.Enemy(EEnemyType::Sentinel, 9950.f, 650.f, 2950.f);
		B.Enemy(EEnemyType::Phantasm, 13200.f, 800.f, 3550.f);
		B.Enemy(EEnemyType::Sentinel, 13850.f, -100.f, 3550.f);
		B.Enemy(EEnemyType::Valkyrie, 13700.f, 1050.f, 4250.f);
		B.Enemy(EEnemyType::Rusher, 13500.f, 400.f, 3550.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Valkyrie, 1800.f, 700.f, 1650.f, 180.f, ECardType::None, true);

		// Cards, Barrels, Crystals, Portal
		B.Card(ECardType::Scatter, 300.f, 0.f, 0.f);
		B.Card(ECardType::Scatter, 2000.f, 300.f, 950.f);
		B.Card(ECardType::Scatter, 6100.f, -300.f, 1850.f);
		B.Card(ECardType::Kunai, 9400.f, 150.f, 2950.f);
		B.Barrel(6550.f, -650.f, 1850.f);
		B.Barrel(13650.f, 350.f, 3550.f);
		B.Barrel(13800.f, 600.f, 3550.f);
		B.BlinkAnchor(1550.f, -450.f, 1250.f);
		B.BlinkAnchor(5350.f, -950.f, 2150.f);
		B.BlinkAnchor(8850.f, 400.f, 3350.f);
		B.Portal(14550.f, 400.f, 3550.f);

		L.KillZ = -1500.f;
		B.Medals(22.f, 30.f, 42.f);
		B.Skyline(FVector(6800.f, 0.f, 1800.f), 303, 1.45f);
		L.Atmosphere = Atmo(FLinearColor(0.052f, 0.036f, 0.028f), FLinearColor(1.f, 0.78f, 0.52f), KineticPalette_Default(), -28.f, 125.f, 6.f, 0.007f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 04 - CHASM // GRAPPLE EXPRESS (~180m aerial grapple chain + mid-air wallrun fins & gorge islands)
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena04()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("CHASM");
		L.Hint = TEXT("TETHER = GRAPPLE ZIP TO GREEN ANCHORS    CHAIN WALLRUNS & CRYSTALS OVER THE ABYSS");

		// Launch Deck + Steep Downhill Takeoff Ramp
		B.Spawn(-300.f, 0.f, 450.f, 0.f);
		B.Plat(50.f, 0.f, 450.f, 1000.f, 1100.f);
		B.Ramp(550.f, 1550.f, 0.f, 450.f, 120.f, 920.f);

		// Gorge 1 (60m wide abyss): 3-Anchor Grapple Chain + Mid-Air Wallrun Fin + Floating Pylon Island
		B.Anchor(2450.f, 0.f, 620.f);
		B.Anchor(4350.f, 380.f, 780.f);
		B.Anchor(6250.f, -260.f, 720.f);
		B.RunWall(4350.f, -540.f, 100.f, 2400.f, 1000.f);
		B.Plat(4350.f, 0.f, 120.f, 900.f, 700.f);

		// Sector 2: Mid-Chasm Turbine Island (Wide high-speed combat deck with Low Laser Turret)
		B.Plat(8800.f, 0.f, 200.f, 2900.f, 1700.f);
		B.Cover(8300.f, 420.f, 200.f, 140.f, 360.f, 180.f);
		B.Arch(7600.f, 0.f, 200.f, 0.f, 1.4f);
		B.Pad(9950.f, -350.f, 200.f, FVector(1350.f, 150.f, 1650.f));

		// Gorge 2 (50m wide split abyss): Left = Twin Grapple Anchors, Right = Twin Wallrun Fins + Blink Crystal
		B.Anchor(11600.f, -450.f, 880.f);
		B.Anchor(13600.f, -200.f, 1020.f);
		B.RunWall(11700.f, 680.f, 250.f, 2200.f, 1050.f);
		B.RunWall(13900.f, -680.f, 350.f, 2000.f, 1050.f);

		// Sector 3: Citadel Skybridge & Terminal Deck (Z = 600)
		B.Bridge(14900.f, 16400.f, 0.f, 600.f, 440.f);
		B.Arch(15650.f, 0.f, 600.f, 0.f, 1.4f);
		B.Plat(17550.f, 0.f, 600.f, 2300.f, 1500.f);

		// Near-field chasm pylons
		B.Tower(3400.f, 2400.f, 3200.f, 1100.f, 1100.f, 9200.f, 20.f);
		B.Tower(12800.f, -2600.f, 3600.f, 1200.f, 1200.f, 9400.f, -12.f);

		// Enemies (9 base + 2 loop)
		B.Enemy(EEnemyType::Valkyrie, 3500.f, -500.f, 1150.f);
		B.Enemy(EEnemyType::Rusher, 8400.f, 0.f, 200.f);
		B.Enemy(EEnemyType::Sentinel, 9350.f, 480.f, 200.f);
		B.Enemy(EEnemyType::Sentinel, 9350.f, -480.f, 200.f);
		B.Turret(9550.f, -460.f, 200.f, false, 90.f); // low sweeping beam: jump over
		B.Enemy(EEnemyType::Valkyrie, 12700.f, 250.f, 1300.f);
		B.Enemy(EEnemyType::Aegis, 17150.f, -240.f, 600.f);
		B.Enemy(EEnemyType::Phantasm, 17500.f, 420.f, 600.f);
		B.Turret(17850.f, 460.f, 600.f, false, -90.f);
		B.Enemy(EEnemyType::Rusher, 9000.f, 240.f, 200.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Valkyrie, 6300.f, 600.f, 1150.f, 180.f, ECardType::None, true);

		// Cards, Barrels, Crystals, Portal
		B.Card(ECardType::Tether, 300.f, 220.f, 450.f);
		B.Card(ECardType::Tether, 300.f, -220.f, 450.f);
		B.Card(ECardType::Tether, 4350.f, 0.f, 120.f);
		B.Card(ECardType::Tether, 9800.f, 260.f, 200.f);
		B.Card(ECardType::Kunai, 8100.f, -320.f, 200.f);
		B.Card(ECardType::Prism, 16650.f, 0.f, 600.f);
		B.Barrel(9150.f, 0.f, 200.f);
		B.Barrel(17350.f, -60.f, 600.f);
		B.BlinkAnchor(3250.f, 300.f, 820.f);
		B.BlinkAnchor(12750.f, 0.f, 1080.f);
		B.Portal(18500.f, 0.f, 600.f);

		L.KillZ = -1800.f;
		B.Medals(21.f, 28.f, 38.f);
		B.Skyline(FVector(9000.f, 0.f, 200.f), 404, 1.55f);
		L.Atmosphere = Atmo(FLinearColor(0.022f, 0.046f, 0.042f), FLinearColor(0.88f, 1.f, 0.94f), KineticPalette_Default(), -38.f, 68.f, 5.2f, 0.008f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 05 - BASTION // BREACH RUN (~160m armored fortress highway, flank wallruns & smooth uphill ramps)
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena05()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("BASTION");
		L.Hint = TEXT("BREACH SHIELDS WITH SURGE SLAM, PRISM OR BARRELS    SLIDE UNDER HIGH TURRET BEAMS");

		// Elevated Breach Overlook + Downhill Assault Ramp directly into the Outer Courtyard
		B.Spawn(-350.f, 0.f, 480.f, 0.f);
		B.Plat(0.f, 0.f, 480.f, 1050.f, 1100.f);
		B.Ramp(525.f, 2125.f, 0.f, 480.f, 0.f, 1050.f);
		B.Pad(380.f, 0.f, 480.f, FVector(1250.f, 0.f, 1550.f)); // optional aerial slam launch

		// Sector 1: Huge Armored Courtyard (36m x 22m) with Twin Flanking Wallruns
		B.Plat(4000.f, 0.f, 0.f, 3800.f, 2200.f);
		B.RunWall(4000.f, -1080.f, 0.f, 3200.f, 800.f);
		B.RunWall(4000.f, 1080.f, 0.f, 3200.f, 800.f);
		B.Cover(3300.f, 550.f, 0.f, 160.f, 400.f, 220.f);
		B.Cover(3300.f, -550.f, 0.f, 160.f, 400.f, 220.f);
		B.Cover(4700.f, 0.f, 0.f, 160.f, 520.f, 200.f);
		B.Arch(2350.f, 0.f, 0.f, 0.f, 1.45f);

		// Sector 2: Laser-Gated Smooth Uphill Ramp (no momentum-killing stairs!) -> Upper Rampart
		B.Gate(5820.f, -540.f, 5820.f, 540.f, 0.f, 4650.f, -960.f, 260.f);
		B.Ramp(5900.f, 7700.f, 0.f, 0.f, 460.f, 1050.f);
		B.Arch(6800.f, 0.f, 230.f, 0.f, 1.4f);

		// Sector 3: Upper Rampart Combat Deck (32m x 18m) + High Beam Turret + Prism Pickup
		B.Plat(9400.f, 0.f, 460.f, 3400.f, 1800.f);
		B.Cover(9000.f, -420.f, 460.f, 150.f, 360.f, 200.f);
		B.Cover(9000.f, 420.f, 460.f, 150.f, 360.f, 200.f);
		B.RunWall(11700.f, 650.f, 400.f, 2200.f, 950.f);
		B.Pad(10850.f, -260.f, 460.f, FVector(1450.f, 100.f, 1400.f));

		// Sector 4: Citadel Keep Deck (Z = 760)
		B.Plat(14300.f, 0.f, 760.f, 2800.f, 1600.f);
		B.Arch(13100.f, 0.f, 760.f, 0.f, 1.4f);

		// Enemies (9 base + 2 loop)
		B.Enemy(EEnemyType::Aegis, 3850.f, 320.f, 0.f);
		B.Enemy(EEnemyType::Aegis, 3900.f, -340.f, 0.f);
		B.Enemy(EEnemyType::Rusher, 5150.f, 240.f, 0.f);
		B.Turret(5450.f, -540.f, 0.f, true, 90.f); // high sweeping beam: slide under
		B.Enemy(EEnemyType::Aegis, 9650.f, 140.f, 460.f);
		B.Enemy(EEnemyType::Sentinel, 10300.f, 480.f, 460.f);
		B.Turret(10550.f, -480.f, 460.f, true, 180.f);
		B.Enemy(EEnemyType::Phantasm, 14100.f, 360.f, 760.f);
		B.Enemy(EEnemyType::Sentinel, 14650.f, -320.f, 760.f);
		B.Enemy(EEnemyType::Aegis, 14450.f, 0.f, 760.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Valkyrie, 6800.f, 0.f, 1250.f, 180.f, ECardType::None, true);

		// Cards, Barrels, Crystals, Portal
		B.Card(ECardType::Surge, 220.f, 240.f, 480.f);
		B.Card(ECardType::Surge, 220.f, -240.f, 480.f);
		B.Card(ECardType::Scatter, 2850.f, 760.f, 0.f);
		B.Card(ECardType::Prism, 8350.f, 280.f, 460.f);
		B.Card(ECardType::Kunai, 10600.f, 340.f, 460.f);
		B.Barrel(3850.f, 0.f, 0.f);
		B.Barrel(4150.f, -180.f, 0.f);
		B.Barrel(9850.f, 320.f, 460.f);
		B.Barrel(14300.f, 100.f, 760.f);
		B.BlinkAnchor(12100.f, -150.f, 1180.f);
		B.Portal(15450.f, 0.f, 760.f);

		L.KillZ = -1600.f;
		B.Medals(22.f, 30.f, 40.f);
		B.Skyline(FVector(7800.f, 0.f, 200.f), 505, 1.45f);
		L.Atmosphere = Atmo(FLinearColor(0.03f, 0.032f, 0.048f), FLinearColor(0.8f, 0.86f, 1.f), KineticPalette_Default(), -52.f, 195.f, 5.2f, 0.008f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 06 - VELOCITY // HYPERLOOP (~200m non-stop speedrunner paradise: chutes, 32m wallruns, Blink)
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena06()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("VELOCITY");
		L.Hint = TEXT("NEVER BRAKE    CHAIN DOWNHILL CHUTES > 32M WALLRUNS > BLINK CRYSTALS > VORTEX BARRELS");

		// Sector 1: Elevated Catapult Launch + 22m Turbo Downhill Chute (Z = 820 -> 220)
		B.Spawn(-300.f, 0.f, 820.f, 0.f);
		B.Plat(0.f, 0.f, 820.f, 900.f, 1000.f);
		B.Ramp(450.f, 2450.f, 0.f, 820.f, 220.f, 960.f);
		B.Arch(1450.f, 0.f, 520.f, 0.f, 1.45f);

		// Sector 2: Twin 32m Chasm Wallruns (Left -> Right) over the void
		B.RunWall(4300.f, -540.f, -350.f, 3200.f, 1200.f);
		B.RunWall(7100.f, 540.f, -350.f, 3200.f, 1200.f);
		B.Plat(5800.f, 0.f, 0.f, 1000.f, 750.f);

		// Sector 3: High-Speed Viaduct Bridge + Hazard Bunny-Hop Strips (X = 8800..12400)
		B.Plat(9600.f, 0.f, 180.f, 1800.f, 1200.f);
		B.Bridge(10500.f, 12500.f, 0.f, 180.f, 440.f);
		B.Hazard(11200.f, 0.f, 198.f, 320.f, 420.f);
		B.Hazard(12000.f, 0.f, 198.f, 320.f, 420.f);
		B.Arch(11600.f, 0.f, 180.f, 0.f, 1.35f);

		// Sector 4: Triple Wallrun & Blink Accelerator Climbing to Sunset Finale (Z = 180 -> 700)
		B.RunWall(14100.f, -540.f, -100.f, 2600.f, 1200.f);
		B.RunWall(16400.f, 540.f, 150.f, 2600.f, 1200.f);
		B.Plat(15200.f, 0.f, 360.f, 900.f, 750.f);
		B.Pad(15450.f, 0.f, 360.f, FVector(1500.f, 0.f, 1650.f));

		// Sector 5: Overdrive Finale Sunset Plaza (Z = 700)
		B.Plat(19100.f, 0.f, 700.f, 3000.f, 1900.f);
		B.Arch(17850.f, 0.f, 700.f, 0.f, 1.5f);
		B.Cover(18650.f, 0.f, 700.f, 150.f, 380.f, 180.f);

		// Near-field dramatic sunset towers
		B.Tower(5600.f, -2600.f, 3800.f, 1200.f, 1200.f, 9500.f, 18.f);
		B.Tower(11600.f, 2500.f, 3400.f, 1200.f, 1200.f, 9200.f, -14.f);
		B.Tower(15500.f, -2700.f, 4200.f, 1300.f, 1300.f, 9800.f, 8.f);

		// Enemies (9 base + 2 loop)
		B.Enemy(EEnemyType::Valkyrie, 5800.f, 200.f, 820.f);
		B.Enemy(EEnemyType::Rusher, 9550.f, -260.f, 180.f);
		B.Enemy(EEnemyType::Sentinel, 10050.f, 320.f, 180.f);
		B.Enemy(EEnemyType::Valkyrie, 14800.f, 300.f, 1180.f);
		B.Enemy(EEnemyType::Aegis, 18900.f, -260.f, 700.f);
		B.Enemy(EEnemyType::Sentinel, 19550.f, 420.f, 700.f);
		B.Enemy(EEnemyType::Sentinel, 19550.f, -420.f, 700.f);
		B.Enemy(EEnemyType::Rusher, 19350.f, 120.f, 700.f);
		B.Enemy(EEnemyType::Phantasm, 18800.f, 480.f, 700.f);
		B.Enemy(EEnemyType::Valkyrie, 3800.f, 350.f, 920.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Rusher, 19700.f, 0.f, 700.f, 180.f, ECardType::None, true);

		// Cards, Barrels, Crystals, Portal
		B.Card(ECardType::Kunai, 350.f, 0.f, 820.f);
		B.Card(ECardType::Kunai, 5800.f, 0.f, 0.f);
		B.Card(ECardType::Vortex, 9200.f, 220.f, 180.f);
		B.Card(ECardType::Kunai, 15200.f, -150.f, 360.f);
		B.Card(ECardType::Vortex, 18150.f, 0.f, 700.f);
		B.Barrel(9950.f, 80.f, 180.f);
		B.Barrel(19350.f, -140.f, 700.f);
		B.Barrel(19450.f, 220.f, 700.f);
		B.BlinkAnchor(5800.f, -200.f, 680.f);
		B.BlinkAnchor(14900.f, 0.f, 1050.f);
		B.BlinkAnchor(17200.f, 0.f, 1200.f);
		B.Portal(20350.f, 0.f, 700.f);

		L.KillZ = -1800.f;
		B.Medals(23.f, 31.f, 42.f);
		B.Skyline(FVector(10000.f, 0.f, 300.f), 606, 1.65f);
		L.Atmosphere = Atmo(FLinearColor(0.044f, 0.035f, 0.028f), FLinearColor(1.f, 0.78f, 0.56f), KineticPalette_Default(), -22.f, -58.f, 5.4f, 0.007f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 07 - OVERPASS // APEX GAUNTLET (~190m master course combining every mechanic before THE ARCHITECT)
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena07()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("OVERPASS");
		L.Hint = TEXT("PAD > DIVE > GRAPPLE > WALLRUN SWITCH    MASTER EVERY TOOL BEFORE THE ARCHITECT");

		// Sector 1: Sky-Launch Deck -> High Overpass Deck (Z = 1200)
		B.Spawn(-300.f, 0.f, 0.f, 0.f);
		B.Plat(50.f, 0.f, 0.f, 1050.f, 1050.f);
		B.Pad(420.f, 0.f, 0.f, FVector(950.f, 0.f, 2350.f));

		// High Overpass Deck + Downhill Dive Ramp into the Grapple Gorge (Z = 1200 -> 720)
		B.Plat(2850.f, 0.f, 1200.f, 2400.f, 1500.f);
		B.Cover(2450.f, -350.f, 1200.f, 140.f, 340.f, 180.f);
		B.Ramp(4050.f, 5550.f, 0.f, 1200.f, 720.f, 1000.f);
		B.Arch(4800.f, 0.f, 960.f, 0.f, 1.45f);
		B.Pad(5350.f, -260.f, 780.f, FVector(1500.f, 0.f, 1450.f));

		// Sector 2: 44m Grapple Gorge with Twin Anchors + Flanking Wallrun Fin
		B.Anchor(6850.f, 380.f, 1380.f);
		B.Anchor(8750.f, -320.f, 1480.f);
		B.RunWall(7800.f, -660.f, 650.f, 2600.f, 1100.f);

		// Sector 3: Fortified Relay Deck (Z = 900) + Wallrun Switch + Laser Gate
		B.Plat(11500.f, 0.f, 900.f, 3100.f, 1700.f);
		B.RunWall(11500.f, 820.f, 900.f, 2200.f, 800.f);
		B.Cover(11100.f, -360.f, 900.f, 150.f, 380.f, 190.f);
		B.Gate(12950.f, -540.f, 12950.f, 540.f, 900.f, 11750.f, 740.f, 1180.f);

		// Sector 4: Final Overpass Viaduct (Z = 900 -> 1100) + Dual Turret Gauntlet + Blink Shortcut
		B.Bridge(13050.f, 15650.f, 0.f, 900.f, 440.f);
		B.Arch(14350.f, 0.f, 900.f, 0.f, 1.4f);
		B.Ramp(15650.f, 16650.f, 0.f, 900.f, 1120.f, 720.f);
		B.Plat(17950.f, 0.f, 1120.f, 2600.f, 1600.f);

		// Near-field electric-night megastructures
		B.Tower(7800.f, 2600.f, 4400.f, 1200.f, 1200.f, 10000.f, 10.f);
		B.Tower(14400.f, -2500.f, 4200.f, 1200.f, 1200.f, 9800.f, -16.f);

		// Enemies (10 base + 2 loop)
		B.Enemy(EEnemyType::Aegis, 2850.f, 0.f, 1200.f);
		B.Enemy(EEnemyType::Sentinel, 3350.f, 420.f, 1200.f);
		B.Enemy(EEnemyType::Valkyrie, 7400.f, 450.f, 1850.f);
		B.Enemy(EEnemyType::Valkyrie, 8400.f, -450.f, 1780.f);
		B.Enemy(EEnemyType::Phantasm, 11200.f, -380.f, 900.f);
		B.Enemy(EEnemyType::Aegis, 11900.f, 120.f, 900.f);
		B.Enemy(EEnemyType::Rusher, 11650.f, -150.f, 900.f);
		B.Turret(14950.f, 220.f, 900.f, false, -90.f); // low beam on viaduct
		B.Enemy(EEnemyType::Sentinel, 18250.f, 380.f, 1120.f);
		B.Enemy(EEnemyType::Rusher, 17950.f, -240.f, 1120.f);
		B.Enemy(EEnemyType::Sentinel, 18450.f, -420.f, 1120.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Aegis, 18100.f, 120.f, 1120.f, 180.f, ECardType::None, true);

		// Cards, Barrels, Crystals, Portal
		B.Card(ECardType::Scatter, 200.f, 260.f, 0.f);
		B.Card(ECardType::Tether, 3750.f, -220.f, 1200.f);
		B.Card(ECardType::Tether, 3750.f, 220.f, 1200.f);
		B.Card(ECardType::Surge, 10550.f, -280.f, 900.f);
		B.Card(ECardType::Kunai, 10550.f, 280.f, 900.f);
		B.Card(ECardType::Vortex, 17050.f, 0.f, 1120.f);
		B.Barrel(3150.f, 150.f, 1200.f);
		B.Barrel(11850.f, -80.f, 900.f);
		B.Barrel(18150.f, 80.f, 1120.f);
		B.BlinkAnchor(7800.f, 0.f, 1520.f);
		B.BlinkAnchor(14650.f, 0.f, 1480.f);
		B.Portal(19000.f, 0.f, 1120.f);

		L.KillZ = -1800.f;
		B.Medals(25.f, 34.f, 46.f);
		B.Skyline(FVector(9500.f, 0.f, 900.f), 707, 1.6f);
		L.Atmosphere = Atmo(FLinearColor(0.024f, 0.03f, 0.052f), FLinearColor(0.76f, 0.84f, 1.f), KineticPalette_Default(), -58.f, 18.f, 4.8f, 0.008f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 08 - THE ARCHITECT: final boss (3 phases, see ArchitectBossEnemy) + full perimeter wallrun ring.
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena08()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("THE ARCHITECT");
		L.Hint = TEXT("DEFLECT  >  BLINK  >  STRIKE THE CORE    ONE HIT KILLS YOU");
		L.bBoss = true;
		// Dramatic approach bridge with monumental archway -> square boss platform (3600 x 3600) around the floating core.
		B.Spawn(-2800.f, 0.f, 0.f, 0.f);
		B.Plat(-2800.f, 0.f, 0.f, 800.f, 800.f);
		B.Bridge(-2400.f, -1800.f, 0.f, 0.f, 420.f);
		B.Arch(-2050.f, 0.f, 0.f, 0.f, 1.45f);
		B.Plat(0.f, 0.f, 0.f, 3600.f, 3600.f, 160.f);
		// Low cover against the phase 1 salvos (and safe spots above the phase 3 floor).
		for (int32 c = 0; c < 4; ++c)
		{
			const FVector O = KineticTuning::BossCoverOffsetXY(c);
			const FVector S = KineticTuning::BossCoverSize(c);
			B.Cover(O.X, O.Y, 0.f, S.X, S.Y, S.Z);
		}
		// Full 4-side perimeter wallrun ring so the player can stay in perpetual high-speed orbit around the Boss.
		B.RunWall(0.f, 1790.f, 0.f, 1800.f, 780.f, true);
		B.RunWall(0.f, -1790.f, 0.f, 1800.f, 780.f, true);
		B.RunWall(1790.f, 0.f, 0.f, 1600.f, 780.f, false);
		B.RunWall(-1790.f, -1100.f, 0.f, 900.f, 780.f, false);
		B.RunWall(-1790.f, 1100.f, 0.f, 900.f, 780.f, false);

		B.Enemy(EEnemyType::Architect, 0.f, 0.f, 0.f, 180.f);
		// Blink anchors ring the core: throw, blink up, slash (phase 2).
		B.BlinkAnchor(420.f, 0.f, 780.f);
		B.BlinkAnchor(-420.f, 0.f, 780.f);
		B.BlinkAnchor(0.f, 420.f, 780.f);
		B.BlinkAnchor(0.f, -420.f, 780.f);
		// 4 symmetric perimeter launch pads for constant aerial mobility
		B.Pad(-1300.f, 0.f, 0.f, FVector(900.f, 0.f, 2100.f));
		B.Pad(1250.f, 450.f, 0.f, FVector(-850.f, -300.f, 2100.f));
		B.Pad(0.f, 1300.f, 0.f, FVector(0.f, -900.f, 2100.f));
		B.Pad(0.f, -1300.f, 0.f, FVector(0.f, 900.f, 2100.f));

		B.Card(ECardType::Kunai, -2600.f, 220.f, 0.f);
		B.Card(ECardType::Surge, -2600.f, -220.f, 0.f);
		B.Card(ECardType::Vortex, 1300.f, 1300.f, 0.f); // phase 2 reinforcements
		B.Card(ECardType::Prism, -1300.f, -1300.f, 0.f); // phase 3: invulnerable dash over the hot floor
		B.Portal(1650.f, 0.f, 0.f);
		L.KillZ = -1600.f;
		B.Medals(45.f, 60.f, 90.f);
		B.Skyline(FVector(0.f, 0.f, 800.f), 808, 1.2f);
		L.Atmosphere = Atmo(FLinearColor(0.05f, 0.03f, 0.025f), FLinearColor(1.f, 0.6f, 0.4f), FLinearColor(1.f, 0.3f, 0.1f), -18.f, 170.f, 5.f, 0.009f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 00 - TRAINING: five gated rooms. Enemies / cards are spawned per stage by ATrainingDirector.
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout ArenaTraining()
	{
		using namespace KineticTraining;
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("TRAINING");
		B.Spawn(Spawn1.X, Spawn1.Y, 0.f, 0.f);
		const float W = PlatHalfY * 2.f;
		// Stage 1: start pad, wallrun gap, mid pad, slide-jump gap.
		B.Plat((P1MinX + P1MaxX) * 0.5f, 0.f, 0.f, P1MaxX - P1MinX, W);
		B.RunWall((P1MaxX + Gap1MaxX) * 0.5f, WallrunY, -350.f, Gap1MaxX - P1MaxX + 400.f, 850.f);
		B.Plat((P2MinX + P2MaxX) * 0.5f, 0.f, 0.f, P2MaxX - P2MinX, W);
		// Stages 2 + 3 share the long platform (doors split it).
		B.Plat((P3MinX + P3MaxX) * 0.5f, 0.f, 0.f, P3MaxX - P3MinX, W);
		B.Plat(Sentinel2.X, Sentinel2.Y, Sentinel2.Z, 520.f, 520.f);
		// Stage 3 crystal + far platform (stage 4 continues on it).
		B.BlinkAnchor(Anchor3.X, Anchor3.Y, Anchor3.Z);
		B.Plat((P4MinX + P4MaxX) * 0.5f, 0.f, 0.f, P4MaxX - P4MinX, W);
		B.Plat(Sentinel4.X, Sentinel4.Y, Sentinel4.Z, 420.f, 420.f);
		// Stage 5 launch pad and the portal deck.
		B.Plat((P5MinX + P5MaxX) * 0.5f, 0.f, 0.f, P5MaxX - P5MinX, W);
		B.Pad(Pad5.X, Pad5.Y, Pad5.Z, Pad5Launch);
		B.Plat((P6MinX + P6MaxX) * 0.5f, 0.f, P6TopZ, P6MaxX - P6MinX, 1600.f);
		B.Plat(Sentinel5A.X, Sentinel5A.Y, Sentinel5A.Z, 380.f, 380.f);
		B.Plat(Sentinel5B.X, Sentinel5B.Y, Sentinel5B.Z, 380.f, 380.f);
		B.Portal(Portal.X, Portal.Y, Portal.Z);
		L.KillZ = -1500.f;
		B.Medals(60.f, 90.f, 120.f);
		B.Skyline(FVector(11000.f, 0.f, 0.f), 1);
		L.Atmosphere = Atmo(FLinearColor(0.03f, 0.04f, 0.05f), FLinearColor(1.f, 0.94f, 0.85f), KineticPalette_Default(), -34.f, 30.f, 6.f, 0.006f);
		return L;
	}
}

TArray<FArenaLayout> ArenaLayouts::BuildAll()
{
	TArray<FArenaLayout> All;
	All.Add(Arena01());
	All.Add(Arena02());
	All.Add(Arena03());
	All.Add(Arena04());
	All.Add(Arena05());
	All.Add(Arena06());
	All.Add(Arena07());
	All.Add(Arena08());
	return All;
}

FArenaLayout ArenaLayouts::BuildTraining()
{
	return ArenaTraining();
}
