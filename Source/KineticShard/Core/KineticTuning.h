// Kinetic Shard - ONE place for the tunable values of the newer mechanics (sensitivity, katana throw,
// blink-strike, sensory boost, mantle, perfect deflect). Edit here and rebuild.
#pragma once

#include "CoreMinimal.h"

namespace KineticTuning
{
	// --- Mouse sensitivity ---------------------------------------------------------------------------------
	/** Multiplier range shown on the pause-menu slider. */
	constexpr float SensitivityMin = 0.1f;
	constexpr float SensitivityMax = 10.f;
	constexpr float SensitivityDefault = 2.f;
	/** Degrees of rotation per raw mouse count at multiplier 1.0 (2.0 -> 0.28 deg/count, 2.8x the old feel). */
	constexpr float SensitivityBaseDegPerCount = 0.14f;

	/** Slider 0..1 -> multiplier, logarithmic: fine control at the low end, fast turning at the top. */
	inline float SliderToSensitivity(float Slider)
	{
		Slider = FMath::Clamp(Slider, 0.f, 1.f);
		return SensitivityMin * FMath::Pow(SensitivityMax / SensitivityMin, Slider);
	}
	inline float SensitivityToSlider(float Mult)
	{
		Mult = FMath::Clamp(Mult, SensitivityMin, SensitivityMax);
		return FMath::Loge(Mult / SensitivityMin) / FMath::Loge(SensitivityMax / SensitivityMin);
	}

	// --- Katana throw / recall / blink ---------------------------------------------------------------------
	constexpr float ThrowSpeed = 5200.f;          // cm/s outbound
	constexpr float ThrowMaxDistance = 3000.f;    // auto-recall after this far without hitting anything (no endless sniping)
	constexpr float ThrowCooldownTime = 2.0f;     // after a recall / missed throw returns (not after a blink; slash / deflect kill resets it)
	constexpr float AbilityHeldSize = 7.2f;       // left-hand ability object bounding radius (cm, camera space)
	constexpr float AbilityHoverHeight = 9.5f;     // Prism / Vortex float above the visible left palm
	constexpr float AbilityHoverScale = 0.80f;     // slightly tighter scale for hovering orbs so speedometer stays clear
	constexpr float AbilitySpinDegPerSec = 70.f;
	constexpr float AbilityKickDistance = 9.f;     // forward thrust of the object on F / RMB
	constexpr float AbilityGripYaw = -80.f;        // Blender -Y -> UE +Y: rotate -80 deg so muzzle / blade aims forward & slightly inward
	constexpr float ThrowHitWidth = 110.f;        // kill radius around the blade path
	constexpr float ThrowSpinDegPerSec = 1800.f;
	constexpr float RecallSpeed = 6200.f;         // cm/s return (accelerates up to x1.4)
	constexpr float RecallCatchDistance = 140.f;
	constexpr float BlinkSurfaceOffset = 70.f;    // pushed out of the surface along its normal
	constexpr float BlinkMaxDistance = 6000.f;
	constexpr float BlinkExitSpeed = 900.f;       // keeps a little momentum toward the blink direction
	constexpr float BlinkInvulnerability = 0.25f;
	constexpr float UnarmedSpeedMultiplier = 1.18f;
	constexpr int32 BlinkCharges = 1;
	constexpr float BlinkCooldown = 4.f;          // seconds per charge; any kill refills instantly

	// --- View settings (pause menu) ------------------------------------------------------------------------
	constexpr float FOVMin = 80.f;
	constexpr float FOVMax = 115.f;
	constexpr float FOVDefault = 90.f;
	constexpr float FOVSpeedBonus = 18.f;         // extra FOV at full speed on top of the base FOV

	// --- Sensory boost (air slow-mo) -----------------------------------------------------------------------
	constexpr float SensoryTimeScale = 0.25f;
	constexpr float SensoryMaxEnergy = 1.5f;      // real seconds of boost
	constexpr float SensoryGroundRefillPerSec = 3.f;
	constexpr float SensoryKillRefill = 0.75f;
	constexpr float SensoryMinEnergyToStart = 0.15f;
	constexpr float SensoryAirStrafeAccel = 5200.f; // cm/s^2 applied in real time while boosting
	constexpr float SensoryMaxStrafeSpeed = 1600.f;

	// --- Movement flow -------------------------------------------------------------------------------------
	constexpr float SlideJumpBoost = 240.f;       // extra forward push on slide-jump (horizontal speed kept)
	constexpr float MantleMinHeight = 35.f;       // ledge height above feet that triggers a mantle
	constexpr float MantleMaxHeight = 165.f;
	constexpr float MantleReach = 70.f;           // how far in front of the capsule a ledge is looked for
	constexpr float MantleMinForwardSpeed = 150.f;
	constexpr float MantleCooldown = 0.35f;

	// --- Perfect deflect -----------------------------------------------------------------------------------
	constexpr float PerfectDeflectWindow = 0.15f; // shot would have hit within this many seconds
	constexpr float PerfectDeflectSpeedMultiplier = 2.6f;
	constexpr float PerfectHitstopDuration = 0.09f;
	constexpr float PerfectHitstopScale = 0.02f;

	// --- Audio -----------------------------------------------------------------------------------------------
	constexpr float AudioFalloffStart = 400.f;    // full volume inside this radius
	constexpr float AudioFalloffDistance = 6000.f;
	constexpr float MusicCrossfade = 1.2f;

	// --- Flow / style / ghost -------------------------------------------------------------------------------
	constexpr float FlowWindow = 3.5f;            // seconds between kills to keep the chain
	constexpr int32 FlowMaxLevel = 4;
	constexpr float FlowSpeedPerLevel = 0.05f;    // +5% move speed per level (max +20%)
	constexpr float StyleTagLifetime = 1.6f;
	constexpr int32 StyleTagMax = 5;
	constexpr int32 StylePoints = 150;            // run score per style tag (x flow level)
	constexpr float GhostSampleInterval = 0.05f;
	constexpr float GhostMaxSeconds = 300.f;      // longer runs stop recording (save size guard)
	constexpr float GhostOpacity = 0.2f;

	// --- Environment: energy barrels ------------------------------------------------------------------------
	constexpr float BarrelRadius = 520.f;          // enemies inside are shattered
	constexpr float BarrelChainDelay = 0.12f;      // delay before a neighbouring barrel goes off (readable chain)
	constexpr float BarrelPlayerLaunch = 1500.f;   // a nearby player is blasted away (rocket-jump), never killed
	constexpr float BarrelMultiKillWindow = 0.6f;  // kills from one chain inside this window count together
	constexpr float BarrelArmTime = 0.6f;          // barrels can't detonate right after spawning

	// --- Environment: jump ramps ----------------------------------------------------------------------------
	constexpr int32 JumpPadArcDots = 9;            // trajectory preview dots above each pad
	constexpr float JumpPadArcSeconds = 0.9f;      // flight time the preview covers

	// --- Environment: laser gates ---------------------------------------------------------------------------
	constexpr float LaserGateThickness = 45.f;     // lethal half width around each beam
	constexpr int32 LaserGateBeams = 4;            // stacked beams per gate
	constexpr float LaserGateShutdownFade = 0.35f;
	constexpr float SwitchStrikeRadius = 75.f;

	// --- Environment: blink anchors -------------------------------------------------------------------------
	constexpr float AnchorMagnetRadius = 190.f;    // thrown katana passing this close snaps into the crystal
	constexpr float AnchorSureStickRadius = 150.f;  // a throw line passing this close to a crystal always sticks (enemy behind or not)
	constexpr float AnchorAimHighlightRadius = 190.f; // crystal glows when the crosshair ray passes this close (katana in hand)
	constexpr float AnchorAimGlowStrength = 30.f;
	constexpr float ThrowSweepRadius = 22.f;        // thrown katana sphere sweep radius (anti-tunnelling)
	constexpr float AnchorBlinkUpSpeed = 1150.f;   // vertical pop after blinking to an anchor
	constexpr bool AnchorBlinkIsFree = true;       // blinking to an anchor does not spend the charge

	// --- Enemy: Phantasm (agile blinker) --------------------------------------------------------------------
	constexpr float PhantasmTriggerRange = 650.f;  // player closer than this -> sidestep blink
	constexpr float PhantasmBlinkDistance = 520.f;
	constexpr float PhantasmBlinkCooldown = 2.2f;
	constexpr int32 PhantasmMaxBlinks = 2;         // blinks before it has to recharge (exposed window)
	constexpr float PhantasmRechargeTime = 3.5f;
	constexpr float PhantasmShotDelay = 0.45f;     // counter-shot after each blink (deflectable)
	constexpr float PhantasmShotSpeed = 2600.f;

	// --- Enemy: Laser Turret ---------------------------------------------------------------------------------
	constexpr float TurretSweepDegPerSec = 62.f;
	constexpr float TurretBeamLength = 2600.f;
	constexpr float TurretLowBeamHeight = 45.f;    // above the turret's floor: jump over it
	constexpr float TurretHighBeamHeight = 125.f;  // slide under it
	constexpr float TurretBeamHalfThickness = 10.f;
	constexpr float TurretWarmup = 1.5f;           // beam is harmless right after spawning
	constexpr float PlayerSlideHeight = 70.f;      // player hit-box height while sliding (vs. beams)

	// --- Boss: THE ARCHITECT ----------------------------------------------------------------------------------
	constexpr int32 BossHitsPerPhase = 3;          // core hits per health segment (3 segments)
	constexpr float BossCoreHeight = 950.f;        // core height above the arena floor
	constexpr float BossHitRadiusBonus = 140.f;    // core + armour is bigger than a normal enemy
	constexpr float BossExposedHitBonus = 110.f;   // extra hit radius while the phase-1 core is exposed (throw + slash both land)
	constexpr float BossCoreGlowIdle = 4.f;        // core emissive (was 10 / 30 / +80 flash: blinding bloom)
	constexpr float BossCoreGlowExposed = 7.f;
	constexpr float BossCoreGlowFlash = 10.f;
	constexpr float BossCoreGlowTransition = 8.f;
	constexpr int32 BossFirstWaveCount = 3;        // phase 2 first reinforcement wave (was 4 + boss = 5 hostiles)
	constexpr int32 BossWaveCount = 4;
	constexpr float BossInstructionTime = 2.5f;     // big boss phase instruction band: seconds on screen
	constexpr float BossGuideBandY = 0.25f;         // ... its height on screen (fraction of H, under the boss bar)
	constexpr int32 BossGuideFontSize = 24;
	constexpr float TrainingExitDelay = 3.5f;      // "TRAINING COMPLETE" banner before returning to the menu    // big centre "what to do" text after every phase change
	constexpr float DeathFreezeTime = 0.65f;       // real seconds between a death and the respawn (R skips)
	constexpr float DeathFreezeTimeScale = 0.08f;  // world time scale during the death freeze
	constexpr float ThreatArrowShotRange = 3500.f;   // off-screen arrow for hostile shots closer than this
	constexpr float ThreatArrowEnemyRange = 4500.f;  // ... and for enemies winding up an attack
	constexpr int32 ThreatArrowMax = 6;
	constexpr int32 BossArmorPlates = 4;
	constexpr float BossExposedTime = 9.0f;        // phase 1: core open after the plates break (playtest: 6s was too short)
	constexpr float BossSalvoInterval = 2.6f;      // phase 1: aimed salvo every N seconds
	constexpr int32 BossSalvoCount = 4;
	constexpr float BossSalvoSpacing = 0.16f;
	constexpr float BossShotSpeed = 2300.f;
	constexpr float BossLaserSweepDegPerSec = 38.f;// phase 2 rotating floor lasers
	constexpr float BossLaserHeight = 55.f;
	constexpr float BossLaserHaloWidth = 0.3f;      // phase 2 beam halo (cube scale, was 0.1: 3x thicker)
	constexpr float BossLaserCoreWidth = 0.1f;      // white-yellow inner core
	const FLinearColor BossLaserHaloColor(1.f, 0.16f, 0.02f);
	const FLinearColor BossLaserCoreColor(1.f, 0.95f, 0.6f);
	constexpr float BossLaserHaloStrength = 2.6f;   // lower = more saturated red/orange (bloom whitens strong glows)
	constexpr float BossLaserCoreStrength = 9.f;
	constexpr float BossLaserSparkInterval = 0.06f; // floor sparks along each beam
	constexpr float BossFloorBlinkTime = 0.6f;      // phase 3: last N seconds of the yellow warning blink fast + cue
	constexpr float BossFloorBlinkRate = 14.f;
	constexpr float BossFloorHazardHeight = 38.f;     // phase 3: red floor only kills with the feet within this of the arena floor
	constexpr float BossCoverOffset = 1050.f;        // the 4 cover blocks of the boss arena (also the phase 3 SAFE spots)
	constexpr float BossCoverLong = 360.f;
	constexpr float BossCoverShort = 120.f;
	constexpr float BossCoverHeight = 190.f;
	/** Cover block c (0..3) centre offset from the arena centre, and its size (X, Y, height). */
	inline FVector BossCoverOffsetXY(int32 c) { return FVector((c & 2) ? BossCoverOffset : -BossCoverOffset, (c & 1) ? BossCoverOffset : -BossCoverOffset, 0.f); }
	inline FVector BossCoverSize(int32 c) { return (c & 2) ? FVector(BossCoverShort, BossCoverLong, BossCoverHeight) : FVector(BossCoverLong, BossCoverShort, BossCoverHeight); }
	const FLinearColor BossSafeColor(0.2f, 1.f, 0.7f);
	constexpr float BossSafeGlowStrength = 9.f;
	constexpr float BossWaveInterval = 12.f;       // phase 2 Rusher / Valkyrie reinforcements
	constexpr float BossOrbInterval = 0.55f;       // phase 3 rapid energy orbs
	constexpr float BossOrbSpeed = 3000.f;
	constexpr float BossFloorWarnTime = 1.2f;      // phase 3 hazardous floor: telegraph, then lethal
	constexpr float BossFloorActiveTime = 2.2f;
	constexpr float BossPhaseHitstop = 0.25f;
	constexpr float BossPhaseTrauma = 0.85f;

	// --- Soul Card: PRISM -------------------------------------------------------------------------------------
	constexpr float PrismRange = 6500.f;           // total beam length across all bounces
	constexpr int32 PrismBounces = 2;              // wall reflections
	constexpr float PrismWidth = 70.f;
	constexpr float PrismDashSpeed = 3400.f;       // sacrifice: invulnerable super-dash
	constexpr float PrismDashDuration = 0.32f;
	constexpr float PrismDashInvulnerability = 0.8f;

	// --- Soul Card: VORTEX ------------------------------------------------------------------------------------
	constexpr float VortexRange = 3200.f;          // how far the gravity well can be placed
	constexpr float VortexPullRadius = 950.f;
	constexpr float VortexPullTime = 0.7f;         // pull phase, then implosion
	constexpr float VortexKillRadius = 320.f;
	constexpr float VortexShockRadius = 520.f;     // sacrifice: 360 shockwave
	constexpr float VortexRedirectSpeed = 1.8f;    // sacrifice: airborne hostile shots are flung back at enemies

	// --- Upgrades (Phase 6 additions) -------------------------------------------------------------------------
	constexpr float UpVelocityThrowSpeed = 1.35f;
	constexpr float UpVelocityThrowWidth = 1.4f;
	constexpr float UpBlinkMomentumExit = 1.8f;    // blink exit speed multiplier
	constexpr float UpPerfectTimingWindow = 1.6f;
	constexpr float UpDeepFocusCapacity = 1.5f;    // sensory energy + refill speed
	constexpr float UpFlowStateBonus = 2.0f;       // extra seconds on the flow window
	constexpr float UpVolatileRadius = 1.4f;
	constexpr int32 UpTwinBlinkCharges = 2;
	constexpr float UpRecallStormWidth = 2.0f;
	constexpr float UpCardEchoChance = 0.25f;

	// --- Phase 7: finisher + telegraphs ----------------------------------------------------------------------
	constexpr float FinisherDuration = 0.35f;      // real seconds of slow-mo on the arena's last kill
	constexpr float FinisherTimeScale = 0.2f;
	constexpr float FinisherFOVZoom = 9.f;         // degrees of zoom-in, eased out over the slow-mo
	constexpr float SentinelAimLaserMinWidth = 0.012f; // thin red aim line (scale of a 100cm cylinder)
	constexpr float SentinelAimLaserMaxWidth = 0.05f;
	constexpr float RusherFlashRate = 14.f;        // white/orange strobes per second before the charge
	constexpr float RusherFlashStrength = 60.f;    // brighter windup strobe
	constexpr float RusherExtraWindup = 0.19f;     // added to the Rusher windup before the charge (was 0.38 s)
	constexpr float RusherContactRadius = 95.f;    // lethal reach during the charge (was 115)
	constexpr float RusherTelegraphVolume = 1.6f;  // windup cue volume scale
	constexpr float RusherParryWindow = 0.22f;     // a slash started this recently beats the Rusher at contact
	constexpr float RusherIdleTurnRate = 220.f;    // deg/s while idle / recovering (smooth, never snaps)
	constexpr float RusherChargeTurnRate = 540.f;  // deg/s body turn during the charge
	constexpr float RusherLedgeProbe = 110.f;      // floor probe this far ahead of a charging Rusher
	constexpr float RusherMaxStepDown = 60.f;      // a drop deeper than this counts as a ledge
	constexpr float RusherPathCheckInterval = 0.5f;// re-check the charge path for gaps
	constexpr float EnemyReactionDelay = 0.6f;     // Sentinel / Valkyrie: clear sight needed before a wind-up can start
	constexpr float EnemyBlinkReactRadius = 3500.f; // a player blink this close resets their reaction
	constexpr float EnemyAimTurnRate = 200.f;      // deg/s body turn of ranged enemies (no 180 snaps)
	constexpr int32 AchievementCount = 10;

	// --- Balance pass ------------------------------------------------------------------------------------------
	constexpr float EnemyWakeDelay = 0.5f;         // enemies stay dormant until the player's first move (+ this grace)

	// --- Playtest fixes: VFX readability -----------------------------------------------------------------------
	constexpr float FXMinCameraDistance = 180.f;   // bursts closer than this to the lens are pushed out / hidden
	constexpr float FXSparkStrength = 6.f;
	constexpr float FXRingFlashStrength = 2.f;     // centre flash of shockwave rings
	constexpr float FXRingFlashMaxScale = 0.9f;    // never larger than ~90 cm
	constexpr float FXShatterFlashStrength = 4.f;
	constexpr float SpeedlineOpacity = 0.35f;      // radial speedline overlay (was ~1.0): -65%
	constexpr float SpeedlineEdgeBand = 0.15f;     // overlay is only drawn in the outer 15% of the screen
	constexpr float JumpPadColumnRadius = 0.45f;   // haze column above jump pads (cylinder scale)
	constexpr float JumpPadColumnHeight = 1.2f;
	constexpr float JumpPadColumnOpacity = 0.12f;
}
