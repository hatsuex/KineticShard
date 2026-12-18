#include "FX/KineticFX.h"
#include "Core/KineticVisuals.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Core/KineticTuning.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"

namespace
{
	/** Camera of the local player (FX that would spawn on top of it get pushed away / shrunk). */
	bool GetFXCamera(UWorld* World, FVector& OutLoc, FVector& OutDir)
	{
		const APlayerCameraManager* Cam = World ? UGameplayStatics::GetPlayerCameraManager(World, 0) : nullptr;
		if (!Cam)
		{
			return false;
		}
		OutLoc = Cam->GetCameraLocation();
		OutDir = Cam->GetCameraRotation().Vector();
		return true;
	}

	/** Moves a burst that would sit on the lens out to MinDistance in front of the camera. */
	FVector KeepOffLens(UWorld* World, const FVector& Location, float MinDistance)
	{
		FVector CamLoc, CamDir;
		if (!GetFXCamera(World, CamLoc, CamDir) || FVector::Dist(CamLoc, Location) >= MinDistance)
		{
			return Location;
		}
		return CamLoc + CamDir * MinDistance;
	}
}

AKineticFX::AKineticFX()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
	SetCanBeDamaged(false);
}

void AKineticFX::Init(EKineticFXType InType, float InDuration)
{
	Type = InType;
	Duration = FMath::Max(0.05f, InDuration);
	Age = 0.f;
	SetLifeSpan(Duration + 0.5f);
}

static AKineticFX* SpawnFXActor(UWorld* World, const FVector& Location)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AKineticFX>(AKineticFX::StaticClass(), Location, FRotator::ZeroRotator, Params);
}

AKineticFX* AKineticFX::SpawnShatter(UWorld* World, const FVector& Location, const FLinearColor& Accent, const FLinearColor& Body, const FVector& Impulse, float Scale)
{
	AKineticFX* FX = SpawnFXActor(World, Location);
	if (!FX)
	{
		return nullptr;
	}
	FX->Init(EKineticFXType::Shatter, 0.95f);
	UMaterialInstanceDynamic* BodyMat = KineticVisuals::MakeSurface(FX, Body, 0.5f, Accent, 0.6f);
	UMaterialInstanceDynamic* GlowMat = KineticVisuals::MakeGlow(FX, Accent, 9.f);
	UMaterialInterface* CrystalMat = KineticVisuals::GetPBRMaterial(EKineticPBR::CrystalShatter);
	UStaticMesh* ShardMeshes[3] = {
		KineticVisuals::GetAssetMesh(TEXT("SM_EnemyShard_01")),
		KineticVisuals::GetAssetMesh(TEXT("SM_EnemyShard_02")),
		KineticVisuals::GetAssetMesh(TEXT("SM_EnemyShard_03"))
	};
	const int32 Count = 16;
	for (int32 i = 0; i < Count; ++i)
	{
		const bool bGlow = (i % 3) == 0;
		const FVector Offset = FMath::VRand() * FMath::FRandRange(5.f, 45.f) * Scale;
		const FRotator RandRot(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f));
		UStaticMesh* ShardAsset = ShardMeshes[i % 3];
		UStaticMeshComponent* C = nullptr;
		FVector BaseScale;
		if (ShardAsset)
		{
			const float S = FMath::FRandRange(0.45f, 1.05f) * Scale;
			BaseScale = FVector(S * FMath::FRandRange(0.8f, 1.3f), S, S * FMath::FRandRange(0.75f, 1.25f));
			C = KineticVisuals::AddStaticMesh(FX, FX->Root, ShardAsset, Offset, BaseScale, RandRot, false, false);
			if (C)
			{
				FCyberMaterialOverrides Ov;
				Ov.ArmorPlate = (bGlow && CrystalMat) ? CrystalMat : static_cast<UMaterialInterface*>(BodyMat);
				Ov.EmissiveDefault = GlowMat;
				KineticVisuals::ApplyCyberMaterials(C, FX, Ov);
			}
		}
		else
		{
			const float S = FMath::FRandRange(0.07f, 0.2f) * Scale;
			BaseScale = FVector(S * FMath::FRandRange(0.6f, 1.6f), S, S * FMath::FRandRange(0.5f, 1.4f));
			C = KineticVisuals::AddPart(FX, FX->Root, EKineticShape::Cube, Offset, BaseScale, RandRot, bGlow ? GlowMat : BodyMat, false, false);
		}
		if (!C)
		{
			continue;
		}
		FFragment F;
		F.Comp = C;
		FVector Dir = FMath::VRand();
		Dir.Z = FMath::Abs(Dir.Z) * 0.8f + 0.2f;
		F.Velocity = Dir.GetSafeNormal() * FMath::FRandRange(500.f, 1500.f) + Impulse * FMath::FRandRange(0.4f, 1.f);
		F.Spin = FRotator(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-900.f, 900.f));
		F.BaseScale = BaseScale;
		FX->Fragments.Add(F);
		FX->Parts.Add(C);
	}
	// Core flash
	UMaterialInstanceDynamic* Flash = KineticVisuals::MakeAdditive(FX, Accent, KineticTuning::FXShatterFlashStrength, 1.f);
	if (UStaticMeshComponent* Core = KineticVisuals::AddPart(FX, FX->Root, EKineticShape::Sphere, FVector::ZeroVector, FVector(0.7f * Scale), FRotator::ZeroRotator, Flash, false, false))
	{
		FX->Parts.Add(Core);
		FX->FadeMIDs.Add(Flash);
	}
	return FX;
}

AKineticFX* AKineticFX::SpawnSpark(UWorld* World, const FVector& Location, const FLinearColor& Color, float Scale)
{
	AKineticFX* FX = SpawnFXActor(World, KeepOffLens(World, Location, KineticTuning::FXMinCameraDistance));
	if (!FX)
	{
		return nullptr;
	}
	FX->Init(EKineticFXType::Spark, 0.2f);
	UMaterialInstanceDynamic* Mat = KineticVisuals::MakeVFXMask(FX, TEXT("/Game/VFX/Textures/T_VFX_SparkStreak.T_VFX_SparkStreak"), Color, KineticTuning::FXSparkStrength, 1.f);
	// Without the mask texture a plane would render as a solid square: fall back to thin streak boxes.
	const bool bMasked = KineticVisuals::HasVFXMask(TEXT("/Game/VFX/Textures/T_VFX_SparkStreak.T_VFX_SparkStreak"));
	FX->FadeMIDs.Add(Mat);
	for (int32 i = 0; i < 7; ++i)
	{
		const FVector Dir = FMath::VRand();
		const FRotator Rot = FRotationMatrix::MakeFromX(Dir).Rotator();
		if (UStaticMeshComponent* C = KineticVisuals::AddPart(FX, FX->Root, bMasked ? EKineticShape::Plane : EKineticShape::Cube, Dir * 22.f * Scale,
			bMasked ? FVector(0.55f, 0.14f, 0.14f) * Scale : FVector(0.4f, 0.025f, 0.025f) * Scale, Rot, Mat, false, false))
		{
			FX->Parts.Add(C);
			FFragment F;
			F.Comp = C;
			F.Velocity = Dir * 600.f * Scale;
			F.BaseScale = C->GetRelativeScale3D();
			FX->Fragments.Add(F);
		}
	}
	return FX;
}

AKineticFX* AKineticFX::SpawnRing(UWorld* World, const FVector& Location, const FLinearColor& Color, float Radius, float InDuration)
{
	AKineticFX* FX = SpawnFXActor(World, Location);
	if (!FX)
	{
		return nullptr;
	}
	FX->Init(EKineticFXType::Ring, InDuration);
	FX->RingRadius = Radius;
	// Textured shockwave ring quad (T_VFX_Shockwave_Ring) with procedural additive fallback.
	UMaterialInstanceDynamic* Mat = KineticVisuals::MakeVFXMask(FX, TEXT("/Game/VFX/Textures/T_VFX_Shockwave_Ring.T_VFX_Shockwave_Ring"), Color, 7.5f, 1.f);
	const bool bMasked = KineticVisuals::HasVFXMask(TEXT("/Game/VFX/Textures/T_VFX_Shockwave_Ring.T_VFX_Shockwave_Ring"));
	if (!bMasked)
	{
		KineticVisuals::SetStrength(Mat, 2.f); // flat disc fallback must stay subtle
	}
	FX->FadeMIDs.Add(Mat);
	if (UStaticMeshComponent* C = KineticVisuals::AddPart(FX, FX->Root, bMasked ? EKineticShape::Plane : EKineticShape::Cylinder, FVector(0.f, 0.f, 6.f),
		FVector(0.15f, 0.15f, 1.f), FRotator::ZeroRotator, Mat, false, false))
	{
		FX->Parts.Add(C);
	}
	// Inner bright flash sphere
	// Small bright flash at the centre (capped so it never swallows the camera).
	UMaterialInstanceDynamic* Inner = KineticVisuals::MakeAdditive(FX, FLinearColor::White, KineticTuning::FXRingFlashStrength, 1.f);
	FX->FadeMIDs.Add(Inner);
	if (UStaticMeshComponent* C = KineticVisuals::AddPart(FX, FX->Root, EKineticShape::Sphere, FVector::ZeroVector,
		FVector(0.1f, 0.1f, 0.05f), FRotator::ZeroRotator, Inner, false, false))
	{
		FX->Parts.Add(C);
	}
	return FX;
}

AKineticFX* AKineticFX::SpawnBeam(UWorld* World, const FVector& From, const FVector& To, const FLinearColor& Color, float Width, float InDuration)
{
	const FVector Delta = To - From;
	const float Len = Delta.Size();
	if (Len < 1.f)
	{
		return nullptr;
	}
	AKineticFX* FX = SpawnFXActor(World, (From + To) * 0.5f);
	if (!FX)
	{
		return nullptr;
	}
	FX->Init(EKineticFXType::Beam, InDuration);
	UMaterialInstanceDynamic* Mat = KineticVisuals::MakeAdditive(FX, Color, 9.f, 1.f);
	FX->FadeMIDs.Add(Mat);
	FX->BeamScale = FVector(Width / 100.f, Width / 100.f, Len / 100.f);
	const FRotator Rot = FRotationMatrix::MakeFromZ(Delta / Len).Rotator();
	if (UStaticMeshComponent* C = KineticVisuals::AddPart(FX, FX->Root, EKineticShape::Cylinder, FVector::ZeroVector, FX->BeamScale, Rot, Mat, false, false))
	{
		FX->Parts.Add(C);
	}
	return FX;
}

AKineticFX* AKineticFX::SpawnPillar(UWorld* World, const FVector& Location, const FLinearColor& Color, float Height, float InDuration)
{
	AKineticFX* FX = SpawnFXActor(World, Location + FVector(0.f, 0.f, Height * 0.5f));
	if (!FX)
	{
		return nullptr;
	}
	FX->Init(EKineticFXType::Pillar, InDuration);
	UMaterialInstanceDynamic* Mat = KineticVisuals::MakeAdditive(FX, Color, 5.f, 1.f);
	FX->FadeMIDs.Add(Mat);
	FX->BeamScale = FVector(1.2f, 1.2f, Height / 100.f);
	if (UStaticMeshComponent* C = KineticVisuals::AddPart(FX, FX->Root, EKineticShape::Cylinder, FVector::ZeroVector, FX->BeamScale, FRotator::ZeroRotator, Mat, false, false))
	{
		FX->Parts.Add(C);
	}
	return FX;
}

AKineticFX* AKineticFX::SpawnDecal(UWorld* World, const FVector& Location, const FVector& Normal, const FVector& DecalSize,
	const TCHAR* ColorTexPath, const TCHAR* EmissiveTexPath, float EmissiveBoost, float InDuration, float RollDeg)
{
	if (!World || !ColorTexPath)
	{
		return nullptr;
	}
	AKineticFX* FX = SpawnFXActor(World, Location);
	if (!FX)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* MID = KineticVisuals::MakeDecal(FX, ColorTexPath, EmissiveTexPath, EmissiveBoost, 1.f);
	if (!MID)
	{
		FX->Destroy();
		return nullptr;
	}
	FX->Init(EKineticFXType::Decal, InDuration);
	FX->FadeMIDs.Add(MID);

	UDecalComponent* Decal = NewObject<UDecalComponent>(FX, TEXT("CombatDecal"));
	if (!Decal)
	{
		FX->Destroy();
		return nullptr;
	}
	Decal->SetupAttachment(FX->Root);
	Decal->SetMobility(EComponentMobility::Movable);
	Decal->DecalSize = DecalSize;
	Decal->FadeScreenSize = 0.0005f;
	Decal->SetDecalMaterial(MID);
	const FVector SafeNormal = Normal.GetSafeNormal();
	const FQuat BaseRot = FRotationMatrix::MakeFromX(-SafeNormal).ToQuat();
	const FQuat RollQ(FVector::ForwardVector, FMath::DegreesToRadians(RollDeg));
	Decal->SetRelativeRotation((BaseRot * RollQ).Rotator());
	Decal->RegisterComponent();
	FX->AddInstanceComponent(Decal);
	FX->DecalComp = Decal;
	return FX;
}

void AKineticFX::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float T = FMath::Clamp(Age / Duration, 0.f, 1.f);
	const float Fade = 1.f - T;

	for (UMaterialInstanceDynamic* MID : FadeMIDs)
	{
		if (Type == EKineticFXType::Decal)
		{
			// Hold crisp for 75% of lifetime, then fade out smoothly over the final 25%.
			const float DecalAlpha = 1.f - FMath::Clamp((T - 0.75f) / 0.25f, 0.f, 1.f);
			KineticVisuals::SetOpacity(MID, DecalAlpha);
		}
		else
		{
			KineticVisuals::SetOpacity(MID, Fade * Fade);
		}
	}

	switch (Type)
	{
	case EKineticFXType::Shatter:
	case EKineticFXType::Spark:
	{
		const float Gravity = (Type == EKineticFXType::Shatter) ? 1900.f : 0.f;
		for (FFragment& F : Fragments)
		{
			UStaticMeshComponent* C = F.Comp.Get();
			if (!IsValid(C))
			{
				continue;
			}
			F.Velocity.Z -= Gravity * DeltaSeconds;
			F.Velocity *= FMath::Max(0.f, 1.f - DeltaSeconds * 1.2f);
			C->AddRelativeLocation(F.Velocity * DeltaSeconds);
			C->AddRelativeRotation(F.Spin * DeltaSeconds);
			const float ShrinkT = (Type == EKineticFXType::Shatter) ? FMath::Clamp((T - 0.45f) / 0.55f, 0.f, 1.f) : T;
			C->SetRelativeScale3D(F.BaseScale * FMath::Max(0.01f, 1.f - ShrinkT));
		}
		// The core flash (last part without fragment) expands & fades quickly.
		if (Type == EKineticFXType::Shatter && Parts.Num() > Fragments.Num())
		{
			UStaticMeshComponent* Core = Parts.Last();
			if (IsValid(Core))
			{
				const float CT = FMath::Clamp(Age / 0.18f, 0.f, 1.f);
				Core->SetRelativeScale3D(FVector(FMath::Lerp(0.6f, 2.6f, CT)) * FMath::Max(0.01f, 1.f - CT));
			}
		}
		break;
	}
	case EKineticFXType::Ring:
	{
		const float Ease = 1.f - FMath::Pow(1.f - T, 3.f);
		const float R = FMath::Lerp(0.1f, RingRadius / 50.f, Ease);
		if (Parts.Num() > 0 && IsValid(Parts[0]))
		{
			Parts[0]->SetRelativeScale3D(FVector(R, R, 0.03f + 0.08f * Fade));
		}
		if (Parts.Num() > 1 && IsValid(Parts[1]))
		{
			const float Inner = FMath::Min(R * 0.6f, KineticTuning::FXRingFlashMaxScale) * Fade;
			FVector CamLoc, CamDir;
			const bool bOnLens = GetFXCamera(GetWorld(), CamLoc, CamDir) && FVector::Dist(CamLoc, GetActorLocation()) < Inner * 50.f + KineticTuning::FXMinCameraDistance;
			Parts[1]->SetVisibility(!bOnLens);
			Parts[1]->SetRelativeScale3D(FVector(Inner, Inner, Inner * 0.4f + 0.01f));
		}
		break;
	}
	case EKineticFXType::Beam:
	case EKineticFXType::Pillar:
	{
		if (Parts.Num() > 0 && IsValid(Parts[0]))
		{
			const float W = FMath::Max(0.01f, Fade);
			Parts[0]->SetRelativeScale3D(FVector(BeamScale.X * W, BeamScale.Y * W, BeamScale.Z));
		}
		break;
	}
	case EKineticFXType::Decal:
		break;
	}

	if (Age >= Duration)
	{
		Destroy();
	}
}
