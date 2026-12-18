#include "Arena/BlinkAnchorActor.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Core/KineticTrace.h"
#include "Core/KineticVisuals.h"
#include "FX/KineticFX.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "Player/KineticCharacter.h"
#include "Core/KineticTuning.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

ABlinkAnchorActor::ABlinkAnchorActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

void ABlinkAnchorActor::BeginPlay()
{
	Super::BeginPlay();
	GlowMID = KineticVisuals::MakeGlow(this, KineticPalette::Wallrun, 6.f);
	HaloMID = KineticVisuals::MakeAdditive(this, KineticPalette::Wallrun, 1.5f, 0.3f);
	UMaterialInstanceDynamic* Shell = KineticVisuals::MakeSurface(this, FLinearColor(0.02f, 0.08f, 0.1f), 0.2f, KineticPalette::Wallrun, 0.6f, 60.f);

	Spinner = NewObject<USceneComponent>(this);
	Spinner->SetupAttachment(Root);
	Spinner->RegisterComponent();
	if (UStaticMesh* AnchorAsset = KineticVisuals::GetAssetMesh(TEXT("SM_BlinkAnchor")))
	{
		// Solid crystal is WorldStatic so the thrown katana's wall trace sticks into it.
		Crystal = KineticVisuals::AddStaticMesh(this, Spinner, AnchorAsset, FVector::ZeroVector, FVector(0.95f), FRotator::ZeroRotator, true, true);
		if (Crystal)
		{
			Crystal->SetCollisionObjectType(ECC_WorldStatic);
			FCyberMaterialOverrides Ov;
			Ov.EmissiveDefault = GlowMID;
			KineticVisuals::ApplyCyberMaterials(Crystal, this, Ov);
		}
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector::ZeroVector, FVector(0.95f), FRotator(35.f, 0.f, 45.f), HaloMID, false, false);
	}
	else
	{
		// The solid crystal is WorldStatic so the katana's wall trace sticks into it.
		Crystal = KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector::ZeroVector, FVector(0.7f), FRotator(35.f, 0.f, 45.f), Shell, true, true);
		if (Crystal)
		{
			Crystal->SetCollisionObjectType(ECC_WorldStatic);
		}
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector::ZeroVector, FVector(0.45f), FRotator(35.f, 0.f, 45.f), GlowMID, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector::ZeroVector, FVector(0.95f), FRotator(35.f, 0.f, 45.f), HaloMID, false, false);
	}
	// Thin tether to nothing: a faint light column so anchors read from far away.
	KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, -260.f), FVector(0.04f, 0.04f, 4.6f), FRotator::ZeroRotator, HaloMID, false, false);
}

void ABlinkAnchorActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	Flash = FMath::FInterpTo(Flash, 0.f, DeltaSeconds, 5.f);
	if (IsValid(Spinner))
	{
		Spinner->SetRelativeRotation(FRotator(0.f, Age * (bHasKatana ? 10.f : 45.f), 0.f));
		Spinner->SetRelativeLocation(FVector(0.f, 0.f, 12.f * FMath::Sin(Age * 1.7f)));
	}
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Age * 3.f);
	// Aim highlight: the crosshair ray passes within the magnet radius while the katana is in hand.
	bool bAimed = false;
	if (!bHasKatana)
	{
		const AKineticCharacter* P = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
		if (P && P->IsAlive() && P->IsKatanaInHand())
		{
			const FVector Eye = P->GetViewLocation();
			const FVector Dir = P->GetControlRotation().Vector();
			const FVector V = GetActorLocation() - Eye;
			const float Along = FVector::DotProduct(V, Dir);
			bAimed = Along > 0.f && Along < KineticTuning::ThrowMaxDistance && (V - Dir * Along).Size() < KineticTuning::AnchorAimHighlightRadius;
		}
	}
	AimGlow = FMath::FInterpTo(AimGlow, bAimed ? 1.f : 0.f, DeltaSeconds, 14.f);
	KineticVisuals::SetStrength(GlowMID, (bHasKatana ? 18.f : 6.f) + 6.f * Pulse + Flash * 40.f + AimGlow * KineticTuning::AnchorAimGlowStrength);
	KineticVisuals::SetOpacity(HaloMID, 0.2f + 0.15f * Pulse + Flash * 0.5f + AimGlow * 0.35f);
	if (IsValid(Spinner))
	{
		Spinner->SetRelativeScale3D(FVector(1.f + 0.18f * AimGlow));
	}
}

void ABlinkAnchorActor::NotifyKatanaStuck(bool bStuck)
{
	bHasKatana = bStuck;
	if (bStuck)
	{
		Flash = 1.f;
		AKineticFX::SpawnRing(GetWorld(), GetActorLocation(), KineticPalette::Wallrun, 220.f, 0.3f);
	}
}

void ABlinkAnchorActor::NotifyBlinked()
{
	Flash = 1.f;
	bHasKatana = false;
	AKineticFX::SpawnRing(GetWorld(), GetActorLocation(), KineticPalette::Wallrun, 420.f, 0.35f);
	AKineticFX::SpawnSpark(GetWorld(), GetActorLocation(), KineticPalette::Wallrun, 1.5f);
}

ABlinkAnchorActor* ABlinkAnchorActor::FindAlongSegment(const UWorld* World, const FVector& From, const FVector& To, float Radius)
{
	if (!World)
	{
		return nullptr;
	}
	ABlinkAnchorActor* Best = nullptr;
	float BestAlong = TNumericLimits<float>::Max();
	for (TActorIterator<ABlinkAnchorActor> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const FVector P = It->GetActorLocation();
		if (KineticTrace::PointSegmentDistance(P, From, To) > Radius)
		{
			continue;
		}
		const float Along = FVector::DistSquared(P, From);
		if (Along < BestAlong)
		{
			BestAlong = Along;
			Best = *It;
		}
	}
	return Best;
}
