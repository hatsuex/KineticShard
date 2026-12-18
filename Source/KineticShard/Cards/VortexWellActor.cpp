#include "Cards/VortexWellActor.h"
#include "Arena/EnergyBarrelActor.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Core/KineticCombat.h"
#include "Core/KineticTuning.h"
#include "Core/KineticVisuals.h"
#include "Enemies/BaseEnemy.h"
#include "FX/KineticFX.h"
#include "Player/KineticCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Engine/World.h"

AVortexWellActor::AVortexWellActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

AVortexWellActor* AVortexWellActor::Spawn(UWorld* World, const FVector& Location)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AVortexWellActor>(AVortexWellActor::StaticClass(), Location, FRotator::ZeroRotator, P);
}

void AVortexWellActor::BeginPlay()
{
	Super::BeginPlay();
	CoreMID = KineticVisuals::MakeGlow(this, KineticPalette::Vortex, 5.f);
	HaloMID = KineticVisuals::MakeAdditive(this, KineticPalette::Vortex, 0.9f, 0.12f);
	KineticVisuals::AddPart(this, Root, EKineticShape::Sphere, FVector::ZeroVector, FVector(0.35f), FRotator::ZeroRotator, CoreMID, false, false);
	Spinner = NewObject<USceneComponent>(this);
	Spinner->SetupAttachment(Root);
	Spinner->RegisterComponent();
	for (int32 i = 0; i < 3; ++i)
	{
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cylinder, FVector::ZeroVector, FVector(2.4f - i * 0.6f, 2.4f - i * 0.6f, 0.01f), FRotator(20.f * i, 0.f, 35.f * i), HaloMID, false, false);
	}
	AKineticFX::SpawnRing(GetWorld(), GetActorLocation(), KineticPalette::Vortex, KineticTuning::VortexPullRadius, 0.5f);
}

void AVortexWellActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (bDone)
	{
		return;
	}
	const FVector C = GetActorLocation();
	const float A = FMath::Clamp(Age / KineticTuning::VortexPullTime, 0.f, 1.f);
	if (IsValid(Spinner))
	{
		Spinner->SetRelativeRotation(FRotator(0.f, Age * 540.f, 0.f));
		Spinner->SetRelativeScale3D(FVector(1.f - 0.6f * A));
	}
	KineticVisuals::SetStrength(CoreMID, 5.f + 12.f * A);

	// Drag enemies (not the boss) and barrels toward the centre, faster as it collapses.
	const float Pull = FMath::Lerp(900.f, 2600.f, A);
	for (TActorIterator<ABaseEnemy> It(GetWorld()); It; ++It)
	{
		ABaseEnemy* E = *It;
		if (!IsValid(E) || E->IsDead() || E->GetEnemyType() == EEnemyType::Architect || E->GetEnemyType() == EEnemyType::Turret)
		{
			continue;
		}
		const FVector To = C - E->GetActorLocation();
		const float D = To.Size();
		if (D < KineticTuning::VortexPullRadius && D > 40.f)
		{
			E->SetActorLocation(E->GetActorLocation() + To / D * FMath::Min(D - 30.f, Pull * DeltaSeconds), true);
		}
	}
	for (TActorIterator<AEnergyBarrelActor> It(GetWorld()); It; ++It)
	{
		const FVector To = C - It->GetActorLocation();
		const float D = To.Size2D();
		if (D < KineticTuning::VortexPullRadius && D > 120.f && !It->IsHidden())
		{
			const FVector Step = FVector(To.X, To.Y, 0.f).GetSafeNormal() * FMath::Min(D - 110.f, Pull * 0.6f * DeltaSeconds);
			It->SetActorLocation(It->GetActorLocation() + Step);
		}
	}
	if (Age >= KineticTuning::VortexPullTime)
	{
		Implode();
	}
}

void AVortexWellActor::Implode()
{
	bDone = true;
	UWorld* World = GetWorld();
	const FVector C = GetActorLocation();
	FKineticHit Hit;
	Hit.Source = EKillSource::Vortex;
	Hit.From = C;
	Hit.bBreaksShields = true;
	KineticCombat::HitRadius(World, C, KineticTuning::VortexKillRadius, Hit, false);
	// Barrels caught nearby go off too (their own blast handles the chain).
	FKineticHit BarrelHit = Hit;
	KineticCombat::StrikeTargetsRadius(World, C, KineticTuning::VortexKillRadius + 200.f, BarrelHit);
	AKineticFX::SpawnRing(World, C, KineticPalette::Vortex, KineticTuning::VortexKillRadius * 1.6f, 0.35f);
	AKineticFX::SpawnSpark(World, C, KineticPalette::Vortex, 2.5f);
	UKineticAudioSubsystem::Play(this, EKineticSFX::EnemyShatter, C);
	if (AKineticCharacter* P = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		P->AddTrauma(0.3f);
	}
	SetActorHiddenInGame(true);
	SetLifeSpan(0.2f);
}
