#include "Cards/ShardPickupActor.h"
#include "Cards/CardInventoryComponent.h"
#include "Player/KineticCharacter.h"
#include "Core/KineticVisuals.h"
#include "FX/KineticFX.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

AShardPickupActor::AShardPickupActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
	SetCanBeDamaged(false);
	Tags.Add(TEXT("KineticPickup"));
}

AShardPickupActor* AShardPickupActor::SpawnPickup(UWorld* World, const FVector& Location, ECardType Card, bool bInDropped)
{
	if (!World || Card == ECardType::None)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.bDeferConstruction = true;
	AShardPickupActor* P = World->SpawnActor<AShardPickupActor>(AShardPickupActor::StaticClass(), Location, FRotator::ZeroRotator, Params);
	if (P)
	{
		P->CardType = Card;
		P->bDropped = bInDropped;
		UGameplayStatics::FinishSpawningActor(P, FTransform(Location));
	}
	return P;
}

void AShardPickupActor::BeginPlay()
{
	Super::BeginPlay();
	BaseLocation = GetActorLocation();
	Build();
}

void AShardPickupActor::Build()
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;
	const FLinearColor Color = KineticPalette::CardColor(CardType);
	GlowMID = KineticVisuals::MakeGlow(this, Color, 10.f);
	UMaterialInstanceDynamic* Shell = KineticVisuals::MakeAdditive(this, Color, 2.f, 0.6f);
	UMaterialInstanceDynamic* Dark = KineticVisuals::MakeSurface(this, FLinearColor(0.02f, 0.02f, 0.025f), 0.2f, Color, 0.4f, 9999.f);

	Spinner = NewObject<USceneComponent>(this, TEXT("Spinner"));
	Spinner->SetupAttachment(Root);
	Spinner->RegisterComponent();

	// Prefer SM_SoulCard_3D data card mesh; fall back to procedural primitives if missing.
	if (UStaticMesh* CardAsset = KineticVisuals::GetAssetMesh(TEXT("SM_SoulCard_3D")))
	{
		if (UStaticMeshComponent* CardComp = KineticVisuals::AddStaticMesh(this, Spinner, CardAsset,
			FVector::ZeroVector, FVector(2.6f), FRotator(0.f, 90.f, 0.f), false, false))
		{
			FCyberMaterialOverrides Ov;
			Ov.EmissiveDefault = GlowMID;
			KineticVisuals::ApplyCyberMaterials(CardComp, this, Ov);
		}
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector::ZeroVector, FVector(0.55f, 0.55f, 0.55f), FRotator(45.f, 0.f, 45.f), Shell, false, false);
	}
	else
	{
		// Card silhouette fallback: thin dark slab with glowing frame & glyph bar, inside a diamond shell.
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector::ZeroVector, FVector(0.03f, 0.36f, 0.52f), FRotator::ZeroRotator, Dark, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector(0.f, 0.f, 24.f), FVector(0.035f, 0.38f, 0.03f), FRotator::ZeroRotator, GlowMID, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector(0.f, 0.f, -24.f), FVector(0.035f, 0.38f, 0.03f), FRotator::ZeroRotator, GlowMID, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector(0.f, 17.f, 0.f), FVector(0.035f, 0.03f, 0.5f), FRotator::ZeroRotator, GlowMID, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector(0.f, -17.f, 0.f), FVector(0.035f, 0.03f, 0.5f), FRotator::ZeroRotator, GlowMID, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector::ZeroVector, FVector(0.04f, 0.12f, 0.12f), FRotator(0.f, 0.f, 45.f), GlowMID, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector::ZeroVector, FVector(0.5f, 0.5f, 0.5f), FRotator(45.f, 0.f, 45.f), Shell, false, false);
	}
	// Ground marker ring
	KineticVisuals::AddPart(this, Root, EKineticShape::Cylinder, FVector(0.f, 0.f, -70.f), FVector(0.7f, 0.7f, 0.01f), FRotator::ZeroRotator, Shell, false, false);
}

void AShardPickupActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (IsValid(Spinner))
	{
		Spinner->SetRelativeRotation(FRotator(0.f, Age * 120.f, 0.f));
		Spinner->SetRelativeLocation(FVector(0.f, 0.f, FMath::Sin(Age * 2.6f) * 10.f));
	}
	if (bDropped && Age < 0.4f)
	{
		// Pop up out of the shattered enemy.
		SetActorLocation(BaseLocation + FVector(0.f, 0.f, FMath::Sin(Age / 0.4f * PI * 0.5f) * 60.f));
	}
	KineticVisuals::SetStrength(GlowMID, 8.f + FMath::Sin(Age * 6.f) * 3.f);

	AKineticCharacter* Player = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!IsValid(Player) || !Player->IsAlive() || Player->IsHidden() || Age < 0.15f)
	{
		return;
	}
	const FVector P = Player->GetActorLocation();
	const FVector L = GetActorLocation();
	const float DZ = FMath::Abs(P.Z - L.Z);
	if (FVector::Dist2D(P, L) > CollectRadius || DZ > 150.f)
	{
		return;
	}
	UCardInventoryComponent* Inv = Player->GetCards();
	if (!IsValid(Inv))
	{
		return;
	}
	if (Inv->AddCard(CardType))
	{
		AKineticFX::SpawnPillar(GetWorld(), L - FVector(0.f, 0.f, 80.f), KineticPalette::CardColor(CardType), 600.f, 0.35f);
		AKineticFX::SpawnSpark(GetWorld(), L, KineticPalette::CardColor(CardType), 1.5f);
		Player->AddFOVKick(2.f);
		Destroy();
	}
	else if (Age - FullFlashTime > 0.6f)
	{
		FullFlashTime = Age;
		Inv->NotifyFull();
	}
}
