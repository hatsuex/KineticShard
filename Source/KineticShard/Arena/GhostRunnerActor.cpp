#include "Arena/GhostRunnerActor.h"
#include "Arena/ArenaManager.h"
#include "Core/KineticGameMode.h"
#include "Core/KineticVisuals.h"
#include "Core/KineticTuning.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

AGhostRunnerActor::AGhostRunnerActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

void AGhostRunnerActor::Init(AArenaManager* InArena, const FKineticGhostTrack& InTrack)
{
	Arena = InArena;
	Track = InTrack;
	if (!Body)
	{
		Build();
	}
	FVector P;
	FVector2D V;
	if (Sample(0.f, P, V))
	{
		SetActorLocationAndRotation(P, FRotator(0.f, V.X, 0.f));
	}
}

void AGhostRunnerActor::Build()
{
	const FLinearColor Cyan = KineticPalette::BladeEdge;
	BodyMID = KineticVisuals::MakeAdditive(this, Cyan, 0.3f, KineticTuning::GhostOpacity);
	EdgeMID = KineticVisuals::MakeAdditive(this, Cyan, 1.2f, KineticTuning::GhostOpacity * 2.f);
	Body = NewObject<USceneComponent>(this, TEXT("GhostBody"));
	Body->SetupAttachment(Root);
	Body->RegisterComponent();
	// Root sits at the capsule centre (player location). Silhouette: torso, head, legs, katana held low.
	KineticVisuals::AddPart(this, Body, EKineticShape::Cylinder, FVector(0.f, 0.f, 12.f), FVector(0.5f, 0.38f, 0.75f), FRotator::ZeroRotator, BodyMID, false, false);
	KineticVisuals::AddPart(this, Body, EKineticShape::Sphere, FVector(0.f, 0.f, 70.f), FVector(0.32f), FRotator::ZeroRotator, BodyMID, false, false);
	KineticVisuals::AddPart(this, Body, EKineticShape::Cylinder, FVector(0.f, -12.f, -55.f), FVector(0.16f, 0.16f, 0.62f), FRotator(0.f, 0.f, 6.f), BodyMID, false, false);
	KineticVisuals::AddPart(this, Body, EKineticShape::Cylinder, FVector(0.f, 12.f, -55.f), FVector(0.16f, 0.16f, 0.62f), FRotator(0.f, 0.f, -6.f), BodyMID, false, false);
	// Visor strip + blade.
	KineticVisuals::AddPart(this, Body, EKineticShape::Cube, FVector(14.f, 0.f, 72.f), FVector(0.06f, 0.26f, 0.05f), FRotator::ZeroRotator, EdgeMID, false, false);
	KineticVisuals::AddPart(this, Body, EKineticShape::Cube, FVector(36.f, 28.f, 0.f), FVector(0.95f, 0.012f, 0.03f), FRotator(-20.f, 10.f, 0.f), EdgeMID, false, false);
	SetActorEnableCollision(false);
}

bool AGhostRunnerActor::Sample(float Time, FVector& OutPos, FVector2D& OutView) const
{
	const int32 N = Track.Positions.Num();
	if (N == 0 || Track.YawPitch.Num() != N)
	{
		return false;
	}
	const float F = FMath::Max(0.f, Time) / FMath::Max(Track.Interval, 0.001f);
	const int32 I0 = FMath::Clamp(FMath::FloorToInt(F), 0, N - 1);
	const int32 I1 = FMath::Min(I0 + 1, N - 1);
	const float A = FMath::Clamp(F - I0, 0.f, 1.f);
	// Big jumps between samples are blinks/teleports: snap instead of sliding through walls.
	const bool bTeleport = FVector::DistSquared(Track.Positions[I0], Track.Positions[I1]) > FMath::Square(600.f);
	OutPos = bTeleport ? (A < 0.5f ? Track.Positions[I0] : Track.Positions[I1]) : FMath::Lerp(Track.Positions[I0], Track.Positions[I1], A);
	const float Yaw = Track.YawPitch[I0].X + FMath::FindDeltaAngleDegrees(Track.YawPitch[I0].X, Track.YawPitch[I1].X) * A;
	OutView = FVector2D(Yaw, FMath::Lerp(Track.YawPitch[I0].Y, Track.YawPitch[I1].Y, A));
	return true;
}

void AGhostRunnerActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AArenaManager* A = Arena.Get();
	const AKineticGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKineticGameMode>() : nullptr;
	const bool bVisible = A && GM && A->IsTimerRunning() && (GM->GetFlow() == EKineticFlow::Playing || GM->GetFlow() == EKineticFlow::Dying || GM->GetFlow() == EKineticFlow::Paused);
	if (!bVisible)
	{
		SetActorHiddenInGame(true);
		return;
	}
	const float T = A->GetArenaTime();
	FVector P;
	FVector2D V;
	if (!Sample(T, P, V))
	{
		SetActorHiddenInGame(true);
		return;
	}
	SetActorLocationAndRotation(P, FRotator(0.f, V.X, 0.f));
	// Fade out when overlapping the player's own camera so the ghost never blocks first-person sightlines.
	float ProximityFade = 1.f;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (const APawn* Pawn = PC->GetPawn())
		{
			const float Dist = FVector::Dist(P, Pawn->GetActorLocation());
			ProximityFade = FMath::Clamp((Dist - 85.f) / 115.f, 0.f, 1.f);
		}
	}
	SetActorHiddenInGame(ProximityFade <= 0.01f);
	if (ProximityFade <= 0.01f)
	{
		return;
	}
	// Finished: fade out after the recorded time; flicker while running.
	const float Done = T > Track.Time ? FMath::Clamp(1.f - (T - Track.Time) / 0.6f, 0.f, 1.f) : 1.f;
	const float Flicker = 0.85f + 0.15f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 23.f);
	KineticVisuals::SetOpacity(BodyMID, KineticTuning::GhostOpacity * Done * Flicker * ProximityFade);
	KineticVisuals::SetOpacity(EdgeMID, KineticTuning::GhostOpacity * 2.f * Done * Flicker * ProximityFade);
}
