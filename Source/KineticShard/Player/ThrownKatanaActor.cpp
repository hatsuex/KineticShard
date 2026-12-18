#include "Player/ThrownKatanaActor.h"
#include "Arena/BlinkAnchorActor.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Player/KineticCharacter.h"
#include "Enemies/BaseEnemy.h"
#include "Core/KineticCombat.h"
#include "Core/KineticVisuals.h"
#include "Core/KineticTuning.h"
#include "FX/KineticFX.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "EngineUtils.h"

namespace
{
	/** Smallest sideways offset of a live enemy from the blade's line ahead (Max if none): the anchor magnet only
	 *  yields to an enemy the throw is aimed at more precisely than at the crystal. */
	float ThrowLineEnemyOffset(UWorld* World, const FVector& From, const FVector& Dir, float MaxDistance, float Width)
	{
		float Best = TNumericLimits<float>::Max();
		for (TActorIterator<ABaseEnemy> It(World); It; ++It)
		{
			const ABaseEnemy* E = *It;
			if (!IsValid(E) || E->IsDead())
			{
				continue;
			}
			const FVector V = E->GetAimPoint() - From;
			const float Along = FVector::DotProduct(V, Dir);
			const float Off = (V - Dir * Along).Size();
			if (Along > 0.f && Along < MaxDistance && Off < Width + E->GetHitRadiusBonus() + 50.f)
			{
				Best = FMath::Min(Best, FMath::Max(0.f, Off - E->GetHitRadiusBonus()));
			}
		}
		return Best;
	}
}

AThrownKatanaActor::AThrownKatanaActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

AThrownKatanaActor* AThrownKatanaActor::Throw(AKineticCharacter* InOwner, const FVector& Start, const FVector& Direction, bool bInBreaksShields)
{
	UWorld* World = IsValid(InOwner) ? InOwner->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Dir = Direction.GetSafeNormal();
	AThrownKatanaActor* K = World->SpawnActor<AThrownKatanaActor>(AThrownKatanaActor::StaticClass(), Start, Dir.Rotation(), P);
	if (!K)
	{
		return nullptr;
	}
	K->OwnerChar = InOwner;
	K->TravelDir = Dir;
	K->Velocity = Dir * KineticTuning::ThrowSpeed * (IsValid(InOwner) ? InOwner->ThrowSpeedMultiplier : 1.f);
	K->bBreaksShields = bInBreaksShields;
	K->Build();
	return K;
}

void AThrownKatanaActor::Build()
{
	UMaterialInstanceDynamic* Steel = KineticVisuals::MakeSurface(this, FLinearColor(0.055f, 0.064f, 0.078f), 0.32f, KineticPalette::BladeEdge, 0.05f, 9999.f);
	if (Steel)
	{
		Steel->SetScalarParameterValue(TEXT("Metallic"), 0.78f);
		Steel->SetScalarParameterValue(TEXT("SeamDarken"), 1.f);
	}
	UMaterialInstanceDynamic* Wrap = KineticVisuals::MakeSurface(this, FLinearColor(0.014f, 0.015f, 0.018f), 0.76f, FLinearColor::Black, 0.f, 9999.f);
	if (Wrap)
	{
		Wrap->SetScalarParameterValue(TEXT("Metallic"), 0.08f);
		Wrap->SetScalarParameterValue(TEXT("SeamDarken"), 1.f);
	}
	EdgeMID = KineticVisuals::MakeGlow(this, KineticPalette::BladeEdge, 9.f);
	StreakMID = KineticVisuals::MakeAdditive(this, KineticPalette::BladeEdge, 2.f, 0.45f);
	MarkerMID = KineticVisuals::MakeAdditive(this, KineticPalette::Wallrun, 1.4f, 0.f);

	Spinner = NewObject<USceneComponent>(this, TEXT("Spinner"));
	Spinner->SetupAttachment(Root);
	Spinner->RegisterComponent();

	// Prefer SM_KineticKatana; fall back to procedural primitives if the asset is absent.
	if (UStaticMesh* KatanaMesh = KineticVisuals::GetKatanaMesh())
	{
		// Map mesh +Z (blade) -> Spinner +X, mesh +Y (cutting edge) -> Spinner +Z. Slightly oversized (1.22x) for readability.
		const FRotator MeshRot = FRotationMatrix::MakeFromYZ(FVector::UpVector, FVector::ForwardVector).Rotator();
		if (UStaticMeshComponent* KatanaComp = KineticVisuals::AddStaticMesh(this, Spinner, KatanaMesh,
			FVector(-15.5f, 0.f, 0.f), FVector(1.22f), MeshRot, false, false))
		{
			KatanaComp->SetMaterial(0, Steel);
			KatanaComp->SetMaterial(1, Wrap);
			KatanaComp->SetMaterial(2, EdgeMID);
		}
	}
	else
	{
		// Blade along local +X, guard at origin (spin pivot), handle along -X. Slightly oversized for readability.
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector(48.f, 0.f, 0.f), FVector(0.95f, 0.012f, 0.05f), FRotator::ZeroRotator, Steel, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector(48.f, 0.f, 2.8f), FVector(0.95f, 0.007f, 0.007f), FRotator::ZeroRotator, EdgeMID, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector(98.f, 0.f, 1.2f), FVector(0.08f, 0.012f, 0.035f), FRotator(-30.f, 0.f, 0.f), Steel, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cube, FVector(0.f, 0.f, 0.f), FVector(0.025f, 0.09f, 0.12f), FRotator::ZeroRotator, Wrap, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cylinder, FVector(-16.f, 0.f, 0.f), FVector(0.05f, 0.05f, 0.3f), FRotator(90.f, 0.f, 0.f), Wrap, false, false);
		KineticVisuals::AddPart(this, Spinner, EKineticShape::Cylinder, FVector(-16.f, 0.f, 0.f), FVector(0.055f, 0.055f, 0.02f), FRotator(90.f, 0.f, 0.f), EdgeMID, false, false);
	}

	// Geometric spinning energy ring / slash vortex around the flying blade.
	if (UStaticMesh* RingAsset = KineticVisuals::GetAssetMesh(TEXT("SM_Katana_ThrownRing")))
	{
		ThrownRing = KineticVisuals::AddStaticMesh(this, Spinner, RingAsset,
			FVector(36.f, 0.f, 0.f), FVector(0.85f), FRotator(0.f, 0.f, 90.f), false, false);
		if (ThrownRing)
		{
			FCyberMaterialOverrides Ov;
			Ov.EmissiveDefault = EdgeMID;
			KineticVisuals::ApplyCyberMaterials(ThrownRing, this, Ov);
		}
	}

	// Motion streak (stretched along -X while flying).
	Streak = KineticVisuals::AddPart(this, Root, EKineticShape::Cube, FVector(-120.f, 0.f, 0.f), FVector(2.4f, 0.1f, 0.1f), FRotator::ZeroRotator, StreakMID, false, false);

	// Stuck marker: glowing ring flush with the surface + a short beacon along the normal.
	Marker = NewObject<USceneComponent>(this, TEXT("Marker"));
	Marker->SetupAttachment(Root);
	Marker->SetUsingAbsoluteRotation(true);
	Marker->SetUsingAbsoluteLocation(true);
	Marker->RegisterComponent();
	KineticVisuals::AddPart(this, Marker, EKineticShape::Cylinder, FVector(0.f, 0.f, 1.f), FVector(0.75f, 0.75f, 0.01f), FRotator::ZeroRotator, MarkerMID, false, false);
	KineticVisuals::AddPart(this, Marker, EKineticShape::Cylinder, FVector(0.f, 0.f, 90.f), FVector(0.05f, 0.05f, 1.8f), FRotator::ZeroRotator, MarkerMID, false, false);
	Marker->SetVisibility(false, true);
}

void AThrownKatanaActor::SweepKills(const FVector& From, const FVector& To)
{
	UWorld* World = GetWorld();
	if (!World || FVector::DistSquared(From, To) < 1.f)
	{
		return;
	}
	FKineticHit Hit;
	Hit.Source = EKillSource::Katana;
	Hit.From = From - (To - From).GetSafeNormal() * 200.f;
	Hit.bBreaksShields = bBreaksShields;
	Hit.Impulse = (To - From).GetSafeNormal() * 900.f;
	int32 Blocked = 0;
	AKineticCharacter* Thrower = OwnerChar.Get();
	if (Thrower)
	{
		Thrower->SetKillContext(State == EThrownKatanaState::Returning ? EKineticKillContext::Recall : EKineticKillContext::Throw);
	}
	float Width = KineticTuning::ThrowHitWidth;
	if (Thrower)
	{
		Width *= Thrower->ThrowWidthMultiplier * (State == EThrownKatanaState::Returning ? Thrower->RecallWidthMultiplier : 1.f);
	}
	const int32 Kills = KineticCombat::HitSegment(World, From, To, Width, Hit, 0, nullptr, &Blocked);
	if (Thrower)
	{
		Thrower->SetKillContext(EKineticKillContext::None);
	}
	if (Kills > 0)
	{
		KineticVisuals::SetStrength(EdgeMID, 30.f);
	}
	if (Blocked > 0 && State == EThrownKatanaState::Flying)
	{
		// A shield bats the blade away: it comes straight back.
		AKineticFX::SpawnSpark(World, To, KineticPalette::Aegis, 1.4f);
		Recall();
	}
}

void AThrownKatanaActor::StickInto(const FVector& Point, const FVector& Normal)
{
	State = EThrownKatanaState::Stuck;
	StateTime = 0.f;
	Velocity = FVector::ZeroVector;
	StuckNormal = Normal.GetSafeNormal();
	StuckPoint = Point;
	// Bury ~30% of the blade: blade points along the travel direction, tip inside the surface.
	SetActorRotation(TravelDir.Rotation());
	SetActorLocation(Point - TravelDir * 70.f);
	if (IsValid(Spinner))
	{
		Spinner->SetRelativeRotation(FRotator::ZeroRotator);
	}
	if (IsValid(ThrownRing))
	{
		ThrownRing->SetVisibility(false);
	}
	if (IsValid(Streak))
	{
		Streak->SetVisibility(false);
	}
	if (IsValid(Marker))
	{
		Marker->SetWorldLocationAndRotation(Point + StuckNormal * 2.f, FRotationMatrix::MakeFromZ(StuckNormal).Rotator());
		Marker->SetVisibility(true, true);
	}
	AKineticFX::SpawnSpark(GetWorld(), Point, KineticPalette::BladeEdge, 1.6f);
	AKineticFX::SpawnRing(GetWorld(), Point + StuckNormal * 4.f, KineticPalette::Wallrun, 160.f, 0.3f);
	AKineticFX::SpawnDecal(GetWorld(), Point, StuckNormal, FVector(32.f, 72.f, 72.f),
		TEXT("/Game/Textures/Decals/T_Decal_KatanaSlashMark_Color.T_Decal_KatanaSlashMark_Color"),
		TEXT("/Game/Textures/Decals/T_Decal_KatanaSlashMark_Emissive.T_Decal_KatanaSlashMark_Emissive"),
		7.5f, 16.f, FMath::FRandRange(-35.f, 35.f));
	UKineticAudioSubsystem::Play(this, EKineticSFX::StickWall, Point);
	if (AKineticCharacter* C = OwnerChar.Get())
	{
		C->AddTrauma(0.06f);
	}
}

void AThrownKatanaActor::Recall()
{
	if (State == EThrownKatanaState::Returning)
	{
		return;
	}
	State = EThrownKatanaState::Returning;
	if (ABlinkAnchorActor* Anchor = StuckAnchor.Get())
	{
		Anchor->NotifyKatanaStuck(false);
	}
	StuckAnchor.Reset();
	UKineticAudioSubsystem::Play(this, EKineticSFX::Recall, GetActorLocation());
	StateTime = 0.f;
	if (IsValid(Marker))
	{
		Marker->SetVisibility(false, true);
	}
	if (IsValid(ThrownRing))
	{
		ThrownRing->SetVisibility(true);
	}
	if (IsValid(Streak))
	{
		Streak->SetVisibility(true);
	}
	// Pop slightly out of the surface so the return path starts in open space.
	if (!StuckNormal.IsNearlyZero())
	{
		SetActorLocation(GetActorLocation() + StuckNormal * 30.f);
	}
}

void AThrownKatanaActor::Catch()
{
	if (AKineticCharacter* C = OwnerChar.Get())
	{
		C->CatchKatana(true);
	}
	else
	{
		Destroy();
	}
}

void AThrownKatanaActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	StateTime += DeltaSeconds;
	UWorld* World = GetWorld();
	AKineticCharacter* C = OwnerChar.Get();
	if (!World || !IsValid(C))
	{
		Destroy();
		return;
	}

	if (State == EThrownKatanaState::Stuck)
	{
		const float Pulse = 0.5f + 0.5f * FMath::Sin(Age * 8.f);
		KineticVisuals::SetOpacity(MarkerMID, 0.15f + 0.3f * Pulse);
		KineticVisuals::SetStrength(EdgeMID, 8.f + 10.f * Pulse);
		return;
	}

	KineticVisuals::SetStrength(EdgeMID, FMath::FInterpTo(12.f, 9.f, DeltaSeconds, 4.f));
	if (IsValid(Spinner))
	{
		Spinner->AddLocalRotation(FRotator(-KineticTuning::ThrowSpinDegPerSec * DeltaSeconds, 0.f, 0.f));
	}

	const FVector From = GetActorLocation();
	if (State == EThrownKatanaState::Flying)
	{
		FVector To = From + Velocity * DeltaSeconds;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ThrownKatana), false);
		Params.AddIgnoredActor(this);
		Params.AddIgnoredActor(C);
		FCollisionObjectQueryParams Obj;
		Obj.AddObjectTypesToQuery(ECC_WorldStatic);
		// Wide sphere sweep (no tunnelling through thin crystals / edges at throw speed).
		bool bWall = World->SweepSingleByObjectType(Hit, From, To, FQuat::Identity, Obj, FCollisionShape::MakeSphere(KineticTuning::ThrowSweepRadius), Params);
		// Blink anchors pull the blade in from a generous radius (a direct hit counts too).
		ABlinkAnchorActor* Anchor = ABlinkAnchorActor::FindAlongSegment(World, From, bWall ? FVector(Hit.ImpactPoint) : To, KineticTuning::AnchorMagnetRadius);
		if (Anchor)
		{
			const FVector AV = Anchor->GetActorLocation() - From;
			const float AnchorOff = (AV - TravelDir * FVector::DotProduct(AV, TravelDir)).Size();
			const float EnemyOff = ThrowLineEnemyOffset(World, From, TravelDir, AV.Size() + KineticTuning::ThrowMaxDistance * 0.5f, KineticTuning::ThrowHitWidth);
			// Sure stick: a throw passing this close to the crystal always lands in it, otherwise the closer target wins.
			if (AnchorOff > KineticTuning::AnchorSureStickRadius && EnemyOff < AnchorOff)
			{
				Anchor = nullptr; // aimed at an enemy beside / behind the crystal: fly on
			}
		}
		if (!Anchor && bWall)
		{
			Anchor = Cast<ABlinkAnchorActor>(Hit.GetActor());
		}
		if (Anchor)
		{
			const FVector Core = Anchor->GetActorLocation();
			const FVector In = (Core - From).GetSafeNormal();
			TravelDir = In.IsNearlyZero() ? TravelDir : In;
			To = Core - TravelDir * 35.f;
			SweepKills(From, To);
			if (State != EThrownKatanaState::Flying)
			{
				return;
			}
			SetActorLocation(To);
			StickInto(To, -TravelDir);
			StuckAnchor = Anchor;
			Anchor->NotifyKatanaStuck(true);
			return;
		}
		if (bWall)
		{
			To = Hit.ImpactPoint;
		}
		SweepKills(From, To);
		if (State != EThrownKatanaState::Flying)
		{
			return; // a shield bounced it
		}
		Travelled += FVector::Dist(From, To);
		SetActorLocation(To);
		if (bWall)
		{
			StickInto(Hit.ImpactPoint, Hit.ImpactNormal);
			return;
		}
		if (Travelled >= KineticTuning::ThrowMaxDistance)
		{
			Recall();
		}
		return;
	}

	// Returning: home on the hand, accelerating, killing everything on the way.
	const FVector Hand = C->GetViewLocation() + C->GetViewDirection() * 40.f - FVector(0.f, 0.f, 25.f);
	const FVector ToHand = Hand - From;
	const float Dist = ToHand.Size();
	const float Speed = KineticTuning::RecallSpeed * FMath::Lerp(1.f, 1.4f, FMath::Clamp(StateTime / 0.5f, 0.f, 1.f));
	const float Step = Speed * DeltaSeconds;
	if (Dist <= FMath::Max(KineticTuning::RecallCatchDistance, Step))
	{
		SweepKills(From, Hand);
		Catch();
		return;
	}
	TravelDir = ToHand / Dist;
	const FVector To = From + TravelDir * Step;
	SweepKills(From, To);
	SetActorLocationAndRotation(To, TravelDir.Rotation());
	if (StateTime > 3.f)
	{
		Catch(); // safety net: never lose the katana
	}
}
