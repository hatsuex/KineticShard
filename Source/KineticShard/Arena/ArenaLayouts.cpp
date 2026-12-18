#include "Arena/ArenaLayouts.h"
#include "Core/KineticTuning.h"
#include "Arena/TrainingData.h"

// Movement reference (see KineticMovementComponent / KineticCharacter):
//   ground jump ~177cm high, air jump +~150cm, ~950cm horizontal per jump at run speed,
//   Blast Jump ~1220cm high, Air Dash ~450cm burst + 1450cm/s carry, wallrun ~2200cm, jump pads 2000-2400 up.
// Conventions: +X is "forward" through every arena. Platform helpers take the TOP surface height.
// Ground enemies / cards are given on the surface; the arena manager lifts them by their own size.

namespace
{
	struct FArenaBuilder
	{
		FArenaLayout& L;
		explicit FArenaBuilder(FArenaLayout& InL) : L(InL) {}

		void Block(const FVector& Center, const FVector& Size, EBlockType Type, float Yaw = 0.f, bool bTrim = true)
		{
			FArenaBlock B;
			B.Center = Center;
			B.Size = Size;
			B.Type = Type;
			B.Yaw = Yaw;
			B.bEdgeTrim = bTrim;
			L.Blocks.Add(B);
		}

		/** Floating concrete platform with a support pillar sinking into the fog. */
		void Plat(float X, float Y, float TopZ, float SX, float SY, float Thick = 120.f, bool bSupport = true)
		{
			Block(FVector(X, Y, TopZ - Thick * 0.5f), FVector(SX, SY, Thick), EBlockType::Concrete);
			if (bSupport)
			{
				const float W = FMath::Min(SX, SY) * 0.32f;
				const float H = 5200.f;
				Block(FVector(X, Y, TopZ - Thick - H * 0.5f), FVector(W, W, H), EBlockType::Pillar, 0.f, false);
			}
		}

		/** Low cover wall standing on a surface. */
		void Cover(float X, float Y, float BaseZ, float SX, float SY, float H)
		{
			Block(FVector(X, Y, BaseZ + H * 0.5f), FVector(SX, SY, H), EBlockType::Wall);
		}

		/** Wall-runnable panel. bAlongX = panel runs along the X axis. */
		void RunWall(float X, float Y, float BottomZ, float Length, float Height, bool bAlongX = true)
		{
			const FVector Size = bAlongX ? FVector(Length, 60.f, Height) : FVector(60.f, Length, Height);
			Block(FVector(X, Y, BottomZ + Height * 0.5f), Size, EBlockType::Wallrun, 0.f, false);
		}

		void Hazard(float X, float Y, float TopZ, float SX, float SY, float H)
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
		void Gate(float AX, float AY, float BX, float BY, float SurfaceZ, float SX, float SY, float SwitchZ, float Height = 280.f)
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

		/** Background brutalist monoliths far outside the play space (pure atmosphere). */
		void Skyline(const FVector& Center, int32 Seed)
		{
			FRandomStream R(Seed);
			for (int32 i = 0; i < 14; ++i)
			{
				const float Angle = (i / 14.f) * 2.f * PI + R.FRandRange(-0.15f, 0.15f);
				const float Dist = R.FRandRange(9000.f, 15000.f);
				const float W = R.FRandRange(900.f, 2200.f);
				const float D = R.FRandRange(900.f, 2200.f);
				const float H = R.FRandRange(6000.f, 14000.f);
				const FVector P = Center + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, -6000.f + H * 0.5f + R.FRandRange(-1500.f, 1500.f));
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
	// ARENA 01 - WAKE: katana, jumping, first Kunai dash.
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena01()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("WAKE");
		L.Hint = TEXT("LMB SLASH    V THROW  E BLINK    RMB KUNAI = AIR DASH    HIT RED BARRELS");
		B.Spawn(-350.f, 0.f, 0.f, 0.f);
		B.Plat(0.f, 0.f, 0.f, 1200.f, 1000.f);
		B.Plat(1500.f, 0.f, 0.f, 800.f, 800.f);
		B.Plat(3400.f, 0.f, 250.f, 1000.f, 900.f);
		B.Plat(3600.f, -950.f, 650.f, 360.f, 360.f);
		B.Plat(4300.f, 0.f, 250.f, 400.f, 600.f);
		B.Cover(3150.f, 250.f, 250.f, 120.f, 300.f, 180.f);

		B.Enemy(EEnemyType::Rusher, 1700.f, 0.f, 0.f);
		B.Enemy(EEnemyType::Sentinel, 3750.f, 250.f, 250.f);
		B.Enemy(EEnemyType::Sentinel, 3600.f, -950.f, 650.f, 135.f);
		B.Enemy(EEnemyType::Rusher, 3500.f, -250.f, 250.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Valkyrie, 2500.f, 600.f, 900.f, 180.f, ECardType::None, true);

		B.Card(ECardType::Kunai, 1800.f, -250.f, 0.f);
		B.Card(ECardType::Kunai, 3000.f, -150.f, 250.f);
		B.Portal(4350.f, 0.f, 250.f);
		B.Barrel(3650.f, -60.f, 250.f);
		B.Pad(1350.f, 250.f, 0.f, FVector(1050.f, -150.f, 1500.f));
		B.BlinkAnchor(2450.f, -300.f, 650.f);
		L.KillZ = -1400.f;
		B.Medals(9.f, 12.f, 17.f);
		B.Skyline(FVector(2000.f, 0.f, 0.f), 101);
		L.Atmosphere = Atmo(FLinearColor(0.035f, 0.04f, 0.05f), FLinearColor(1.f, 0.92f, 0.82f), KineticPalette_Default(), -32.f, 40.f, 6.f, 0.010f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 02 - CORRIDOR: wallrun corridor + Sentinel deflect practice.
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena02()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("CORRIDOR");
		L.Hint = TEXT("CYAN WALLS = WALLRUN    SLASH SHOTS TO DEFLECT    HIT THE SWITCH TO DROP THE LASER");
		B.Spawn(-250.f, 0.f, 0.f, 0.f);
		B.Plat(0.f, 0.f, 0.f, 800.f, 800.f);
		B.RunWall(1550.f, 270.f, -300.f, 2200.f, 900.f);
		B.RunWall(1550.f, -270.f, -300.f, 2200.f, 900.f);
		B.Plat(1550.f, 0.f, -150.f, 400.f, 300.f, 80.f, false);
		B.Plat(3100.f, 0.f, 100.f, 900.f, 900.f);
		B.RunWall(4600.f, 450.f, -300.f, 1800.f, 1000.f);
		B.Plat(6000.f, 200.f, 200.f, 900.f, 900.f);
		B.Cover(3000.f, -200.f, 100.f, 120.f, 260.f, 160.f);

		B.Enemy(EEnemyType::Sentinel, 3400.f, 250.f, 100.f);
		B.Enemy(EEnemyType::Rusher, 3300.f, -250.f, 100.f);
		B.Enemy(EEnemyType::Valkyrie, 4600.f, 0.f, 700.f);
		B.Enemy(EEnemyType::Sentinel, 6200.f, -150.f, 200.f);
		B.Enemy(EEnemyType::Sentinel, 6250.f, 450.f, 200.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Valkyrie, 1550.f, 0.f, 900.f, 180.f, ECardType::None, true);

		B.Card(ECardType::Kunai, 250.f, 0.f, 0.f);
		B.Card(ECardType::Kunai, 2850.f, 250.f, 100.f);
		B.Portal(6300.f, 200.f, 200.f);
		B.Enemy(EEnemyType::Phantasm, 6000.f, 500.f, 200.f);
		B.Gate(3570.f, -450.f, 3570.f, 450.f, 100.f, 2800.f, -360.f, 100.f);
		B.Barrel(6100.f, 180.f, 200.f);
		B.BlinkAnchor(5250.f, 150.f, 850.f);
		L.KillZ = -1500.f;
		B.Medals(12.f, 16.f, 22.f);
		B.Skyline(FVector(3000.f, 0.f, 0.f), 202);
		L.Atmosphere = Atmo(FLinearColor(0.02f, 0.035f, 0.045f), FLinearColor(0.85f, 0.92f, 1.f), KineticPalette_Default(), -48.f, -30.f, 5.f, 0.012f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 03 - SPIRE: vertical tower, Blast Jump + Valkyrie drones.
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena03()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("SPIRE");
		L.Hint = TEXT("SCATTER = BLAST JUMP    THROW INTO CYAN CRYSTALS, E TO BLINK UP");
		B.Spawn(-300.f, 0.f, 0.f, 0.f);
		B.Plat(0.f, 0.f, 0.f, 1000.f, 1000.f);
		B.Plat(1000.f, 0.f, 900.f, 700.f, 700.f);
		B.Plat(1900.f, 700.f, 1900.f, 700.f, 700.f);
		B.Plat(2700.f, 0.f, 2700.f, 900.f, 900.f);
		// Central spine of the tower
		B.Block(FVector(1700.f, 0.f, 600.f), FVector(500.f, 500.f, 4400.f), EBlockType::Wall, 0.f, false);

		B.Enemy(EEnemyType::Valkyrie, 1100.f, -550.f, 1500.f);
		B.Enemy(EEnemyType::Sentinel, 2100.f, 900.f, 1900.f, -135.f);
		B.Enemy(EEnemyType::Valkyrie, 2700.f, 650.f, 3200.f);
		B.Enemy(EEnemyType::Valkyrie, 3300.f, -350.f, 3100.f);
		B.Enemy(EEnemyType::Sentinel, 3000.f, -300.f, 2700.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Valkyrie, 400.f, 600.f, 1300.f, 180.f, ECardType::None, true);

		B.Card(ECardType::Scatter, 250.f, 0.f, 0.f);
		B.Card(ECardType::Scatter, 1100.f, 200.f, 900.f);
		B.Card(ECardType::Kunai, 2450.f, -200.f, 2700.f);
		B.Pad(1750.f, 550.f, 1900.f, FVector(350.f, -350.f, 2300.f));
		B.Portal(3000.f, 150.f, 2700.f);
		B.Enemy(EEnemyType::Phantasm, 2900.f, 320.f, 2700.f);
		B.Barrel(2950.f, -200.f, 2700.f);
		B.BlinkAnchor(2350.f, -450.f, 2350.f);
		B.BlinkAnchor(600.f, -500.f, 1100.f);
		L.KillZ = -1300.f;
		B.Medals(13.f, 18.f, 25.f);
		B.Skyline(FVector(1500.f, 0.f, 1000.f), 303);
		L.Atmosphere = Atmo(FLinearColor(0.05f, 0.035f, 0.03f), FLinearColor(1.f, 0.78f, 0.55f), KineticPalette_Default(), -32.f, 120.f, 6.f, 0.009f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 04 - CHASM: wide gaps crossed with a grapple anchor chain.
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena04()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("CHASM");
		L.Hint = TEXT("TETHER = GRAPPLE ZIP TO GREEN ANCHORS    JUMP OVER LOW TURRET BEAMS");
		B.Spawn(-250.f, 0.f, 0.f, 0.f);
		B.Plat(0.f, 0.f, 0.f, 900.f, 900.f);
		B.Plat(4400.f, 0.f, 0.f, 1200.f, 1200.f);
		B.Plat(5700.f, 0.f, 300.f, 600.f, 600.f);
		B.Cover(4300.f, 300.f, 0.f, 140.f, 300.f, 170.f);

		B.Anchor(1400.f, 0.f, 450.f);
		B.Anchor(2700.f, 250.f, 650.f);
		B.Card(ECardType::Tether, 150.f, 200.f, 0.f);
		B.Card(ECardType::Tether, 150.f, -200.f, 0.f);
		B.Card(ECardType::Tether, 1680.f, 0.f, 450.f, 200.f);
		B.Card(ECardType::Kunai, 3950.f, -300.f, 0.f);

		B.Enemy(EEnemyType::Valkyrie, 2800.f, -550.f, 950.f);
		B.Enemy(EEnemyType::Sentinel, 4750.f, 400.f, 0.f);
		B.Enemy(EEnemyType::Sentinel, 4750.f, -400.f, 0.f);
		B.Enemy(EEnemyType::Rusher, 4600.f, 0.f, 0.f);
		B.Enemy(EEnemyType::Rusher, 4800.f, 150.f, 0.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Valkyrie, 1400.f, 500.f, 900.f, 180.f, ECardType::None, true);

		B.Portal(5800.f, 0.f, 300.f);
		B.Turret(4900.f, -420.f, 0.f, false, 90.f);
		B.Barrel(4680.f, 0.f, 0.f);
		B.BlinkAnchor(2050.f, -250.f, 700.f);
		B.BlinkAnchor(3500.f, 200.f, 600.f);
		L.KillZ = -1500.f;
		B.Medals(11.f, 15.f, 21.f);
		B.Skyline(FVector(2800.f, 0.f, 0.f), 404);
		L.Atmosphere = Atmo(FLinearColor(0.025f, 0.045f, 0.04f), FLinearColor(0.9f, 1.f, 0.95f), KineticPalette_Default(), -40.f, 70.f, 5.f, 0.013f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 05 - BASTION: Aegis shield rooms, Meteor Slam synergy.
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena05()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("BASTION");
		L.Hint = TEXT("SHIELDS BLOCK THE FRONT    BARRELS BREAK THEM    SLIDE UNDER HIGH BEAMS");
		B.Spawn(-250.f, 0.f, 0.f, 0.f);
		B.Plat(0.f, 0.f, 0.f, 900.f, 900.f);
		B.Plat(2200.f, 0.f, 0.f, 1800.f, 1600.f);
		B.Cover(1900.f, 550.f, 0.f, 160.f, 360.f, 260.f);
		B.Cover(1900.f, -550.f, 0.f, 160.f, 360.f, 260.f);
		B.Cover(2700.f, 0.f, 0.f, 140.f, 500.f, 200.f);
		// Stairs up to the rampart
		B.Plat(3250.f, 0.f, 130.f, 300.f, 600.f, 130.f, false);
		B.Plat(3500.f, 0.f, 260.f, 300.f, 600.f, 260.f, false);
		B.Plat(4300.f, 0.f, 400.f, 1300.f, 1000.f);
		B.Cover(4200.f, -350.f, 400.f, 120.f, 260.f, 200.f);

		B.Enemy(EEnemyType::Aegis, 2300.f, 250.f, 0.f);
		B.Enemy(EEnemyType::Aegis, 2350.f, -300.f, 0.f);
		B.Enemy(EEnemyType::Aegis, 4100.f, 100.f, 400.f);
		B.Enemy(EEnemyType::Sentinel, 4700.f, 350.f, 400.f);
		B.Enemy(EEnemyType::Rusher, 4600.f, -300.f, 400.f);
		B.Enemy(EEnemyType::Aegis, 4500.f, 0.f, 400.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Valkyrie, 2200.f, 0.f, 900.f, 180.f, ECardType::None, true);

		B.Card(ECardType::Surge, 200.f, 200.f, 0.f);
		B.Card(ECardType::Surge, 200.f, -200.f, 0.f);
		B.Card(ECardType::Scatter, 1500.f, 650.f, 0.f);
		B.Card(ECardType::Prism, 3700.f, 300.f, 400.f); // PRISM beam cuts through shields
		B.Pad(350.f, 0.f, 0.f, FVector(500.f, 0.f, 2000.f));
		B.Portal(4800.f, -50.f, 400.f);
		B.Turret(4850.f, -380.f, 400.f, true, 180.f);
		B.Barrel(2250.f, 0.f, 0.f);
		B.Barrel(4400.f, 280.f, 400.f);
		B.Gate(3090.f, -320.f, 3090.f, 320.f, 0.f, 2550.f, 620.f, 0.f);
		L.KillZ = -1300.f;
		B.Medals(14.f, 19.f, 26.f);
		B.Skyline(FVector(2500.f, 0.f, 0.f), 505);
		L.Atmosphere = Atmo(FLinearColor(0.03f, 0.03f, 0.045f), FLinearColor(0.8f, 0.85f, 1.f), KineticPalette_Default(), -55.f, 200.f, 5.f, 0.011f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 06 - VELOCITY: wallrun -> dash -> wallrun chain over the void.
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena06()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("VELOCITY");
		L.Hint = TEXT("CHAIN WALLRUN > DASH > WALLRUN    NEVER STOP MOVING");
		B.Spawn(-250.f, 0.f, 0.f, 0.f);
		B.Plat(0.f, 0.f, 0.f, 800.f, 800.f);
		B.RunWall(1600.f, -450.f, -600.f, 2200.f, 1100.f);
		B.Plat(3200.f, -100.f, 200.f, 800.f, 700.f);
		B.RunWall(4350.f, 500.f, -200.f, 1300.f, 1100.f);
		B.Plat(5400.f, 0.f, 600.f, 1000.f, 900.f);
		B.Cover(5300.f, 0.f, 600.f, 120.f, 300.f, 180.f);

		B.Enemy(EEnemyType::Sentinel, 3450.f, 100.f, 200.f);
		B.Enemy(EEnemyType::Rusher, 3300.f, -300.f, 200.f);
		B.Enemy(EEnemyType::Valkyrie, 4300.f, -100.f, 1000.f);
		B.Enemy(EEnemyType::Sentinel, 5700.f, 300.f, 600.f);
		B.Enemy(EEnemyType::Sentinel, 5700.f, -300.f, 600.f);
		B.Enemy(EEnemyType::Valkyrie, 1600.f, 200.f, 700.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Rusher, 5500.f, 0.f, 600.f, 180.f, ECardType::None, true);

		B.Card(ECardType::Kunai, 250.f, 0.f, 0.f);
		B.Card(ECardType::Kunai, 2950.f, -250.f, 200.f);
		B.Card(ECardType::Vortex, 3100.f, 150.f, 200.f); // VORTEX the cluster into the barrel
		B.Portal(5800.f, 0.f, 600.f);
		B.Enemy(EEnemyType::Phantasm, 5100.f, 300.f, 600.f);
		B.Barrel(5650.f, 0.f, 600.f);
		B.BlinkAnchor(2400.f, 150.f, 600.f);
		B.BlinkAnchor(4900.f, 250.f, 1000.f);
		L.KillZ = -1500.f;
		B.Medals(12.f, 16.f, 23.f);
		B.Skyline(FVector(2700.f, 0.f, 0.f), 606);
		L.Atmosphere = Atmo(FLinearColor(0.04f, 0.036f, 0.03f), FLinearColor(1.f, 0.8f, 0.62f), KineticPalette_Default(), -26.f, -60.f, 5.f, 0.010f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 07 - OVERPASS: pad launch, grapple, drone crossfire.
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena07()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("OVERPASS");
		L.Hint = TEXT("PAD > ZIP > SLAM    READ THE TELEGRAPHS");
		B.Spawn(-300.f, 0.f, 0.f, 0.f);
		B.Plat(0.f, 0.f, 0.f, 900.f, 900.f);
		B.Plat(1600.f, 0.f, 1200.f, 800.f, 800.f);
		B.Plat(4200.f, 0.f, 900.f, 900.f, 900.f);
		B.Plat(5150.f, 0.f, 900.f, 1000.f, 260.f, 80.f, false);
		B.Plat(6000.f, 0.f, 900.f, 700.f, 700.f);

		B.Pad(300.f, 0.f, 0.f, FVector(300.f, 0.f, 2300.f));
		B.Anchor(2900.f, 400.f, 1700.f);

		B.Enemy(EEnemyType::Aegis, 1750.f, 0.f, 1200.f);
		B.Enemy(EEnemyType::Sentinel, 1850.f, 280.f, 1200.f);
		B.Enemy(EEnemyType::Valkyrie, 4200.f, 550.f, 1700.f);
		B.Enemy(EEnemyType::Valkyrie, 4300.f, -550.f, 1650.f);
		B.Enemy(EEnemyType::Rusher, 4400.f, 0.f, 900.f);
		B.Enemy(EEnemyType::Sentinel, 6200.f, 200.f, 900.f, 180.f, ECardType::None, true);
		B.Enemy(EEnemyType::Aegis, 4500.f, 200.f, 900.f, 180.f, ECardType::None, true);

		B.Card(ECardType::Scatter, 150.f, 250.f, 0.f);
		B.Card(ECardType::Tether, 1350.f, -200.f, 1200.f);
		B.Card(ECardType::Kunai, 3900.f, 250.f, 900.f);
		B.Card(ECardType::Surge, 3900.f, -250.f, 900.f);
		B.Portal(6150.f, 0.f, 900.f);
		B.Turret(6100.f, 250.f, 900.f, false, -90.f);
		B.Enemy(EEnemyType::Phantasm, 4000.f, -300.f, 900.f);
		B.Pad(1950.f, -250.f, 1200.f, FVector(1400.f, 0.f, 1300.f));
		B.Gate(5150.f, -200.f, 5150.f, 200.f, 900.f, 4350.f, -360.f, 900.f);
		B.Barrel(4450.f, 150.f, 900.f);
		B.BlinkAnchor(3000.f, -200.f, 1500.f);
		L.KillZ = -1300.f;
		B.Medals(15.f, 20.f, 28.f);
		B.Skyline(FVector(3000.f, 0.f, 800.f), 707);
		L.Atmosphere = Atmo(FLinearColor(0.025f, 0.03f, 0.05f), FLinearColor(0.75f, 0.82f, 1.f), KineticPalette_Default(), -62.f, 15.f, 4.5f, 0.012f);
		return L;
	}

	// -----------------------------------------------------------------------------------------------------
	// ARENA 08 - THE ARCHITECT: final boss (3 phases, see ArchitectBossEnemy).
	// -----------------------------------------------------------------------------------------------------
	FArenaLayout Arena08()
	{
		FArenaLayout L;
		FArenaBuilder B(L);
		L.Name = TEXT("THE ARCHITECT");
		L.Hint = TEXT("DEFLECT  >  BLINK  >  STRIKE THE CORE    ONE HIT KILLS YOU");
		L.bBoss = true;
		// Approach bridge -> square boss platform (3600 x 3600) around the floating core.
		B.Spawn(-2600.f, 0.f, 0.f, 0.f);
		B.Plat(-2600.f, 0.f, 0.f, 700.f, 700.f);
		B.Plat(-2050.f, 0.f, 0.f, 500.f, 360.f, 80.f, false);
		B.Plat(0.f, 0.f, 0.f, 3600.f, 3600.f, 160.f);
		// Low cover against the phase 1 salvos (and safe spots above the phase 3 floor).
		for (int32 c = 0; c < 4; ++c)
		{
			const FVector O = KineticTuning::BossCoverOffsetXY(c);
			const FVector S = KineticTuning::BossCoverSize(c);
			B.Cover(O.X, O.Y, 0.f, S.X, S.Y, S.Z);
		}
		// Corner pillars to wallrun / perch on.
		B.RunWall(-1500.f, 1790.f, 0.f, 600.f, 700.f);
		B.RunWall(1500.f, -1790.f, 0.f, 600.f, 700.f);

		B.Enemy(EEnemyType::Architect, 0.f, 0.f, 0.f, 180.f);
		// Blink anchors ring the core: throw, blink up, slash (phase 2).
		B.BlinkAnchor(420.f, 0.f, 780.f);
		B.BlinkAnchor(-420.f, 0.f, 780.f);
		B.BlinkAnchor(0.f, 420.f, 780.f);
		B.BlinkAnchor(0.f, -420.f, 780.f);
		B.Pad(-1300.f, 0.f, 0.f, FVector(900.f, 0.f, 2100.f));
		B.Pad(1250.f, 450.f, 0.f, FVector(-850.f, -300.f, 2100.f));

		B.Card(ECardType::Kunai, -2450.f, 200.f, 0.f);
		B.Card(ECardType::Surge, -2450.f, -200.f, 0.f);
		B.Card(ECardType::Vortex, 1300.f, 1300.f, 0.f); // phase 2 reinforcements
		B.Card(ECardType::Prism, -1300.f, -1300.f, 0.f); // phase 3: invulnerable dash over the hot floor
		B.Portal(1650.f, 0.f, 0.f);
		L.KillZ = -1600.f;
		B.Medals(45.f, 60.f, 90.f);
		B.Skyline(FVector(0.f, 0.f, 800.f), 808);
		L.Atmosphere = Atmo(FLinearColor(0.05f, 0.03f, 0.025f), FLinearColor(1.f, 0.6f, 0.4f), FLinearColor(1.f, 0.3f, 0.1f), -18.f, 170.f, 5.f, 0.010f);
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
