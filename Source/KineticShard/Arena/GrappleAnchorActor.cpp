#include "Arena/GrappleAnchorActor.h"
#include "Core/KineticVisuals.h"
#include "Player/KineticCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

AGrappleAnchorActor::AGrappleAnchorActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
	Tags.Add(TEXT("GrappleTarget"));
	Tags.Add(TEXT("GrappleAnchor"));
}

void AGrappleAnchorActor::BeginPlay()
{
	Super::BeginPlay();
	GlowMID = KineticVisuals::MakeGlow(this, KineticPalette::Grapple, 9.f);
	ShellMID = KineticVisuals::MakeAdditive(this, KineticPalette::Grapple, 1.5f, 0.45f);
	UMaterialInstanceDynamic* Dark = KineticVisuals::MakeSurface(this, KineticPalette::Wall, 0.4f);

	Spinner = NewObject<USceneComponent>(this, TEXT("Spinner"));
	Spinner->SetupAttachment(Root);
	Spinner->RegisterComponent();
	if (UStaticMesh* GrappleAsset = KineticVisuals::GetAssetMesh(TEXT("SM_GrappleAnchor")))
	{
		if (UStaticMeshComponent* Comp = KineticVisuals::AddStaticMesh(this, Spinner, GrappleAsset,
			FVector::ZeroVector, FVector(1.05f), FRotator::ZeroRotator, false, true))
		{
			FCyberMaterialOverrides Ov;
			Ov.EmissiveDefault = GlowMID;
			KineticVisuals::ApplyCyberMaterials(Comp, this, Ov);
		}
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector::ZeroVector, FVector(0.78f), FRotator(45.f, 45.f, 0.f), ShellMID, false, false);
	}
	else
	{
		// Elongated diamond (octahedron-like) fallback from two rotated cubes.
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector::ZeroVector, FVector(0.42f, 0.42f, 0.42f), FRotator(45.f, 0.f, 45.f), GlowMID, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector::ZeroVector, FVector(0.75f, 0.75f, 0.75f), FRotator(45.f, 45.f, 0.f), ShellMID, false, false);
		// Dark clamp rings
		KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector::ZeroVector, FVector(1.1f, 1.1f, 0.03f), FRotator::ZeroRotator, Dark, false, false);
		KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector::ZeroVector, FVector(1.15f, 1.15f, 0.012f), FRotator::ZeroRotator, GlowMID, false, false);
	}
	// Thin hanging cable for readability against the sky.
	KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, 1600.f), FVector(0.03f, 0.03f, 32.f), FRotator::ZeroRotator, Dark, false, false);
}

void AGrappleAnchorActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (IsValid(Spinner))
	{
		Spinner->SetRelativeRotation(FRotator(0.f, Age * 90.f, 0.f));
	}

	bTargeted = false;
	if (const AKineticCharacter* Player = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const FVector To = GetActorLocation() - Player->GetViewLocation();
		const float Dist = To.Size();
		bTargeted = Dist < 3800.f && FVector::DotProduct(To / FMath::Max(Dist, 1.f), Player->GetViewDirection()) > FMath::Cos(FMath::DegreesToRadians(14.f));
	}
	KineticVisuals::SetStrength(GlowMID, bTargeted ? 22.f + 6.f * FMath::Sin(Age * 14.f) : 9.f);
	KineticVisuals::SetOpacity(ShellMID, bTargeted ? 0.85f : 0.4f);
}
