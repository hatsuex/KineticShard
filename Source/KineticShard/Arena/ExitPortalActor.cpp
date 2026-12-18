#include "Arena/ExitPortalActor.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Core/KineticVisuals.h"
#include "Core/KineticGameMode.h"
#include "Player/KineticCharacter.h"
#include "FX/KineticFX.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

namespace
{
	constexpr float PortalRadius = 170.f;
	constexpr float PortalCenterZ = 230.f;
}

AExitPortalActor::AExitPortalActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
	Tags.Add(TEXT("KineticPortal"));
}

void AExitPortalActor::BeginPlay()
{
	Super::BeginPlay();
	Build();
}

void AExitPortalActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(AmbientAudio))
	{
		AmbientAudio->Stop();
		AmbientAudio = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AExitPortalActor::Build()
{
	FrameMID = KineticVisuals::MakeGlow(this, KineticPalette::PortalLocked, 8.f);
	CoreMID = KineticVisuals::MakePortalVFX(this, KineticPalette::PortalLocked, 3.8f, 0.5f);
	BeamMID = KineticVisuals::MakeAdditive(this, KineticPalette::PortalLocked, 1.f, 0.25f);
	UMaterialInstanceDynamic* Dark = KineticVisuals::MakeSurface(this, KineticPalette::Wall, 0.6f);

	if (UStaticMesh* PortalAsset = KineticVisuals::GetAssetMesh(TEXT("SM_Portal_Ring")))
	{
		// SM_Portal_Ring opens along Y -> Yaw=90 aligns the pass-through opening along actor X.
		if (UStaticMeshComponent* PortalComp = KineticVisuals::AddStaticMesh(this, Root, PortalAsset,
			FVector::ZeroVector, FVector(1.08f), FRotator(0.f, 90.f, 0.f), true, true))
		{
			FCyberMaterialOverrides Ov;
			Ov.EmissiveDefault = FrameMID;
			KineticVisuals::ApplyCyberMaterials(PortalComp, this, Ov);
		}
	}
	else
	{
		// Base slab + two brutalist pylons fallback
		KineticVisuals::AddPart(this, Root, EKineticShape::Cube, FVector(0.f, 0.f, 10.f), FVector(1.4f, 4.6f, 0.2f), FRotator::ZeroRotator, Dark, true, true);
		KineticVisuals::AddPart(this, Root, EKineticShape::Cube, FVector(0.f, 205.f, 230.f), FVector(0.7f, 0.5f, 4.4f), FRotator::ZeroRotator, Dark, true, true);
		KineticVisuals::AddPart(this, Root, EKineticShape::Cube, FVector(0.f, -205.f, 230.f), FVector(0.7f, 0.5f, 4.4f), FRotator::ZeroRotator, Dark, true, true);
		KineticVisuals::AddPart(this, Root, EKineticShape::Cube, FVector(0.f, 0.f, 470.f), FVector(0.7f, 4.6f, 0.4f), FRotator::ZeroRotator, Dark, true, true);
		KineticVisuals::AddPart(this, Root, EKineticShape::Cube, FVector(36.f, 0.f, 446.f), FVector(0.03f, 3.6f, 0.05f), FRotator::ZeroRotator, FrameMID, false, false);
		KineticVisuals::AddPart(this, Root, EKineticShape::Cube, FVector(-36.f, 0.f, 446.f), FVector(0.03f, 3.6f, 0.05f), FRotator::ZeroRotator, FrameMID, false, false);
	}

	// Rotating inner energy ring + energy disc + sky beacon landmark.
	Ring = NewObject<USceneComponent>(this, TEXT("Ring"));
	Ring->SetupAttachment(Root);
	Ring->SetRelativeLocation(FVector(0.f, 0.f, PortalCenterZ));
	Ring->RegisterComponent();
	const int32 Segments = 20;
	const float InnerR = KineticVisuals::GetAssetMesh(TEXT("SM_Portal_Ring")) ? 142.f : PortalRadius;
	for (int32 i = 0; i < Segments; ++i)
	{
		const float A = (i / static_cast<float>(Segments)) * 2.f * PI;
		const FVector P(0.f, FMath::Cos(A) * InnerR, FMath::Sin(A) * InnerR);
		const float Len = (i % 2 == 0) ? 0.36f : 0.2f;
		KineticVisuals::AddPart(this, Ring, EKineticShape::Cube, P, FVector(0.06f, 0.08f, Len), FRotator(0.f, 0.f, -FMath::RadiansToDegrees(A)), FrameMID, false, false);
	}
	// Inner flow-distorted energy vortex disc (facing through the portal opening along actor X)
	Core = KineticVisuals::AddPart(this, Root, EKineticShape::Plane, FVector(0.f, 0.f, PortalCenterZ), FVector(2.95f, 2.95f, 1.f), FRotator(90.f, 0.f, 0.f), CoreMID, false, false);
	// Sky beam (visible landmark across the arena)
	KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 3000.f), FVector(0.5f, 0.5f, 50.f), FRotator::ZeroRotator, BeamMID, false, false);
	ApplyColors();
}

void AExitPortalActor::ApplyColors()
{
	const FLinearColor C = bIsOpen ? KineticPalette::PortalOpen : KineticPalette::PortalLocked;
	KineticVisuals::SetColor(FrameMID, C);
	KineticVisuals::SetColor(CoreMID, C);
	KineticVisuals::SetColor(BeamMID, C);
	KineticVisuals::SetStrength(FrameMID, bIsOpen ? 14.f : 7.f);
	KineticVisuals::SetOpacity(CoreMID, bIsOpen ? 0.9f : 0.25f);
	KineticVisuals::SetOpacity(BeamMID, bIsOpen ? 0.6f : 0.12f);
}

void AExitPortalActor::SetOpen(bool bOpen)
{
	if (bIsOpen == bOpen)
	{
		return;
	}
	bIsOpen = bOpen;
	bTriggered = false;
	OpenTime = Age;
	ApplyColors();
	if (bOpen)
	{
		AKineticFX::SpawnPillar(GetWorld(), GetActorLocation(), KineticPalette::PortalOpen, 2400.f, 0.8f);
		AKineticFX::SpawnRing(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 20.f), KineticPalette::PortalOpen, 700.f, 0.6f);
		if (!IsValid(AmbientAudio))
		{
			AmbientAudio = UKineticAudioSubsystem::StartWorldLoop(this, EKineticSFX::PortalAmbientLoop, Root, FVector(0.f, 0.f, PortalCenterZ));
		}
	}
	else if (IsValid(AmbientAudio))
	{
		AmbientAudio->FadeOut(0.2f, 0.f);
		AmbientAudio = nullptr;
	}
}

void AExitPortalActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (IsValid(Ring))
	{
		Ring->SetRelativeRotation(FRotator(0.f, 0.f, Age * (bIsOpen ? 90.f : 20.f)));
	}
	if (bIsOpen)
	{
		const float Pulse = 0.5f + 0.5f * FMath::Sin(Age * 5.f);
		KineticVisuals::SetOpacity(CoreMID, 0.7f + 0.3f * Pulse);
		if (IsValid(Core))
		{
			const float Grow = FMath::Clamp((Age - OpenTime) / 0.4f, 0.f, 1.f);
			Core->SetRelativeScale3D(FVector(3.15f * (0.95f + 0.05f * Pulse) * Grow + 0.01f, 3.15f * (0.95f + 0.05f * Pulse) * Grow + 0.01f, 1.f));
		}
	}
	if (!bIsOpen || bTriggered)
	{
		return;
	}
	AKineticCharacter* Player = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!IsValid(Player) || !Player->IsAlive())
	{
		return;
	}
	const FVector Center = GetActorLocation() + FVector(0.f, 0.f, PortalCenterZ);
	const FVector P = Player->GetActorLocation();
	// Generous trigger volume: a box around the gate, deep enough that high speed can't skip it.
	const FVector Local = GetActorTransform().InverseTransformPosition(P);
	if (FMath::Abs(Local.X) < 140.f && FMath::Abs(Local.Y) < 220.f && Local.Z > -40.f && Local.Z < 480.f)
	{
		bTriggered = true;
		if (AKineticGameMode* GM = GetWorld()->GetAuthGameMode<AKineticGameMode>())
		{
			GM->OnPortalEntered();
		}
	}
	(void)Center;
}
