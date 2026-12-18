#include "Roguelike/PhantomTrailActor.h"
#include "Core/KineticCombat.h"
#include "Core/KineticVisuals.h"
#include "FX/KineticFX.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"

APhantomTrailActor::APhantomTrailActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

APhantomTrailActor* APhantomTrailActor::SpawnTrail(UWorld* World, const FVector& From, const FVector& To, AActor* InOwner)
{
	if (!World || FVector::DistSquared(From, To) < 100.f)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = InOwner;
	APhantomTrailActor* T = World->SpawnActor<APhantomTrailActor>(APhantomTrailActor::StaticClass(), (From + To) * 0.5f, FRotator::ZeroRotator, Params);
	if (!T)
	{
		return nullptr;
	}
	T->A = From;
	T->B = To;
	const FVector D = To - From;
	T->LineMID = KineticVisuals::MakeAdditive(T, KineticPalette::Kunai, 4.f, 0.6f);
	T->Line = KineticVisuals::AddPart(T, T->Root, EKineticShape::Cylinder, FVector::ZeroVector,
		FVector(0.12f, 0.12f, D.Size() / 100.f), FRotationMatrix::MakeFromZ(D.GetSafeNormal()).Rotator(), T->LineMID, false, false);
	T->SetLifeSpan(2.f);
	return T;
}

void APhantomTrailActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// Pulse faster as the fuse burns down.
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Age * FMath::Lerp(8.f, 40.f, Age / FuseTime));
	KineticVisuals::SetOpacity(LineMID, 0.3f + 0.6f * Pulse);
	if (Age < FuseTime)
	{
		return;
	}
	UWorld* World = GetWorld();
	FKineticHit Hit;
	Hit.Source = EKillSource::Shockwave;
	Hit.From = (A + B) * 0.5f;
	Hit.bBreaksShields = true;
	KineticCombat::HitSegment(World, A, B, Width, Hit, 0);
	AKineticFX::SpawnBeam(World, A, B, KineticPalette::Kunai, 70.f, 0.3f);
	AKineticFX::SpawnRing(World, A, KineticPalette::Kunai, Width, 0.3f);
	AKineticFX::SpawnRing(World, B, KineticPalette::Kunai, Width, 0.3f);
	Destroy();
}
