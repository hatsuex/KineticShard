#include "Arena/JumpPadActor.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Core/KineticVisuals.h"
#include "Core/KineticTuning.h"
#include "Player/KineticCharacter.h"
#include "FX/KineticFX.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

AJumpPadActor::AJumpPadActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

void AJumpPadActor::BeginPlay()
{
	Super::BeginPlay();
	// Gold = vertical launch pad, cyan = forward ramp (horizontal push dominates).
	const float Horizontal = FVector(Launch.X, Launch.Y, 0.f).Size();
	const FLinearColor PadColor = (Horizontal > Launch.Z * 0.6f) ? KineticPalette::Wallrun : KineticPalette::JumpPad;
	GlowMID = KineticVisuals::MakeGlow(this, PadColor, 8.f);
	UMaterialInstanceDynamic* Dark = KineticVisuals::MakeSurface(this, KineticPalette::Wall, 0.5f);
	UMaterialInstanceDynamic* Haze = KineticVisuals::MakeAdditive(this, PadColor, 0.8f, KineticTuning::JumpPadColumnOpacity);
	UMaterialInstanceDynamic* DotMID = KineticVisuals::MakeAdditive(this, PadColor, 2.5f, 0.55f);

	// Stacked chevrons hinting the launch direction.
	const FVector Dir2D = FVector(Launch.X, Launch.Y, 0.f).GetSafeNormal();
	const float Yaw = Dir2D.IsNearlyZero() ? 0.f : Dir2D.Rotation().Yaw;

	if (UStaticMesh* PadAsset = KineticVisuals::GetAssetMesh(TEXT("SM_JumpPad")))
	{
		// SM_JumpPad chevrons point along local +Y -> Yaw - 90 aligns them with launch direction.
		if (UStaticMeshComponent* PadComp = KineticVisuals::AddStaticMesh(this, Root, PadAsset,
			FVector::ZeroVector, FVector(1.1f), FRotator(0.f, Yaw - 90.f, 0.f), true, true))
		{
			FCyberMaterialOverrides Ov;
			Ov.EmissiveDefault = GlowMID;
			KineticVisuals::ApplyCyberMaterials(PadComp, this, Ov);
		}
		KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 50.f * KineticTuning::JumpPadColumnHeight), FVector(KineticTuning::JumpPadColumnRadius, KineticTuning::JumpPadColumnRadius, KineticTuning::JumpPadColumnHeight), FRotator::ZeroRotator, Haze, false, false);
	}
	else
	{
		KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 6.f), FVector(2.4f, 2.4f, 0.12f), FRotator::ZeroRotator, Dark, true, true);
		KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 12.5f), FVector(1.9f, 1.9f, 0.01f), FRotator::ZeroRotator, GlowMID, false, false);
		KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 13.f), FVector(1.5f, 1.5f, 0.012f), FRotator::ZeroRotator, Dark, false, false);
		KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 50.f * KineticTuning::JumpPadColumnHeight), FVector(KineticTuning::JumpPadColumnRadius, KineticTuning::JumpPadColumnRadius, KineticTuning::JumpPadColumnHeight), FRotator::ZeroRotator, Haze, false, false);
	}

	for (int32 i = 0; i < 3; ++i)
	{
		const float Z = 40.f + i * 45.f;
		UStaticMeshComponent* A = KineticVisuals::AddPart(this, Root, EKineticShape::Cube, FVector(0.f, -22.f, Z), FVector(0.06f, 0.6f, 0.06f), FRotator(0.f, Yaw, 35.f), GlowMID, false, false);
		UStaticMeshComponent* B = KineticVisuals::AddPart(this, Root, EKineticShape::Cube, FVector(0.f, 22.f, Z), FVector(0.06f, 0.6f, 0.06f), FRotator(0.f, Yaw, -35.f), GlowMID, false, false);
		Chevrons.Add(A);
		Chevrons.Add(B);
	}

	// Trajectory preview: small dots along the ballistic arc (player gravity = 1.75x world gravity).
	const float GravZ = (GetWorld() ? GetWorld()->GetGravityZ() : -980.f) * 1.75f;
	for (int32 i = 1; i <= KineticTuning::JumpPadArcDots; ++i)
	{
		const float T = KineticTuning::JumpPadArcSeconds * i / float(KineticTuning::JumpPadArcDots);
		const FVector P = FVector(Launch.X * T, Launch.Y * T, 100.f + Launch.Z * T + 0.5f * GravZ * T * T);
		const float S = FMath::Lerp(0.16f, 0.08f, i / float(KineticTuning::JumpPadArcDots));
		KineticVisuals::AddPart(this, Root, EKineticShape::Sphere, P, FVector(S), FRotator::ZeroRotator, DotMID, false, false);
	}
}

void AJumpPadActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	Cooldown -= DeltaSeconds;
	Flash = FMath::FInterpTo(Flash, 0.f, DeltaSeconds, 5.f);
	KineticVisuals::SetStrength(GlowMID, 7.f + 3.f * FMath::Sin(Age * 4.f) + Flash * 30.f);
	for (int32 i = 0; i < Chevrons.Num(); ++i)
	{
		if (IsValid(Chevrons[i]))
		{
			FVector L = Chevrons[i]->GetRelativeLocation();
			L.Z = 40.f + (i / 2) * 45.f + FMath::Fmod(Age * 60.f, 45.f);
			Chevrons[i]->SetRelativeLocation(L);
		}
	}
	if (Cooldown > 0.f)
	{
		return;
	}
	AKineticCharacter* Player = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!IsValid(Player) || !Player->IsAlive())
	{
		return;
	}
	const FVector P = Player->GetActorLocation();
	const FVector L = GetActorLocation();
	const float Above = P.Z - L.Z;
	if (FVector::Dist2D(P, L) < 130.f && Above > -20.f && Above < 200.f && Player->GetVelocity().Z < 600.f)
	{
		Cooldown = 0.35f;
		Flash = 1.f;
		Player->ApplyLaunch(Launch);
		UKineticAudioSubsystem::Play(this, EKineticSFX::JumpPad, L);
		AKineticFX::SpawnRing(GetWorld(), L + FVector(0.f, 0.f, 20.f), KineticPalette::JumpPad, 260.f, 0.3f);
	}
}
