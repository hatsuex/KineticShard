#include "Arena/LaserGateActor.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Core/KineticTrace.h"
#include "Core/KineticTuning.h"
#include "Core/KineticVisuals.h"
#include "FX/KineticFX.h"
#include "Player/KineticCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

// ---------------------------------------------------------------------------------------------------------
// Gate
// ---------------------------------------------------------------------------------------------------------
ALaserGateActor::ALaserGateActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

void ALaserGateActor::Setup(const FVector& InA, const FVector& InB, float InHeight)
{
	A = InA;
	B = InB;
	Height = InHeight;
	SetActorLocation(A);
	BeamMID = KineticVisuals::MakeAdditive(this, KineticPalette::Hazard, 2.5f, 0.7f);
	CoreMID = KineticVisuals::MakeGlow(this, FLinearColor(1.f, 0.45f, 0.4f), 14.f);
	LampMID = KineticVisuals::MakeGlow(this, KineticPalette::Hazard, 10.f);
	UMaterialInstanceDynamic* Post = KineticVisuals::MakeSurface(this, KineticPalette::Wall, 0.55f);

	const FVector Span = B - A;
	const float Len = Span.Size2D();
	const float Yaw = Span.Rotation().Yaw;
	UStaticMesh* PylonAsset = KineticVisuals::GetAssetMesh(TEXT("SM_LaserGate_Pylon"));
	const FVector Bases[2] = { A, B };
	for (int32 Idx = 0; Idx < 2; ++Idx)
	{
		const FVector Rel = Bases[Idx] - A;
		if (PylonAsset)
		{
			// Emitter ports face local +Y: pylon A faces +Span (Yaw - 90), pylon B faces -Span (Yaw + 90).
			const float PostYaw = (Idx == 0) ? (Yaw - 90.f) : (Yaw + 90.f);
			const float ZScale = (Height + 40.f) / 323.f;
			if (UStaticMeshComponent* Pylon = KineticVisuals::AddStaticMesh(this, Root, PylonAsset,
				Rel, FVector(1.f, 1.f, ZScale), FRotator(0.f, PostYaw, 0.f), true, true))
			{
				FCyberMaterialOverrides Ov;
				Ov.EmissiveDefault = LampMID;
				KineticVisuals::ApplyCyberMaterials(Pylon, this, Ov);
			}
		}
		else
		{
			KineticVisuals::AddPart(this, Root, EKineticShape::Cube, Rel + FVector(0.f, 0.f, (Height + 40.f) * 0.5f), FVector(0.4f, 0.4f, (Height + 40.f) / 100.f), FRotator(0.f, Yaw, 0.f), Post, true, true);
			KineticVisuals::AddPart(this, Root, EKineticShape::Cube, Rel + FVector(0.f, 0.f, Height + 46.f), FVector(0.46f, 0.46f, 0.1f), FRotator(0.f, Yaw, 0.f), LampMID, false, false);
		}
	}
	const int32 Count = FMath::Max(1, KineticTuning::LaserGateBeams);
	for (int32 i = 0; i < Count; ++i)
	{
		const float Z = 30.f + (Height - 30.f) * (Count == 1 ? 0.5f : i / float(Count - 1));
		const FVector Mid = FVector(Span.X * 0.5f, Span.Y * 0.5f, Z);
		UStaticMeshComponent* Glow = KineticVisuals::AddPart(this, Root, EKineticShape::Cube, Mid, FVector(Len / 100.f, 0.09f, 0.09f), FRotator(0.f, Yaw, 0.f), BeamMID, false, false);
		UStaticMeshComponent* Core = KineticVisuals::AddPart(this, Root, EKineticShape::Cube, Mid, FVector(Len / 100.f, 0.035f, 0.035f), FRotator(0.f, Yaw, 0.f), CoreMID, false, false);
		Beams.Add(Glow);
		Beams.Add(Core);
	}
	HumAudio = UKineticAudioSubsystem::StartWorldLoop(this, EKineticSFX::LaserGateHumLoop, Root, FVector(Span.X * 0.5f, Span.Y * 0.5f, Height * 0.5f));
}

void ALaserGateActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(HumAudio))
	{
		HumAudio->Stop();
		HumAudio = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void ALaserGateActor::ShutDown()
{
	if (!bActive)
	{
		return;
	}
	bActive = false;
	if (IsValid(HumAudio))
	{
		HumAudio->FadeOut(0.2f, 0.f);
		HumAudio = nullptr;
	}
	UWorld* World = GetWorld();
	AKineticFX::SpawnSpark(World, A + FVector(0.f, 0.f, Height + 40.f), KineticPalette::Hazard, 1.4f);
	AKineticFX::SpawnSpark(World, B + FVector(0.f, 0.f, Height + 40.f), KineticPalette::Hazard, 1.4f);
	KineticVisuals::SetColor(LampMID, KineticPalette::Wallrun);
}

void ALaserGateActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (!bActive)
	{
		if (Fade > 0.f)
		{
			Fade = FMath::Max(0.f, Fade - DeltaSeconds / KineticTuning::LaserGateShutdownFade);
			KineticVisuals::SetOpacity(BeamMID, 0.7f * Fade);
			KineticVisuals::SetStrength(CoreMID, 14.f * Fade);
			if (Fade <= 0.f)
			{
				for (UStaticMeshComponent* C : Beams)
				{
					if (IsValid(C))
					{
						C->SetVisibility(false);
					}
				}
			}
		}
		return;
	}
	const float Flicker = 0.85f + 0.15f * FMath::Sin(Age * 37.f) * FMath::Sin(Age * 11.f);
	KineticVisuals::SetOpacity(BeamMID, 0.7f * Flicker);

	AKineticCharacter* Player = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!IsValid(Player) || !Player->IsAlive() || Player->IsInvulnerable())
	{
		return;
	}
	// Lethal band: the player's capsule axis against each beam segment.
	const FVector P = Player->GetActorLocation();
	const float Lowest = FMath::Min(A.Z, B.Z) + 30.f - 90.f;
	const float Highest = FMath::Max(A.Z, B.Z) + Height + 90.f;
	if (P.Z < Lowest || P.Z > Highest)
	{
		return;
	}
	const float D2 = KineticTrace::PointSegmentDistance(FVector(P.X, P.Y, 0.f), FVector(A.X, A.Y, 0.f), FVector(B.X, B.Y, 0.f));
	if (D2 < KineticTuning::LaserGateThickness)
	{
		AKineticFX::SpawnSpark(GetWorld(), P, KineticPalette::Hazard, 1.5f);
		Player->Kill(GetMidPoint(), EKillSource::Katana, TEXT("LASER GATE  (HIT ITS CYAN SWITCH)"));
	}
}

// ---------------------------------------------------------------------------------------------------------
// Switch
// ---------------------------------------------------------------------------------------------------------
AEnergySwitchActor::AEnergySwitchActor()
{
}

float AEnergySwitchActor::GetStrikeRadius() const
{
	return KineticTuning::SwitchStrikeRadius;
}

void AEnergySwitchActor::BeginPlay()
{
	Super::BeginPlay();
	GlowMID = KineticVisuals::MakeGlow(this, KineticPalette::Wallrun, 10.f);
	RingMID = KineticVisuals::MakeAdditive(this, KineticPalette::Wallrun, 2.f, 0.45f);
	UMaterialInterface* Post = KineticVisuals::GetPBRMaterial(EKineticPBR::CarbonMetal);
	if (!Post)
	{
		Post = KineticVisuals::MakeSurface(this, KineticPalette::Wall, 0.55f);
	}
	KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 35.f), FVector(0.35f, 0.35f, 0.7f), FRotator::ZeroRotator, Post, true, true);
	KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 72.f), FVector(0.5f, 0.5f, 0.04f), FRotator::ZeroRotator, GlowMID, false, false);
	Spinner = NewObject<USceneComponent>(this);
	Spinner->SetupAttachment(Root);
	Spinner->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
	Spinner->RegisterComponent();
	if (UStaticMesh* SwitchAsset = KineticVisuals::GetAssetMesh(TEXT("SM_SwitchNode")))
	{
		// Mount two back-to-back SM_SwitchNode units so the glowing cyan strike button reads cleanly from 360 degrees.
		FCyberMaterialOverrides Ov;
		Ov.EmissiveDefault = GlowMID;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (UStaticMeshComponent* NodeComp = KineticVisuals::AddStaticMesh(this, Spinner, SwitchAsset,
				FVector::ZeroVector, FVector(0.85f), FRotator(0.f, Side * 180.f, 0.f), false, true))
			{
				KineticVisuals::ApplyCyberMaterials(NodeComp, this, Ov);
			}
		}
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cylinder, FVector::ZeroVector, FVector(1.1f, 1.1f, 0.01f), FRotator(90.f, 0.f, 0.f), RingMID, false, false);
	}
	else
	{
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector::ZeroVector, FVector(0.38f), FRotator(45.f, 0.f, 45.f), GlowMID, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cylinder, FVector::ZeroVector, FVector(1.2f, 1.2f, 0.01f), FRotator(90.f, 0.f, 0.f), RingMID, false, false);
	}
}

void AEnergySwitchActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (IsValid(Spinner))
	{
		Spinner->SetRelativeRotation(FRotator(0.f, Age * (bSpent ? 20.f : 120.f), 0.f));
		Spinner->SetRelativeLocation(FVector(0.f, 0.f, 110.f + 8.f * FMath::Sin(Age * 2.f)));
	}
	if (!bSpent)
	{
		KineticVisuals::SetStrength(GlowMID, 8.f + 6.f * (0.5f + 0.5f * FMath::Sin(Age * 6.f)));
	}
}

bool AEnergySwitchActor::OnStruck(const FKineticHit& Hit)
{
	if (bSpent)
	{
		return false;
	}
	bSpent = true;
	KineticVisuals::SetColor(GlowMID, KineticPalette::Trim);
	KineticVisuals::SetStrength(GlowMID, 1.5f);
	KineticVisuals::SetOpacity(RingMID, 0.08f);
	AKineticFX::SpawnRing(GetWorld(), GetStrikePoint(), KineticPalette::Wallrun, 320.f, 0.35f);
	AKineticFX::SpawnSpark(GetWorld(), GetStrikePoint(), KineticPalette::Wallrun, 1.4f);
	UKineticAudioSubsystem::Play(this, EKineticSFX::SwitchHit, GetStrikePoint());
	if (ALaserGateActor* G = Gate.Get())
	{
		G->ShutDown();
		AKineticFX::SpawnBeam(GetWorld(), GetStrikePoint(), G->GetMidPoint(), KineticPalette::Wallrun, 6.f, 0.35f);
	}
	if (AKineticCharacter* Player = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Player->AddTrauma(0.12f);
	}
	return true;
}
