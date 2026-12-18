#include "Arena/EnergyBarrelActor.h"
#include "KineticShard.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Core/KineticCombat.h"
#include "Core/KineticTuning.h"
#include "Core/KineticVisuals.h"
#include "Core/KineticTimeSubsystem.h"
#include "FX/KineticFX.h"
#include "Player/KineticCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

float AEnergyBarrelActor::RadiusMultiplier = 1.f;

namespace
{
	const FLinearColor BarrelOrange(1.f, 0.34f, 0.02f);
	const FLinearColor BarrelRed(1.f, 0.07f, 0.03f);
}

AEnergyBarrelActor::AEnergyBarrelActor()
{
}

float AEnergyBarrelActor::ArmTime()
{
	return KineticTuning::BarrelArmTime;
}

void AEnergyBarrelActor::BeginPlay()
{
	Super::BeginPlay();
	ShellMID = KineticVisuals::MakeSurface(this, FLinearColor(0.09f, 0.035f, 0.02f), 0.45f, BarrelRed, 0.3f, 120.f);
	CoreMID = KineticVisuals::MakeGlow(this, BarrelOrange, 9.f);
	UMaterialInstanceDynamic* Cap = KineticVisuals::MakeSurface(this, KineticPalette::Wall, 0.6f);

	if (UStaticMesh* BarrelAsset = KineticVisuals::GetAssetMesh(TEXT("SM_EnergyBarrel")))
	{
		// Body collides with pawns (WorldDynamic) but not with the katana's WorldStatic trace: blades pass through.
		Body = KineticVisuals::AddStaticMesh(this, Root, BarrelAsset, FVector::ZeroVector, FVector(1.18f), FRotator::ZeroRotator, true, true);
		if (Body)
		{
			Body->SetCollisionObjectType(ECC_WorldDynamic);
			FCyberMaterialOverrides Ov;
			Ov.EmissiveDefault = CoreMID;
			KineticVisuals::ApplyCyberMaterials(Body, this, Ov);
		}
		return;
	}

	// Body fallback: collides with pawns (WorldDynamic) but not with the katana's WorldStatic trace.
	Body = KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 70.f), FVector(0.9f, 0.9f, 1.4f), FRotator::ZeroRotator, ShellMID, true, true);
	if (Body)
	{
		Body->SetCollisionObjectType(ECC_WorldDynamic);
	}
	KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 70.f), FVector(0.94f, 0.94f, 0.12f), FRotator::ZeroRotator, CoreMID, false, false);
	KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 30.f), FVector(0.94f, 0.94f, 0.06f), FRotator::ZeroRotator, CoreMID, false, false);
	KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 110.f), FVector(0.94f, 0.94f, 0.06f), FRotator::ZeroRotator, CoreMID, false, false);
	KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 142.f), FVector(0.7f, 0.7f, 0.06f), FRotator::ZeroRotator, Cap, false, true);
	// Hazard chevron on top so it reads from above.
	KineticVisuals::AddPart(this, Root, EKineticShape::Cube, FVector(0.f, 0.f, 146.f), FVector(0.5f, 0.12f, 0.02f), FRotator(0.f, 45.f, 0.f), CoreMID, false, false);
	KineticVisuals::AddPart(this, Root, EKineticShape::Cube, FVector(0.f, 0.f, 146.f), FVector(0.5f, 0.12f, 0.02f), FRotator(0.f, -45.f, 0.f), CoreMID, false, false);
}

void AEnergyBarrelActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (bSpent)
	{
		return;
	}
	if (bPrimed)
	{
		FuseTimer -= DeltaSeconds;
		KineticVisuals::SetStrength(CoreMID, 40.f + 40.f * FMath::Sin(Age * 60.f));
		KineticVisuals::SetColor(CoreMID, BarrelRed);
		if (FuseTimer <= 0.f)
		{
			Explode();
		}
		return;
	}
	KineticVisuals::SetStrength(CoreMID, 7.f + 4.f * FMath::Sin(Age * 3.f + GetActorLocation().X * 0.01f));
}

bool AEnergyBarrelActor::OnStruck(const FKineticHit& Hit)
{
	if (!CanBeStruck())
	{
		return false;
	}
	// Direct hits pop instantly; blasts from other barrels use the chain delay.
	Prime(Hit.Source == EKillSource::Barrel ? KineticTuning::BarrelChainDelay : 0.f);
	return true;
}

void AEnergyBarrelActor::Prime(float Delay)
{
	if (bSpent || bPrimed)
	{
		return;
	}
	bPrimed = true;
	FuseTimer = Delay;
	if (Delay <= 0.f)
	{
		Explode();
	}
}

void AEnergyBarrelActor::Explode()
{
	if (bSpent)
	{
		return;
	}
	bSpent = true;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FVector Center = GetStrikePoint();
	const float Radius = KineticTuning::BarrelRadius * RadiusMultiplier;

	FKineticHit Hit;
	Hit.Source = EKillSource::Barrel;
	Hit.From = Center;
	Hit.bBreaksShields = true;
	// Hits enemies and (through StrikeTargetsRadius) the neighbouring barrels -> chain.
	const int32 Kills = KineticCombat::HitRadius(World, Center, Radius, Hit, true);
	UE_LOG(LogKinetic, Log, TEXT("Barrel detonated at %s: %d kills"), *Center.ToCompactString(), Kills);

	AKineticFX::SpawnRing(World, Center, BarrelOrange, Radius, 0.4f);
	AKineticFX::SpawnRing(World, Center + FVector(0.f, 0.f, 30.f), BarrelRed, Radius * 0.6f, 0.25f);
	AKineticFX::SpawnPillar(World, GetActorLocation(), BarrelOrange, 380.f, 0.3f);
	AKineticFX::SpawnShatter(World, Center, BarrelOrange, FLinearColor(0.09f, 0.035f, 0.02f), FVector(0.f, 0.f, 900.f), 1.3f);
	AKineticFX::SpawnDecal(World, GetActorLocation() + FVector(0.f, 0.f, 8.f), FVector::UpVector, FVector(90.f, 310.f, 310.f),
		TEXT("/Game/Textures/Decals/T_Decal_ExplosionScorch.T_Decal_ExplosionScorch"), nullptr, 0.f, 22.f, FMath::FRandRange(0.f, 360.f));
	UKineticAudioSubsystem::Play(this, EKineticSFX::BarrelExplode, Center);

	if (AKineticCharacter* Player = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const FVector ToPlayer = Player->GetActorLocation() - Center;
		const float Dist = ToPlayer.Size();
		const float Falloff = 1.f - FMath::Clamp(Dist / (Radius * 1.4f), 0.f, 1.f);
		if (Player->IsAlive() && Falloff > 0.f)
		{
			FVector Dir = ToPlayer.GetSafeNormal();
			Dir.Z = FMath::Max(Dir.Z, 0.45f);
			Player->ApplyLaunch(Dir.GetSafeNormal() * KineticTuning::BarrelPlayerLaunch * (0.5f + 0.5f * Falloff));
		}
		Player->AddTrauma(0.25f + 0.45f * Falloff);
	}
	if (UKineticTimeSubsystem* Time = World->GetSubsystem<UKineticTimeSubsystem>())
	{
		Time->Hitstop(0.05f, 0.1f);
	}
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetLifeSpan(0.5f);
}
