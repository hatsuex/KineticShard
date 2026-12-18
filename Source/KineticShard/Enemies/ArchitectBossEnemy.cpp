#include "Enemies/ArchitectBossEnemy.h"
#include "Arena/ArenaManager.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Cards/ProjectileActor.h"
#include "Core/KineticTimeSubsystem.h"
#include "Core/KineticTrace.h"
#include "Core/KineticTuning.h"
#include "Enemies/LaserTurretEnemy.h"
#include "FX/KineticFX.h"
#include "Player/KineticCharacter.h"
#include "Player/KineticMovementComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "Engine/World.h"

namespace
{
	const FLinearColor ArchitectCore(1.f, 0.85f, 0.6f);
	const FLinearColor ArchitectOrb(1.f, 0.45f, 0.08f);
	const FLinearColor FloorWarn(1.f, 0.55f, 0.05f);
	constexpr float ArenaHalf = 1800.f;   // boss platform half size (see ArenaLayouts Arena08)
	constexpr float LaserLength = 1850.f;
	constexpr float PlateRadius = 190.f;
}

AArchitectBossEnemy::AArchitectBossEnemy()
{
	EnemyType = EEnemyType::Architect;
	GetCapsuleComponent()->InitCapsuleSize(150.f, 150.f);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->GravityScale = 0.f;
		Move->MaxWalkSpeed = 0.f;
		Move->MaxFlySpeed = 0.f;
		Move->DefaultLandMovementMode = MOVE_Flying;
	}
	BaseAccentStrength = 10.f;
	PlatesAlive = KineticTuning::BossArmorPlates;
}

void AArchitectBossEnemy::BeginPlay()
{
	Super::BeginPlay();
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Flying);
	}
	FloorZ = GetActorLocation().Z - KineticTuning::BossCoreHeight;
	WaveTimer = 0.f;
	EnterPhase(1);
}

void AArchitectBossEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(LaserSweepAudio))
	{
		LaserSweepAudio->Stop();
		LaserSweepAudio = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AArchitectBossEnemy::BuildVisual()
{
	CoreMID = KineticVisuals::MakeGlow(this, ArchitectCore, KineticTuning::BossCoreGlowIdle);
	PlateMID = KineticVisuals::MakePBR(this, EKineticPBR::CarbonMetal, FLinearColor(0.08f, 0.07f, 0.07f), 1.5f, 0.85f);
	// Phase 2 sweeping laser: red/orange halo + white-yellow core + scorch line on the floor (reads on the red sky).
	LaserMID = KineticVisuals::MakeAdditive(this, KineticTuning::BossLaserHaloColor, KineticTuning::BossLaserHaloStrength, 0.75f);
	LaserCoreMID = KineticVisuals::MakeAdditive(this, KineticTuning::BossLaserCoreColor, KineticTuning::BossLaserCoreStrength, 1.f);
	LaserFloorMID = KineticVisuals::MakeAdditive(this, KineticTuning::BossLaserHaloColor, 3.f, 0.8f);

	// Core: bright inner sphere, framed by the custom monolithic SM_Boss_Architect mesh when imported.
	CoreMesh = KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Sphere, FVector::ZeroVector, FVector(1.5f), FRotator::ZeroRotator, CoreMID, false, false);

	if (UStaticMesh* BossAsset = KineticVisuals::GetAssetMesh(TEXT("SM_Boss_Architect")))
	{
		if (UStaticMeshComponent* BossComp = KineticVisuals::AddStaticMesh(this, VisualRoot, BossAsset,
			FVector(0.f, 0.f, -275.f * 1.15f), FVector(1.15f), FRotator(0.f, -90.f, 0.f), false, true))
		{
			FCyberMaterialOverrides Ov;
			Ov.ArmorPlate = BodyMID;
			Ov.EmissiveGold = CoreMID;
			Ov.EmissiveRed = AccentMID;
			KineticVisuals::ApplyCyberMaterials(BossComp, this, Ov);
		}
	}
	else
	{
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector::ZeroVector, FVector(2.1f, 0.12f, 0.12f), FRotator(0.f, 45.f, 0.f), DarkMID, false, true);
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector::ZeroVector, FVector(2.1f, 0.12f, 0.12f), FRotator(0.f, -45.f, 0.f), DarkMID, false, true);
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector::ZeroVector, FVector(0.12f, 0.12f, 2.1f), FRotator::ZeroRotator, DarkMID, false, true);
		// Brutalist crown + spine hanging below.
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector(0.f, 0.f, 230.f), FVector(1.4f, 1.4f, 0.35f), FRotator(0.f, 45.f, 0.f), DarkMID, false, true);
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cube, FVector(0.f, 0.f, 262.f), FVector(1.45f, 1.45f, 0.03f), FRotator(0.f, 45.f, 0.f), AccentMID, false, false);
		KineticVisuals::AddPart(this, VisualRoot, EKineticShape::Cone, FVector(0.f, 0.f, -270.f), FVector(0.9f, 0.9f, 1.6f), FRotator(180.f, 0.f, 0.f), DarkMID, false, true);
	}

	// Rotating armour plates (Phase 1 breakable plates orbit outside the core with hexagonal energy shields).
	ArmorRoot = NewObject<USceneComponent>(this);
	ArmorRoot->SetupAttachment(VisualRoot);
	ArmorRoot->RegisterComponent();
	UMaterialInstanceDynamic* PlateHexShieldMID = KineticVisuals::MakeShield(this, KineticPalette::Architect, 2.8f, 3.f);
	const float OrbitR = KineticVisuals::GetAssetMesh(TEXT("SM_Boss_Architect")) ? 250.f : PlateRadius;
	for (int32 i = 0; i < KineticTuning::BossArmorPlates; ++i)
	{
		const float A = 360.f * i / KineticTuning::BossArmorPlates;
		const FVector Dir = FRotator(0.f, A, 0.f).Vector();
		UStaticMeshComponent* Plate = KineticVisuals::AddPart(this, ArmorRoot, EKineticShape::Cube, Dir * OrbitR, FVector(0.35f, 2.2f, 3.0f), FRotator(0.f, A, 0.f), PlateMID, false, true);
		KineticVisuals::AddPart(this, Plate, EKineticShape::Cube, FVector(55.f, 0.f, 0.f), FVector(0.1f, 0.9f, 0.08f), FRotator::ZeroRotator, AccentMID, false, false);
		KineticVisuals::AddPart(this, Plate, EKineticShape::Plane, FVector(62.f, 0.f, 0.f), FVector(1.06f, 1.06f, 1.f), FRotator(90.f, 0.f, 0.f), PlateHexShieldMID, false, false);
		Plates.Add(Plate);
	}

	// Slow outer ring.
	RingRoot = NewObject<USceneComponent>(this);
	RingRoot->SetupAttachment(VisualRoot);
	RingRoot->RegisterComponent();
	for (int32 i = 0; i < 12; ++i)
	{
		const float A = 30.f * i;
		KineticVisuals::AddPart(this, RingRoot, EKineticShape::Cube, FRotator(0.f, A, 0.f).Vector() * 440.f, FVector(0.5f, 0.12f, 0.12f), FRotator(0.f, A + 90.f, 0.f), AccentMID, false, false);
	}

	// Phase 2 floor lasers (pylon + two opposite beams), hidden until needed.
	LaserRoot = NewObject<USceneComponent>(this);
	LaserRoot->SetupAttachment(GetCapsuleComponent());
	LaserRoot->SetRelativeLocation(FVector(0.f, 0.f, -KineticTuning::BossCoreHeight + KineticTuning::BossLaserHeight));
	LaserRoot->RegisterComponent();
	KineticVisuals::AddPart(this, LaserRoot, EKineticShape::Cylinder, FVector(0.f, 0.f, -20.f), FVector(1.2f, 1.2f, 0.8f), FRotator::ZeroRotator, DarkMID, false, true);
	for (int32 i = 0; i < 2; ++i)
	{
		const float Sign = i == 0 ? 1.f : -1.f;
		const float HW = KineticTuning::BossLaserHaloWidth;
		const float CW = KineticTuning::BossLaserCoreWidth;
		UStaticMeshComponent* Beam = KineticVisuals::AddPart(this, LaserRoot, EKineticShape::Cube, FVector(Sign * (60.f + LaserLength * 0.5f), 0.f, 0.f), FVector(LaserLength / 100.f, HW, HW), FRotator::ZeroRotator, LaserMID, false, false);
		LaserCoreMeshes.Add(KineticVisuals::AddPart(this, LaserRoot, EKineticShape::Cube, FVector(Sign * (60.f + LaserLength * 0.5f), 0.f, 0.f), FVector(LaserLength / 100.f, CW, CW), FRotator::ZeroRotator, LaserCoreMID, false, false));
		LaserFloorMeshes.Add(KineticVisuals::AddPart(this, LaserRoot, EKineticShape::Cube, FVector(Sign * (60.f + LaserLength * 0.5f), 0.f, -KineticTuning::BossLaserHeight + 3.f), FVector(LaserLength / 100.f, 0.22f, 0.01f), FRotator::ZeroRotator, LaserFloorMID, false, false));
		LaserMeshes.Add(Beam);
	}
	LaserRoot->SetVisibility(false, true);

	// Phase 3 hazardous floor quadrants.
	for (int32 q = 0; q < 4; ++q)
	{
		const FVector Center((q & 1) ? ArenaHalf * 0.5f : -ArenaHalf * 0.5f, (q & 2) ? ArenaHalf * 0.5f : -ArenaHalf * 0.5f, -KineticTuning::BossCoreHeight + 3.f);
		UMaterialInstanceDynamic* MID = KineticVisuals::MakeAdditive(this, FloorWarn, 1.4f, 0.f);
		UStaticMeshComponent* Tile = KineticVisuals::AddPart(this, GetCapsuleComponent(), EKineticShape::Cube, Center, FVector(ArenaHalf / 100.f * 0.97f, ArenaHalf / 100.f * 0.97f, 0.02f), FRotator::ZeroRotator, MID, false, false);
		if (Tile)
		{
			Tile->SetUsingAbsoluteRotation(true);
			Tile->SetUsingAbsoluteLocation(true); // placed in world space each tick (the boss yaws; the kill check is world-space)
			Tile->SetVisibility(false);
		}
		FloorTiles.Add(Tile);
		FloorMIDs.Add(MID);
	}

	// Phase 3 SAFE markers: bright green-cyan rim lights on top of the cover blocks (shown while the floor is hot).
	SafeMID = KineticVisuals::MakeAdditive(this, KineticTuning::BossSafeColor, KineticTuning::BossSafeGlowStrength, 0.f);
	for (int32 c = 0; c < 4; ++c)
	{
		const FVector Size = KineticTuning::BossCoverSize(c);
		for (int32 e = 0; e < 4; ++e)
		{
			const bool bAlongX = e < 2;
			const FVector Scale = bAlongX ? FVector((Size.X + 16.f) / 100.f, 0.12f, 0.08f) : FVector(0.12f, (Size.Y + 16.f) / 100.f, 0.08f);
			UStaticMeshComponent* Bar = KineticVisuals::AddPart(this, GetCapsuleComponent(), EKineticShape::Cube, FVector::ZeroVector, Scale, FRotator::ZeroRotator, SafeMID, false, false);
			if (Bar)
			{
				Bar->SetUsingAbsoluteLocation(true);
				Bar->SetUsingAbsoluteRotation(true);
				Bar->SetVisibility(false);
			}
			SafeBars.Add(Bar);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------
// Health / phases
// ---------------------------------------------------------------------------------------------------------
float AArchitectBossEnemy::GetSegmentHealth(int32 Index) const
{
	const int32 Per = KineticTuning::BossHitsPerPhase;
	const int32 Remaining = FMath::Clamp((Index + 1) * Per - HitsTaken, 0, Per);
	return static_cast<float>(Remaining) / Per;
}

bool AArchitectBossEnemy::IsCoreExposed() const
{
	if (TransitionTimer > 0.f || bDead)
	{
		return false;
	}
	return Phase >= 2 || PlatesAlive <= 0;
}

float AArchitectBossEnemy::GetHitRadiusBonus() const
{
	// Phase 2: generous so a slash from a blink anchor connects.
	return KineticTuning::BossHitRadiusBonus + (Phase == 2 ? 80.f : 0.f) + ((Phase == 1 && IsCoreExposed()) ? KineticTuning::BossExposedHitBonus : 0.f);
}

const TCHAR* AArchitectBossEnemy::GetPhaseHint() const
{
	switch (Phase)
	{
	case 1: return IsCoreExposed() ? TEXT("CORE EXPOSED  -  STRIKE IT") : TEXT("DEFLECT THE SALVOS BACK TO CRACK THE ARMOUR");
	case 2: return TEXT("THROW INTO A CRYSTAL, BLINK UP, SLASH THE CORE");
	default: return TEXT("FINAL PHASE  -  ANY HIT COUNTS  -  WATCH THE FLOOR");
	}
}

bool AArchitectBossEnemy::AbsorbHit(const FKineticHit& Hit, EEnemyHitResult& OutResult)
{
	const bool bProjectile = Hit.Source == EKillSource::DeflectedShot;
	OutResult = EEnemyHitResult::Blocked;
	if (TransitionTimer > 0.f || HitGrace > 0.f)
	{
		OutResult = bProjectile ? EEnemyHitResult::Blocked : EEnemyHitResult::Ignored;
		return true;
	}
	const AKineticCharacter* Player = GetPlayer();
	if (Phase == 1 && !IsCoreExposed())
	{
		if (bProjectile)
		{
			const UWorld* World = GetWorld();
			const bool bPerfect = Player && World && (World->GetRealTimeSeconds() - Player->GetLastPerfectDeflectTime()) < 1.5f;
			BreakPlates(bPerfect ? 2 : 1, Hit.From);
		}
		else
		{
			AKineticFX::SpawnSpark(GetWorld(), GetAimPoint() + (Hit.From - GetAimPoint()).GetSafeNormal() * PlateRadius, KineticPalette::Architect, 1.6f);
		}
		return true;
	}
	if (Phase == 2)
	{
		const EKineticKillContext Ctx = Player ? Player->GetKillContext() : EKineticKillContext::None;
		const bool bMelee = Hit.Source == EKillSource::Katana && Ctx != EKineticKillContext::Throw && Ctx != EKineticKillContext::Recall;
		if (!bMelee)
		{
			AKineticFX::SpawnSpark(GetWorld(), GetAimPoint() + (Hit.From - GetAimPoint()).GetSafeNormal() * 160.f, KineticPalette::Architect, 1.2f);
			return true;
		}
	}
	// Valid core hit.
	const int32 Total = KineticTuning::BossHitsPerPhase * 3;
	if (HitsTaken + 1 >= Total)
	{
		HitsTaken = Total;
		KillMinions();
		UKineticAudioSubsystem::Play(this, EKineticSFX::BossPhase, GetAimPoint());
		if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
		{
			Time->Hitstop(KineticTuning::BossPhaseHitstop * 1.6f, 0.04f);
		}
		if (AKineticCharacter* P = GetPlayer())
		{
			P->AddTrauma(1.f);
		}
		LaserRoot->SetVisibility(false, true);
		if (IsValid(LaserSweepAudio))
		{
			LaserSweepAudio->FadeOut(0.25f, 0.f);
			LaserSweepAudio = nullptr;
		}
		for (UStaticMeshComponent* Tile : FloorTiles)
		{
			if (IsValid(Tile))
			{
				Tile->SetVisibility(false);
			}
		}
		AKineticFX::SpawnRing(GetWorld(), GetAimPoint(), ArchitectCore, 1400.f, 0.6f);
		AKineticFX::SpawnPillar(GetWorld(), GetActorLocation() - FVector(0.f, 0.f, KineticTuning::BossCoreHeight), ArchitectCore, 3000.f, 1.f);
		return false; // let the base class kill it (shatter, OnDied -> portal)
	}
	TakeCoreHit(Hit);
	OutResult = bProjectile ? EEnemyHitResult::Blocked : EEnemyHitResult::Ignored;
	return true;
}

void AArchitectBossEnemy::DebugDamage()
{
	if (bDead)
	{
		return;
	}
	TransitionTimer = 0.f;
	HitGrace = 0.f;
	PlatesAlive = 0;
	FKineticHit Hit;
	Hit.Source = EKillSource::Katana;
	Hit.From = GetAimPoint() - FVector(400.f, 0.f, 0.f);
	Hit.bBreaksShields = true;
	ReceiveHit(Hit);
}

void AArchitectBossEnemy::TakeCoreHit(const FKineticHit& Hit)
{
	++HitsTaken;
	HitGrace = 0.3f;
	DamageFlash = 1.f;
	AKineticFX::SpawnSpark(GetWorld(), GetAimPoint(), ArchitectCore, 2.f);
	AKineticFX::SpawnRing(GetWorld(), GetAimPoint(), ArchitectCore, 500.f, 0.3f);
	if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
	{
		Time->Hitstop(0.07f, 0.05f);
	}
	if (AKineticCharacter* P = GetPlayer())
	{
		P->AddTrauma(0.35f);
	}
	if (HitsTaken % KineticTuning::BossHitsPerPhase == 0)
	{
		EnterPhase(Phase + 1);
	}
}

void AArchitectBossEnemy::EnterPhase(int32 NewPhase)
{
	const bool bInitial = (NewPhase == 1 && HitsTaken == 0 && Age <= 0.f);
	Phase = FMath::Clamp(NewPhase, 1, 3);
	SalvoLeft = 0;
	AttackTimer = 2.f;
	if (!bInitial)
	{
		TransitionTimer = 1.6f;
		UKineticAudioSubsystem::Play(this, EKineticSFX::BossPhase, GetAimPoint());
		if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
		{
			Time->Hitstop(KineticTuning::BossPhaseHitstop, 0.05f);
		}
		if (AKineticCharacter* P = GetPlayer())
		{
			P->AddTrauma(KineticTuning::BossPhaseTrauma);
		}
		AKineticFX::SpawnRing(GetWorld(), GetAimPoint(), KineticPalette::Architect, 1800.f, 0.6f);
		if (AArenaManager* Arena = GetArena())
		{
			Arena->Announce(Phase == 2 ? TEXT("PHASE 2  //  LASER GRID") : TEXT("PHASE 3  //  OVERLOAD"));
		}
	}
	// Plates: phase 1 armour, gone afterwards.
	if (Phase == 1)
	{
		RestorePlates();
	}
	else
	{
		PlatesAlive = 0;
		for (UStaticMeshComponent* P : Plates)
		{
			if (IsValid(P))
			{
				P->SetVisibility(false, true);
			}
		}
	}
	if (IsValid(LaserRoot))
	{
		LaserRoot->SetVisibility(Phase == 2, true);
	}
	if (Phase == 2)
	{
		WaveTimer = 0.4f;
		if (!IsValid(LaserSweepAudio) && IsValid(LaserRoot))
		{
			LaserSweepAudio = UKineticAudioSubsystem::StartWorldLoop(this, EKineticSFX::BossLaserSweepLoop, LaserRoot);
		}
	}
	else if (IsValid(LaserSweepAudio))
	{
		LaserSweepAudio->FadeOut(0.25f, 0.f);
		LaserSweepAudio = nullptr;
	}
	if (Phase == 3)
	{
		FloorTimer = 0.5f;
		FloorCycle = 0;
	}
}

void AArchitectBossEnemy::BreakPlates(int32 Count, const FVector& From)
{
	for (int32 n = 0; n < Count && PlatesAlive > 0; ++n)
	{
		// Break the plate facing the incoming shot first.
		int32 Best = INDEX_NONE;
		float BestDot = -2.f;
		const FVector ToShot = (From - GetAimPoint()).GetSafeNormal();
		for (int32 i = 0; i < Plates.Num(); ++i)
		{
			if (IsValid(Plates[i]) && Plates[i]->IsVisible())
			{
				const float D = FVector::DotProduct((Plates[i]->GetComponentLocation() - GetAimPoint()).GetSafeNormal(), ToShot);
				if (D > BestDot)
				{
					BestDot = D;
					Best = i;
				}
			}
		}
		if (Best == INDEX_NONE)
		{
			break;
		}
		const FVector Loc = Plates[Best]->GetComponentLocation();
		Plates[Best]->SetVisibility(false, true);
		--PlatesAlive;
		AKineticFX::SpawnShatter(GetWorld(), Loc, KineticPalette::Architect, FLinearColor(0.08f, 0.07f, 0.07f), (Loc - GetAimPoint()).GetSafeNormal() * 900.f, 1.6f);
	}
	if (AKineticCharacter* P = GetPlayer())
	{
		P->AddTrauma(0.3f);
	}
	if (PlatesAlive <= 0)
	{
		ExposedTimer = KineticTuning::BossExposedTime;
		if (AArenaManager* Arena = GetArena())
		{
			Arena->Announce(TEXT("CORE EXPOSED"));
		}
	}
}

void AArchitectBossEnemy::RestorePlates()
{
	PlatesAlive = KineticTuning::BossArmorPlates;
	for (UStaticMeshComponent* P : Plates)
	{
		if (IsValid(P))
		{
			P->SetVisibility(true, true);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------
// Behaviour
// ---------------------------------------------------------------------------------------------------------
AArenaManager* AArchitectBossEnemy::GetArena() const
{
	for (TActorIterator<AArenaManager> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AArchitectBossEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDead)
	{
		return;
	}
	Age += DeltaSeconds;
	DamageFlash = FMath::FInterpTo(DamageFlash, 0.f, DeltaSeconds, 4.f);
	HitGrace -= DeltaSeconds;
	if (TransitionTimer > 0.f)
	{
		TransitionTimer -= DeltaSeconds;
	}
	// Visual motion runs even while the player is dead / respawning.
	const float Spin = (Phase == 1) ? 35.f : 90.f;
	if (IsValid(ArmorRoot))
	{
		ArmorRoot->SetRelativeRotation(FRotator(0.f, Age * Spin, 0.f));
	}
	if (IsValid(RingRoot))
	{
		RingRoot->SetRelativeRotation(FRotator(8.f * FMath::Sin(Age * 0.7f), -Age * 20.f, 6.f * FMath::Cos(Age * 0.5f)));
	}
	VisualRoot->SetRelativeLocation(FVector(0.f, 0.f, 25.f * FMath::Sin(Age * 0.9f)));
	const float CoreGlow = (IsCoreExposed() ? KineticTuning::BossCoreGlowExposed : KineticTuning::BossCoreGlowIdle)
		+ 1.5f * FMath::Sin(Age * (IsCoreExposed() ? 10.f : 3.f)) + DamageFlash * KineticTuning::BossCoreGlowFlash
		+ (TransitionTimer > 0.f ? KineticTuning::BossCoreGlowTransition : 0.f);
	KineticVisuals::SetStrength(CoreMID, CoreGlow);
	if (IsValid(CoreMesh))
	{
		CoreMesh->SetRelativeScale3D(FVector(1.5f + 0.25f * DamageFlash));
	}
}

void AArchitectBossEnemy::FireSalvoShot(AKineticCharacter* Player, float Spread, float Speed, const FLinearColor& Color)
{
	const FVector Core = GetAimPoint();
	const FVector Target = Player->GetViewLocation() - FVector(0.f, 0.f, 30.f) + Player->GetVelocity() * 0.15f;
	FVector Dir = (Target - Core).GetSafeNormal();
	Dir = FMath::VRandCone(Dir, FMath::DegreesToRadians(Spread));
	const FVector Start = Core + Dir * 260.f;
	AKineticProjectile::Fire(GetWorld(), Start, Dir * Speed * FMath::Sqrt(SpeedScale), EProjectileTeam::Hostile, Color, EKillSource::DeflectedShot, this);
	AKineticFX::SpawnSpark(GetWorld(), Start, Color, 1.f);
	UKineticAudioSubsystem::Play(this, EKineticSFX::EnemyShoot, Start, 0.9f);
}

void AArchitectBossEnemy::TickAI(float DeltaSeconds, AKineticCharacter* Player)
{
	if (TransitionTimer > 0.f)
	{
		bTelegraphing = false;
		return;
	}
	AttackTimer -= DeltaSeconds;

	if (Phase == 1)
	{
		if (PlatesAlive <= 0)
		{
			ExposedTimer -= DeltaSeconds;
			if (ExposedTimer <= 0.f)
			{
				RestorePlates();
				if (AArenaManager* Arena = GetArena())
				{
					Arena->Announce(TEXT("ARMOUR RESTORED"));
				}
			}
		}
		// Salvo: core charges up (telegraph) then fires aimed bolts.
		bTelegraphing = AttackTimer < 0.6f || SalvoLeft > 0;
		if (AttackTimer <= 0.f && SalvoLeft == 0)
		{
			SalvoLeft = KineticTuning::BossSalvoCount;
			SalvoTimer = 0.f;
		}
		if (SalvoLeft > 0)
		{
			SalvoTimer -= DeltaSeconds;
			if (SalvoTimer <= 0.f)
			{
				FireSalvoShot(Player, 2.5f, KineticTuning::BossShotSpeed, KineticPalette::Architect);
				--SalvoLeft;
				SalvoTimer = KineticTuning::BossSalvoSpacing;
				if (SalvoLeft == 0)
				{
					AttackTimer = KineticTuning::BossSalvoInterval / SpeedScale;
				}
			}
		}
		return;
	}

	if (Phase == 2)
	{
		UpdateLasers(DeltaSeconds, Player);
		WaveTimer -= DeltaSeconds;
		if (WaveTimer <= 0.f)
		{
			int32 Minions = 0;
			for (TActorIterator<ABaseEnemy> It(GetWorld()); It; ++It)
			{
				Minions += (*It != this && !It->IsDead()) ? 1 : 0;
			}
			if (Minions < 2)
			{
				SpawnWave();
			}
			WaveTimer = KineticTuning::BossWaveInterval;
		}
		return;
	}

	// Phase 3: rapid orbs + floor.
	UpdateFloor(DeltaSeconds, Player);
	bTelegraphing = true;
	if (AttackTimer <= 0.f)
	{
		FireSalvoShot(Player, 7.f, KineticTuning::BossOrbSpeed, ArchitectOrb);
		AttackTimer = KineticTuning::BossOrbInterval / SpeedScale;
	}
}

void AArchitectBossEnemy::UpdateLasers(float DeltaSeconds, AKineticCharacter* Player)
{
	LaserYaw = FRotator::NormalizeAxis(LaserYaw + KineticTuning::BossLaserSweepDegPerSec * SpeedScale * DeltaSeconds);
	if (!IsValid(LaserRoot))
	{
		return;
	}
	LaserRoot->SetWorldRotation(FRotator(0.f, LaserYaw, 0.f));
	KineticVisuals::SetOpacity(LaserMID, 0.65f + 0.15f * FMath::Sin(Age * 28.f));
	LaserSparkTimer -= DeltaSeconds;
	const FVector Origin = LaserRoot->GetComponentLocation();
	const FVector Dir = FRotator(0.f, LaserYaw, 0.f).Vector();
	for (int32 i = 0; i < 2; ++i)
	{
		const FVector D = (i == 0) ? Dir : -Dir;
		const FVector A = Origin + D * 60.f;
		const float Clear = KineticTrace::ClearDistance(GetWorld(), A, A + D * LaserLength);
		if (LaserMeshes.IsValidIndex(i) && IsValid(LaserMeshes[i]))
		{
			const float Sign = (i == 0) ? 1.f : -1.f;
			LaserMeshes[i]->SetRelativeLocation(FVector(Sign * (60.f + Clear * 0.5f), 0.f, 0.f));
			LaserMeshes[i]->SetRelativeScale3D(FVector(FMath::Max(Clear, 1.f) / 100.f, KineticTuning::BossLaserHaloWidth, KineticTuning::BossLaserHaloWidth));
			if (LaserCoreMeshes.IsValidIndex(i) && IsValid(LaserCoreMeshes[i]))
			{
				LaserCoreMeshes[i]->SetRelativeLocation(FVector(Sign * (60.f + Clear * 0.5f), 0.f, 0.f));
				LaserCoreMeshes[i]->SetRelativeScale3D(FVector(FMath::Max(Clear, 1.f) / 100.f, KineticTuning::BossLaserCoreWidth, KineticTuning::BossLaserCoreWidth));
			}
			if (LaserFloorMeshes.IsValidIndex(i) && IsValid(LaserFloorMeshes[i]))
			{
				LaserFloorMeshes[i]->SetRelativeLocation(FVector(Sign * (60.f + Clear * 0.5f), 0.f, -KineticTuning::BossLaserHeight + 3.f));
				LaserFloorMeshes[i]->SetRelativeScale3D(FVector(FMath::Max(Clear, 1.f) / 100.f, 0.22f, 0.01f));
			}
			// Sparks where the beam scrapes the floor.
			if (LaserSparkTimer <= 0.f)
			{
				const FVector SparkAt = A + D * FMath::FRandRange(80.f, FMath::Max(100.f, Clear)) - FVector(0.f, 0.f, KineticTuning::BossLaserHeight - 5.f);
				AKineticFX::SpawnSpark(GetWorld(), SparkAt, KineticTuning::BossLaserCoreColor, 0.9f);
			}
		}
		if (ALaserTurretEnemy::BeamHitsPlayer(Player, A, A + D * Clear, 12.f))
		{
			AKineticFX::SpawnSpark(GetWorld(), Player->GetActorLocation(), KineticPalette::Hazard, 1.4f);
			Player->Kill(Origin, EKillSource::Boss, TEXT("SWEEPING LASER  (JUMP OVER IT)"));
		}
	}
	if (LaserSparkTimer <= 0.f)
	{
		LaserSparkTimer = KineticTuning::BossLaserSparkInterval;
	}
}

void AArchitectBossEnemy::UpdateFloor(float DeltaSeconds, AKineticCharacter* Player)
{
	FloorTimer -= DeltaSeconds;
	if (FloorTimer <= 0.f)
	{
		const bool bWasWarn = FloorState[0] == 1 || FloorState[1] == 1 || FloorState[2] == 1 || FloorState[3] == 1;
		if (bWasWarn)
		{
			for (int32& S : FloorState) { S = (S == 1) ? 2 : 0; }
			FloorTimer = KineticTuning::BossFloorActiveTime;
		}
		else
		{
			for (int32& S : FloorState) { S = 0; }
			// Two diagonal / adjacent quadrants per cycle, rotating.
			const int32 PatternA[4] = { 0, 1, 3, 2 };
			const int32 First = PatternA[FloorCycle % 4];
			const int32 Second = PatternA[(FloorCycle + 1) % 4];
			FloorState[First] = 1;
			if (FloorCycle % 3 != 2)
			{
				FloorState[Second] = 1;
			}
			++FloorCycle;
			FloorTimer = KineticTuning::BossFloorWarnTime;
			bFloorCuePlayed = false;
		}
	}
	// Last moments of the yellow warning: fast blink + an audible cue (readable even when looking up).
	const bool bAnyWarn = FloorState[0] == 1 || FloorState[1] == 1 || FloorState[2] == 1 || FloorState[3] == 1;
	const bool bFinalBlink = bAnyWarn && FloorTimer <= KineticTuning::BossFloorBlinkTime;
	if (bFinalBlink && !bFloorCuePlayed)
	{
		bFloorCuePlayed = true;
		UKineticAudioSubsystem::Play2D(this, EKineticSFX::EnemySentinelCharge, 1.2f);
	}
	// World-space layout (the boss yaws toward the player, so nothing here may follow its rotation).
	const FVector ArenaCenter(GetActorLocation().X, GetActorLocation().Y, FloorZ);
	const bool bHot = FloorState[0] != 0 || FloorState[1] != 0 || FloorState[2] != 0 || FloorState[3] != 0;
	SafeLabelAlpha = FMath::FInterpTo(SafeLabelAlpha, bHot ? 1.f : 0.f, DeltaSeconds, 10.f);
	for (int32 c = 0; c < 4; ++c)
	{
		const FVector Top = ArenaCenter + KineticTuning::BossCoverOffsetXY(c) + FVector(0.f, 0.f, KineticTuning::BossCoverHeight + 4.f);
		const FVector S = KineticTuning::BossCoverSize(c);
		const FVector EdgeOff[4] = { FVector(0.f, S.Y * 0.5f, 0.f), FVector(0.f, -S.Y * 0.5f, 0.f), FVector(S.X * 0.5f, 0.f, 0.f), FVector(-S.X * 0.5f, 0.f, 0.f) };
		for (int32 e = 0; e < 4; ++e)
		{
			UStaticMeshComponent* Bar = SafeBars.IsValidIndex(c * 4 + e) ? SafeBars[c * 4 + e].Get() : nullptr;
			if (IsValid(Bar))
			{
				Bar->SetWorldLocationAndRotation(Top + EdgeOff[e], FRotator::ZeroRotator);
				Bar->SetVisibility(SafeLabelAlpha > 0.02f);
			}
		}
	}
	KineticVisuals::SetOpacity(SafeMID, SafeLabelAlpha * (0.75f + 0.25f * FMath::Sin(Age * 9.f)));
	for (int32 q = 0; q < 4; ++q)
	{
		UStaticMeshComponent* Tile = FloorTiles.IsValidIndex(q) ? FloorTiles[q].Get() : nullptr;
		UMaterialInstanceDynamic* MID = FloorMIDs.IsValidIndex(q) ? FloorMIDs[q].Get() : nullptr;
		if (!IsValid(Tile))
		{
			continue;
		}
		Tile->SetWorldLocationAndRotation(ArenaCenter + FVector((q & 1) ? ArenaHalf * 0.5f : -ArenaHalf * 0.5f, (q & 2) ? ArenaHalf * 0.5f : -ArenaHalf * 0.5f, 3.f), FRotator::ZeroRotator);
		Tile->SetVisibility(FloorState[q] != 0);
		if (FloorState[q] == 1)
		{
			KineticVisuals::SetColor(MID, FloorWarn);
			if (bFinalBlink)
			{
				const bool bOn = FMath::Frac(Age * KineticTuning::BossFloorBlinkRate) < 0.5f;
				KineticVisuals::SetColor(MID, bOn ? FLinearColor(1.f, 0.85f, 0.1f) : KineticPalette::Hazard);
				KineticVisuals::SetOpacity(MID, bOn ? 0.7f : 0.25f);
			}
			else
			{
				KineticVisuals::SetOpacity(MID, 0.22f + 0.14f * FMath::Sin(Age * 18.f));
			}
		}
		else if (FloorState[q] == 2)
		{
			KineticVisuals::SetColor(MID, KineticPalette::Hazard);
			KineticVisuals::SetOpacity(MID, 0.6f);
		}
	}
	// Lethal quadrant: the player standing on the arena floor inside it.
	const UKineticMovementComponent* Move = Player->GetKineticMovement();
	const UCapsuleComponent* Cap = Player->GetCapsuleComponent();
	const FVector P = Player->GetActorLocation();
	const float Feet = P.Z - (Cap ? Cap->GetScaledCapsuleHalfHeight() : 88.f);
	// Only the real floor is lethal: airborne, on cover, on a pad launch or a ledge = safe.
	if (!Move || !Move->IsMovingOnGround() || Feet - FloorZ > KineticTuning::BossFloorHazardHeight || FloorZ - Feet > 60.f)
	{
		return;
	}
	const FVector Rel = P - GetActorLocation();
	if (FMath::Abs(Rel.X) > ArenaHalf || FMath::Abs(Rel.Y) > ArenaHalf)
	{
		return;
	}
	const int32 Quad = (Rel.X > 0.f ? 1 : 0) | (Rel.Y > 0.f ? 2 : 0);
	if (FloorState[Quad] == 2)
	{
		Player->Kill(FVector(P.X, P.Y, FloorZ), EKillSource::Boss, TEXT("RED FLOOR HAZARD  (STAND ON A GREEN SAFE BLOCK OR JUMP)"));
	}
}

void AArchitectBossEnemy::SpawnWave()
{
	AArenaManager* Arena = GetArena();
	if (!Arena)
	{
		return;
	}
	const FVector Base(GetActorLocation().X, GetActorLocation().Y, FloorZ);
	const int32 Count = bFirstWaveSpawned ? KineticTuning::BossWaveCount : KineticTuning::BossFirstWaveCount;
	bFirstWaveSpawned = true;
	for (int32 i = 0; i < Count; ++i)
	{
		const float A = Age * 0.7f + i * 2.f * PI / Count;
		FArenaEnemySpawn S;
		S.Type = (i % 2 == 0) ? EEnemyType::Rusher : EEnemyType::Valkyrie;
		S.Location = Base + FVector(FMath::Cos(A) * 1300.f, FMath::Sin(A) * 1300.f, S.Type == EEnemyType::Valkyrie ? 650.f : 0.f);
		S.Yaw = FMath::RadiansToDegrees(A) + 180.f;
		if (ABaseEnemy* E = Arena->SpawnEnemy(S))
		{
			AKineticFX::SpawnPillar(GetWorld(), S.Location, KineticPalette::Architect, 600.f, 0.5f);
			(void)E;
		}
	}
	Arena->Announce(TEXT("REINFORCEMENTS"));
}

void AArchitectBossEnemy::KillMinions()
{
	TArray<ABaseEnemy*> Others;
	for (TActorIterator<ABaseEnemy> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead())
		{
			Others.Add(*It);
		}
	}
	for (ABaseEnemy* E : Others)
	{
		FKineticHit Hit;
		Hit.Source = EKillSource::Boss;
		Hit.From = GetAimPoint();
		Hit.bBreaksShields = true;
		E->ReceiveHit(Hit);
	}
	for (TActorIterator<AKineticProjectile> It(GetWorld()); It; ++It)
	{
		if (It->IsHostile())
		{
			It->Expire(true);
		}
	}
}

FVector AArchitectBossEnemy::GetSafeSpot(int32 Index) const
{
	return FVector(GetActorLocation().X, GetActorLocation().Y, FloorZ) + KineticTuning::BossCoverOffsetXY(Index) + FVector(0.f, 0.f, KineticTuning::BossCoverHeight + 40.f);
}
