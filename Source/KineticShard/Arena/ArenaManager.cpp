#include "Arena/ArenaManager.h"
#include "Arena/BlinkAnchorActor.h"
#include "Arena/EnergyBarrelActor.h"
#include "Arena/LaserGateActor.h"
#include "Enemies/ArchitectBossEnemy.h"
#include "Enemies/LaserTurretEnemy.h"
#include "Enemies/PhantasmEnemy.h"
#include "Core/KineticTuning.h"
#include "Player/ThrownKatanaActor.h"
#include "Arena/ArenaLayouts.h"
#include "Arena/ExitPortalActor.h"
#include "Arena/JumpPadActor.h"
#include "Arena/GrappleAnchorActor.h"
#include "Cards/ShardPickupActor.h"
#include "Cards/ProjectileActor.h"
#include "Enemies/BaseEnemy.h"
#include "Enemies/SentinelEnemy.h"
#include "Enemies/RusherEnemy.h"
#include "Enemies/AegisEnemy.h"
#include "Enemies/ValkyrieEnemy.h"
#include "FX/KineticFX.h"
#include "Roguelike/PhantomTrailActor.h"
#include "Player/KineticCharacter.h"
#include "Core/KineticVisuals.h"
#include "Core/KineticTimeSubsystem.h"
#include "KineticShard.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DecalComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "Arena/GhostRunnerActor.h"
#include "Core/KineticGameInstance.h"
#include "Core/KineticTuning.h"

AArenaManager::AArenaManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

UInstancedStaticMeshComponent* AArenaManager::MakeISM(const TCHAR* Name, UMaterialInterface* Mat, bool bCollision, bool bShadow)
{
	UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this, FName(Name));
	ISM->SetStaticMesh(KineticVisuals::GetMesh(EKineticShape::Cube));
	ISM->SetMobility(EComponentMobility::Movable);
	ISM->SetupAttachment(GetRootComponent());
	if (Mat)
	{
		ISM->SetMaterial(0, Mat);
	}
	if (bCollision)
	{
		ISM->SetCollisionProfileName(TEXT("BlockAll"));
		ISM->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	else
	{
		ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	ISM->SetCastShadow(bShadow);
	ISM->SetCanEverAffectNavigation(false);
	ISM->SetGenerateOverlapEvents(false);
	ISM->bReceivesDecals = true;
	ISM->RegisterComponent();
	AddInstanceComponent(ISM);
	return ISM;
}

UInstancedStaticMeshComponent* AArenaManager::MakeAssetISM(const TCHAR* Name, const TCHAR* MeshAssetName, bool bCollision, bool bShadow)
{
	UStaticMesh* Mesh = KineticVisuals::GetAssetMesh(MeshAssetName);
	if (!Mesh)
	{
		return nullptr;
	}
	UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this, FName(Name));
	ISM->SetStaticMesh(Mesh);
	ISM->SetMobility(EComponentMobility::Movable);
	ISM->SetupAttachment(GetRootComponent());
	KineticVisuals::ApplyCyberMaterials(ISM, this);
	if (bCollision)
	{
		ISM->SetCollisionProfileName(TEXT("BlockAll"));
		ISM->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	else
	{
		ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ISM->SetCollisionResponseToAllChannels(ECR_Ignore);
	}
	ISM->SetCastShadow(bShadow);
	ISM->SetCanEverAffectNavigation(false);
	ISM->SetGenerateOverlapEvents(false);
	ISM->bReceivesDecals = true;
	ISM->RegisterComponent();
	AddInstanceComponent(ISM);
	return ISM;
}

void AArenaManager::BeginPlay()
{
	Super::BeginPlay();
	Layouts = ArenaLayouts::BuildAll();
	NumRunLayouts = Layouts.Num();
	Layouts.Add(ArenaLayouts::BuildTraining());

	// Assign imported 2K PBR materials to architectural batches with safe procedural fallbacks.
	UMaterialInstanceDynamic* MatConcrete = KineticVisuals::MakePBR(this, EKineticPBR::FloorGrid, KineticPalette::Concrete, 2.f, 1.f);
	UMaterialInstanceDynamic* MatWall = KineticVisuals::MakePBR(this, EKineticPBR::BrutalistConcrete, KineticPalette::Wall, 1.5f, 1.05f);
	UMaterialInstanceDynamic* MatWallrun = KineticVisuals::MakePBR(this, EKineticPBR::WallrunCyan, FLinearColor(0.02f, 0.03f, 0.035f), 2.f, 0.9f, 4.5f);
	UMaterialInstanceDynamic* MatPillar = KineticVisuals::MakePBR(this, EKineticPBR::BrutalistConcrete, KineticPalette::Pillar, 2.f, 1.15f);
	UMaterialInstanceDynamic* MatHazard = KineticVisuals::MakePBR(this, EKineticPBR::HazardIndustrial, FLinearColor(0.09f, 0.01f, 0.01f), 2.f, 0.85f, 3.f);

	ISMConcrete = MakeISM(TEXT("ISM_Concrete"), MatConcrete, true, true);
	ISMWall = MakeISM(TEXT("ISM_Wall"), MatWall, true, true);
	ISMWallrun = MakeISM(TEXT("ISM_Wallrun"), MatWallrun, true, true);
	ISMWallrun->ComponentTags.Add(TEXT("Wallrun"));
	ISMPillar = MakeISM(TEXT("ISM_Pillar"), MatPillar, true, true);
	ISMHazard = MakeISM(TEXT("ISM_Hazard"), MatHazard, true, true);
	TrimMID = KineticVisuals::MakeGlow(this, KineticPalette::Trim, 1.4f);
	ISMTrim = MakeISM(TEXT("ISM_Trim"), TrimMID, false, false);
	ISMRunStripe = MakeISM(TEXT("ISM_RunStripe"), KineticVisuals::MakeGlow(this, KineticPalette::Wallrun, 9.f), false, false);
	ISMHazardStripe = MakeISM(TEXT("ISM_HazardStripe"), KineticVisuals::MakeGlow(this, KineticPalette::Hazard, 10.f), false, false);

	// Modular Brutalist-Cyber architectural kit (visual skinning + skyline; underlying blocks preserve exact collision).
	ISMModFloorTile = MakeAssetISM(TEXT("ISM_ModFloorTile"), TEXT("SM_FloorTile_4m"), false, false);
	ISMModBridge = MakeAssetISM(TEXT("ISM_ModBridge"), TEXT("SM_BridgeSegment_4m"), false, false);
	ISMModWallrun = MakeAssetISM(TEXT("ISM_ModWallrun"), TEXT("SM_WallrunPanel_4m"), false, false);
	ISMModCover = MakeAssetISM(TEXT("ISM_ModCover"), TEXT("SM_CoverBarrier"), false, true);
	ISMModPillar = MakeAssetISM(TEXT("ISM_ModPillar"), TEXT("SM_BrutalistPillar"), false, false);
	ISMModHazard = MakeAssetISM(TEXT("ISM_ModHazard"), TEXT("SM_HazardStrip_4m"), false, false);
	ISMModArchway = MakeAssetISM(TEXT("ISM_ModArchway"), TEXT("SM_ArenaArchway_6m"), false, true);
	ISMModRamp = MakeAssetISM(TEXT("ISM_ModRamp"), TEXT("SM_RampSlope_4m"), false, false);
	ISMModSkyscraper = MakeAssetISM(TEXT("ISM_ModSkyscraper"), TEXT("SM_Skyscraper_BG"), false, false);

	SetupEnvironment();
}

void AArenaManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearDynamic();
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------
// Environment
// ---------------------------------------------------------------------------------------------------------
void AArenaManager::SetupEnvironment()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	Sun = World->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FVector(0.f, 0.f, 5000.f), FRotator(-38.f, 35.f, 0.f), P);
	if (IsValid(Sun))
	{
		Sun->SetMobility(EComponentMobility::Movable);
		if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			L->SetAtmosphereSunLight(true);
			L->SetIntensity(6.f);
			L->SetDynamicShadowDistanceMovableLight(12000.f);
			L->SetCastShadows(true);
		}
	}

	Atmosphere = World->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P);
	if (IsValid(Atmosphere) && Atmosphere->GetComponent())
	{
		// Desaturated steel sky: keeps the palette brutalist, lets the neon codes carry the colour.
		Atmosphere->GetComponent()->SetRayleighScattering(FLinearColor(0.16f, 0.24f, 0.42f));
		Atmosphere->GetComponent()->SetMieScatteringScale(0.006f);
	}

	Sky = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FVector(0.f, 0.f, 3000.f), FRotator::ZeroRotator, P);
	if (IsValid(Sky) && Sky->GetLightComponent())
	{
		USkyLightComponent* SL = Sky->GetLightComponent();
		SL->SetMobility(EComponentMobility::Movable);
		SL->SetRealTimeCapture(true);
		SL->SetLowerHemisphereColor(FLinearColor(0.04f, 0.045f, 0.05f));
		SL->SetIntensity(2.2f);
		SL->RecaptureSky();
	}

	Fog = World->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(), FVector(0.f, 0.f, -400.f), FRotator::ZeroRotator, P);
	if (IsValid(Fog) && Fog->GetComponent())
	{
		UExponentialHeightFogComponent* F = Fog->GetComponent();
		F->SetFogDensity(0.012f);
		F->SetFogHeightFalloff(0.08f);
		F->SetStartDistance(800.f);
		F->SetFogCutoffDistance(55000.f);
	}

	// 4K Equirectangular Brutalist Skybox dome (sits outside fog cutoff; gracefully hidden if asset is absent).
	SkyDomeMID = KineticVisuals::MakeSkybox(this, KineticVisuals::SkyboxPathForArena(0, false), 0.78f, 0.f);
	if (SkyDomeMID)
	{
		SkyDome = KineticVisuals::AddPart(this, GetRootComponent(), EKineticShape::Sphere, FVector::ZeroVector,
			FVector(1800.f), FRotator::ZeroRotator, SkyDomeMID, false, false);
		if (IsValid(SkyDome))
		{
			SkyDome->bReceivesDecals = false;
			SkyDome->SetCastShadow(false);
		}
	}

	PostProcess = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P);
	if (IsValid(PostProcess))
	{
		PostProcess->bUnbound = true;
		PostProcess->Priority = 10.f;
		FPostProcessSettings& S = PostProcess->Settings;
		S.bOverride_AutoExposureMethod = true;
		S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
		S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		S.AutoExposureApplyPhysicalCameraExposure = false;
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = 1.0f;
		S.bOverride_BloomIntensity = true;
		S.BloomIntensity = 0.9f;
		S.bOverride_BloomThreshold = true;
		S.BloomThreshold = 1.2f;
		S.bOverride_VignetteIntensity = true;
		S.VignetteIntensity = 0.45f;
		S.bOverride_SceneFringeIntensity = true;
		S.SceneFringeIntensity = 0.25f;
		S.bOverride_MotionBlurAmount = true;
		S.MotionBlurAmount = 0.f;
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = FVector4(0.92f, 0.92f, 0.92f, 1.f);
		S.bOverride_ColorContrast = true;
		S.ColorContrast = FVector4(1.12f, 1.12f, 1.12f, 1.f);
		S.bOverride_FilmGrainIntensity = true;
		S.FilmGrainIntensity = 0.08f;
	}
}

void AArenaManager::ApplySkybox(const FArenaLayout& Layout)
{
	if (!IsValid(SkyDome) || !IsValid(SkyDomeMID))
	{
		return;
	}
	const TCHAR* SkyPath = KineticVisuals::SkyboxPathForArena(LayoutIndex, Layout.bBoss);
	if (UTexture2D* SkyTex = KineticVisuals::GetTexture(SkyPath))
	{
		SkyDomeMID->SetTextureParameterValue(TEXT("SkyTex"), SkyTex);
		SkyDomeMID->SetScalarParameterValue(TEXT("SkyBrightness"), Layout.bBoss ? 0.9f : 0.78f);
		SkyDomeMID->SetScalarParameterValue(TEXT("YawOffset"), LayoutIndex * 0.12f);
		SkyDome->SetWorldLocation(ArenaCenter);
		SkyDome->SetVisibility(true);
	}
	else
	{
		SkyDome->SetVisibility(false);
	}
}

UDecalComponent* AArenaManager::AddArenaDecal(const FVector& Location, const FRotator& Rotation, const FVector& Size,
	const TCHAR* ColorTexPath, float EmissiveBoost, float Opacity)
{
	UMaterialInstanceDynamic* MID = KineticVisuals::MakeDecal(this, ColorTexPath, ColorTexPath, EmissiveBoost, Opacity);
	if (!MID)
	{
		return nullptr;
	}
	UDecalComponent* Decal = NewObject<UDecalComponent>(this);
	if (!Decal)
	{
		return nullptr;
	}
	Decal->SetupAttachment(GetRootComponent());
	Decal->SetMobility(EComponentMobility::Movable);
	Decal->SetWorldLocationAndRotation(Location, Rotation);
	Decal->DecalSize = Size;
	Decal->FadeScreenSize = 0.0002f;
	Decal->SetDecalMaterial(MID);
	Decal->RegisterComponent();
	AddInstanceComponent(Decal);
	ArenaDecals.Add(Decal);
	return Decal;
}

void AArenaManager::ApplyAtmosphere(const FArenaAtmosphere& Atmo)
{
	if (IsValid(Sun))
	{
		Sun->SetActorRotation(FRotator(Atmo.SunPitch, Atmo.SunYaw, 0.f));
		if (ULightComponent* L = Sun->GetLightComponent())
		{
			L->SetIntensity(Atmo.SunIntensity);
			L->SetLightColor(Atmo.SunColor);
		}
	}
	if (IsValid(Fog) && Fog->GetComponent())
	{
		UExponentialHeightFogComponent* F = Fog->GetComponent();
		F->SetFogDensity(Atmo.FogDensity);
		F->SetFogInscatteringColor(Atmo.FogColor);
	}
	if (IsValid(Sky) && Sky->GetLightComponent())
	{
		Sky->GetLightComponent()->RecaptureSky();
	}
}

// ---------------------------------------------------------------------------------------------------------
// Geometry
// ---------------------------------------------------------------------------------------------------------
void AArenaManager::ClearGeometry()
{
	UInstancedStaticMeshComponent* AllISMs[] = {
		ISMConcrete.Get(), ISMWall.Get(), ISMWallrun.Get(), ISMPillar.Get(), ISMHazard.Get(),
		ISMTrim.Get(), ISMRunStripe.Get(), ISMHazardStripe.Get(),
		ISMModFloorTile.Get(), ISMModBridge.Get(), ISMModWallrun.Get(), ISMModCover.Get(),
		ISMModPillar.Get(), ISMModHazard.Get(), ISMModArchway.Get(), ISMModRamp.Get(), ISMModSkyscraper.Get()
	};
	for (UInstancedStaticMeshComponent* ISM : AllISMs)
	{
		if (IsValid(ISM))
		{
			ISM->ClearInstances();
		}
	}
	for (UDecalComponent* D : ArenaDecals)
	{
		if (IsValid(D))
		{
			D->DestroyComponent();
		}
	}
	ArenaDecals.Reset();
	for (AActor* A : StaticActors)
	{
		if (IsValid(A))
		{
			A->Destroy();
		}
	}
	StaticActors.Reset();
	Portal = nullptr;
	HazardBoxes.Reset();
}

void AArenaManager::AddBlockInstances(const FArenaBlock& Block)
{
	const FQuat Rot = FRotator(Block.Pitch, Block.Yaw, 0.f).Quaternion();
	const FTransform T(Rot, Block.Center, KineticVisuals::CubeScale(Block.Size));
	const FVector H = Block.Size * 0.5f;

	// Distant skyline monoliths: swap plain pillars for SM_Skyscraper_BG towers when imported.
	const bool bIsSkyscraper = (Block.Type == EBlockType::Pillar)
		&& (Block.Size.X >= 750.f || Block.Size.Y >= 750.f)
		&& Block.Size.Z >= 5500.f;
	if (bIsSkyscraper && IsValid(ISMModSkyscraper))
	{
		const FVector BasePos = Block.Center + Rot.RotateVector(FVector(0.f, 0.f, -H.Z));
		const FVector SkyScale(Block.Size.X / 1400.f, Block.Size.Y / 1200.f, Block.Size.Z / 4657.5f);
		ISMModSkyscraper->AddInstance(FTransform(Rot, BasePos, SkyScale), true);
		return;
	}

	UInstancedStaticMeshComponent* Target = nullptr;
	switch (Block.Type)
	{
	case EBlockType::Concrete: Target = ISMConcrete; break;
	case EBlockType::Wall: Target = ISMWall; break;
	case EBlockType::Wallrun: Target = ISMWallrun; break;
	case EBlockType::Pillar: Target = ISMPillar; break;
	case EBlockType::Hazard: Target = ISMHazard; break;
	}
	if (!IsValid(Target))
	{
		return;
	}
	Target->AddInstance(T, true);

	auto AddLocal = [&Rot, &Block](UInstancedStaticMeshComponent* ISM, const FVector& Local, const FVector& Size)
	{
		if (IsValid(ISM))
		{
			ISM->AddInstance(FTransform(Rot, Block.Center + Rot.RotateVector(Local), KineticVisuals::CubeScale(Size)), true);
		}
	};

	// Modular architectural skinning layered cleanly onto gameplay blocks (collision stays exact on base cubes).
	if (Block.Type == EBlockType::Concrete)
	{
		const float MinXY = FMath::Min(Block.Size.X, Block.Size.Y);
		const float MaxXY = FMath::Max(Block.Size.X, Block.Size.Y);
		const bool bNarrowBridge = (MinXY <= 450.f && MaxXY >= 600.f);
		if (bNarrowBridge && IsValid(ISMModBridge))
		{
			// SM_BridgeSegment_4m is 304cm wide (X) x 400cm long (Y) x 92.5cm tall (Z), base at Z=0.
			const bool bAlongX = Block.Size.X >= Block.Size.Y;
			const int32 Segs = FMath::Max(1, FMath::RoundToInt(MaxXY / 400.f));
			const float SegLen = MaxXY / Segs;
			const FQuat BRot = Rot * FRotator(0.f, bAlongX ? 90.f : 0.f, 0.f).Quaternion();
			const FVector BScale(MinXY / 304.f, SegLen / 400.f, FMath::Clamp(Block.Size.Z / 92.5f, 0.6f, 1.5f));
			for (int32 i = 0; i < Segs; ++i)
			{
				const float Along = -MaxXY * 0.5f + SegLen * (i + 0.5f);
				const FVector Local = bAlongX ? FVector(Along, 0.f, H.Z - 90.5f * BScale.Z) : FVector(0.f, Along, H.Z - 90.5f * BScale.Z);
				ISMModBridge->AddInstance(FTransform(BRot, Block.Center + Rot.RotateVector(Local), BScale), true);
			}
		}
		else if (IsValid(ISMModFloorTile) && Block.Size.X >= 320.f && Block.Size.Y >= 320.f)
		{
			// SM_FloorTile_4m is 400x400x26.5cm (base Z=0); tile flush on top surface (+1.5cm bevel relief).
			const int32 NX = FMath::Max(1, FMath::RoundToInt(Block.Size.X / 400.f));
			const int32 NY = FMath::Max(1, FMath::RoundToInt(Block.Size.Y / 400.f));
			const float TileX = Block.Size.X / NX;
			const float TileY = Block.Size.Y / NY;
			const FVector TileScale(TileX / 400.f, TileY / 400.f, 1.f);
			for (int32 ix = 0; ix < NX; ++ix)
			{
				for (int32 iy = 0; iy < NY; ++iy)
				{
					const FVector Local(-H.X + TileX * (ix + 0.5f), -H.Y + TileY * (iy + 0.5f), H.Z - 24.8f);
					ISMModFloorTile->AddInstance(FTransform(Rot, Block.Center + Rot.RotateVector(Local), TileScale), true);
				}
			}
		}
	}
	else if (Block.Type == EBlockType::Wall && Block.Size.Z <= 240.f && IsValid(ISMModCover))
	{
		// Low cover wall: skin with SM_CoverBarrier (278x84x117cm, base Z=0, long axis along X).
		const bool bAlongX = Block.Size.X >= Block.Size.Y;
		const float LongDim = bAlongX ? Block.Size.X : Block.Size.Y;
		const float ThinDim = bAlongX ? Block.Size.Y : Block.Size.X;
		const int32 Segs = FMath::Max(1, FMath::RoundToInt(LongDim / 278.f));
		const float SegLen = LongDim / Segs;
		const FQuat CRot = Rot * FRotator(0.f, bAlongX ? 0.f : 90.f, 0.f).Quaternion();
		const FVector CScale((SegLen / 278.f) * 1.02f, FMath::Max(1.f, (ThinDim + 8.f) / 84.f), (Block.Size.Z + 4.f) / 117.f);
		for (int32 i = 0; i < Segs; ++i)
		{
			const float Along = -LongDim * 0.5f + SegLen * (i + 0.5f);
			const FVector Local = bAlongX ? FVector(Along, 0.f, -H.Z) : FVector(0.f, Along, -H.Z);
			ISMModCover->AddInstance(FTransform(CRot, Block.Center + Rot.RotateVector(Local), CScale), true);
		}
	}
	else if (Block.Type == EBlockType::Pillar && !bIsSkyscraper && IsValid(ISMModPillar))
	{
		// Structural support column directly beneath platforms: dress top 18m with fluted SM_BrutalistPillar (148x148x600cm).
		const float DressedH = FMath::Min(Block.Size.Z, 1800.f);
		const FVector BasePos = Block.Center + Rot.RotateVector(FVector(0.f, 0.f, H.Z - DressedH));
		const FVector PScale((Block.Size.X + 12.f) / 148.f, (Block.Size.Y + 12.f) / 148.f, DressedH / 600.f);
		ISMModPillar->AddInstance(FTransform(Rot, BasePos, PScale), true);
	}
	else if (Block.Type == EBlockType::Hazard && IsValid(ISMModHazard))
	{
		// Hazard kill block: tile SM_HazardStrip_4m (400x150x23.8cm) across top deck.
		const bool bAlongX = Block.Size.X >= Block.Size.Y;
		const float LongDim = bAlongX ? Block.Size.X : Block.Size.Y;
		const float WideDim = bAlongX ? Block.Size.Y : Block.Size.X;
		const int32 NX = FMath::Max(1, FMath::RoundToInt(LongDim / 400.f));
		const int32 NY = FMath::Max(1, FMath::RoundToInt(WideDim / 150.f));
		const float StepX = LongDim / NX;
		const float StepY = WideDim / NY;
		const FQuat HRot = Rot * FRotator(0.f, bAlongX ? 0.f : 90.f, 0.f).Quaternion();
		const FVector HScale(StepX / 400.f, StepY / 150.f, 1.f);
		for (int32 ix = 0; ix < NX; ++ix)
		{
			for (int32 iy = 0; iy < NY; ++iy)
			{
				const float LX = -LongDim * 0.5f + StepX * (ix + 0.5f);
				const float LY = -WideDim * 0.5f + StepY * (iy + 0.5f);
				const FVector Local = bAlongX ? FVector(LX, LY, H.Z - 21.5f) : FVector(LY, LX, H.Z - 21.5f);
				ISMModHazard->AddInstance(FTransform(HRot, Block.Center + Rot.RotateVector(Local), HScale), true);
			}
		}
	}

	// Top edge trims (platform readability) or hazard stripes.
	if (Block.bEdgeTrim && Block.Type != EBlockType::Pillar && Block.Type != EBlockType::Wallrun)
	{
		UInstancedStaticMeshComponent* TrimISM = (Block.Type == EBlockType::Hazard) ? ISMHazardStripe.Get() : ISMTrim.Get();
		const float T0 = 5.f;
		AddLocal(TrimISM, FVector(0.f, H.Y + 1.f, H.Z - T0 * 0.5f + 1.f), FVector(Block.Size.X + 4.f, T0, T0));
		AddLocal(TrimISM, FVector(0.f, -H.Y - 1.f, H.Z - T0 * 0.5f + 1.f), FVector(Block.Size.X + 4.f, T0, T0));
		AddLocal(TrimISM, FVector(H.X + 1.f, 0.f, H.Z - T0 * 0.5f + 1.f), FVector(T0, Block.Size.Y + 4.f, T0));
		AddLocal(TrimISM, FVector(-H.X - 1.f, 0.f, H.Z - T0 * 0.5f + 1.f), FVector(T0, Block.Size.Y + 4.f, T0));
	}

	// Wallrun panels: skin with SM_WallrunPanel_4m (400x50.8x300cm) + glowing cyan stripes on both long faces.
	if (Block.Type == EBlockType::Wallrun)
	{
		const bool bAlongX = Block.Size.X >= Block.Size.Y;
		const float Len = bAlongX ? Block.Size.X : Block.Size.Y;
		const float Thick = bAlongX ? Block.Size.Y : Block.Size.X;
		if (IsValid(ISMModWallrun))
		{
			const int32 Cols = FMath::Max(1, FMath::RoundToInt(Len / 400.f));
			const int32 Rows = FMath::Max(1, FMath::RoundToInt(Block.Size.Z / 300.f));
			const float StepL = Len / Cols;
			const float StepZ = Block.Size.Z / Rows;
			const FQuat WRot = Rot * FRotator(0.f, bAlongX ? 0.f : 90.f, 0.f).Quaternion();
			const FVector WScale(StepL / 400.f, (Thick + 6.f) / 50.8f, StepZ / 300.f);
			for (int32 c = 0; c < Cols; ++c)
			{
				for (int32 r = 0; r < Rows; ++r)
				{
					const float Along = -Len * 0.5f + StepL * (c + 0.5f);
					const float BaseZ = -H.Z + StepZ * r;
					const FVector Local = bAlongX ? FVector(Along, 0.f, BaseZ) : FVector(0.f, Along, BaseZ);
					ISMModWallrun->AddInstance(FTransform(WRot, Block.Center + Rot.RotateVector(Local), WScale), true);
				}
			}
		}

		const float Face = (bAlongX ? H.Y : H.X) + 4.f;
		const float Heights[3] = { H.Z - 40.f, 0.f, -H.Z + 60.f };
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			for (int32 i = 0; i < 3; ++i)
			{
				const float StripeH = (i == 1) ? 6.f : 14.f;
				const FVector Local = bAlongX ? FVector(0.f, Side * Face, Heights[i]) : FVector(Side * Face, 0.f, Heights[i]);
				const FVector Size = bAlongX ? FVector(Len, 4.f, StripeH) : FVector(4.f, Len, StripeH);
				AddLocal(ISMRunStripe, Local, Size);
			}
			for (float S = -Len * 0.5f + 200.f; S < Len * 0.5f - 100.f; S += 400.f)
			{
				const FVector Local = bAlongX ? FVector(S, Side * Face, H.Z - 140.f) : FVector(Side * Face, S, H.Z - 140.f);
				const FVector Size = bAlongX ? FVector(10.f, 4.f, 160.f) : FVector(4.f, 10.f, 160.f);
				AddLocal(ISMRunStripe, Local, Size);
			}
			// Industrial speedrun guide arrow stenciled onto the wallrun panel face (decal -Y = texture top).
			const FVector LocalCenter = bAlongX ? FVector(0.f, Side * Face, 0.f) : FVector(Side * Face, 0.f, 0.f);
			const FVector WorldCenter = Block.Center + Rot.RotateVector(LocalCenter);
			const FVector InwardNormal = Rot.RotateVector(bAlongX ? FVector(0.f, -Side, 0.f) : FVector(-Side, 0.f, 0.f));
			const FVector RunDir = Rot.RotateVector(bAlongX ? FVector(1.f, 0.f, 0.f) : FVector(0.f, 1.f, 0.f));
			const FRotator ArrowRot = FRotationMatrix::MakeFromXY(InwardNormal, -RunDir).Rotator();
			AddArenaDecal(WorldCenter, ArrowRot, FVector(42.f, 115.f, 115.f),
				TEXT("/Game/Textures/Decals/T_Decal_GuideArrow_Single.T_Decal_GuideArrow_Single"), 0.45f, 0.85f);
		}
	}

	if (Block.Type == EBlockType::Hazard)
	{
		HazardBoxes.Add(FBox::BuildAABB(Block.Center, H + FVector(30.f, 30.f, 60.f)));
	}
}

void AArenaManager::BuildGeometry(const FArenaLayout& Layout)
{
	FBox Bounds(ForceInit);
	for (const FArenaBlock& B : Layout.Blocks)
	{
		AddBlockInstances(B);
		if (B.Type != EBlockType::Pillar)
		{
			Bounds += FBox::BuildAABB(B.Center, B.Size * 0.5f);
		}
	}
	if (Bounds.IsValid)
	{
		ArenaCenter = Bounds.GetCenter();
		ArenaRadius = FMath::Max(2000.f, Bounds.GetExtent().Size2D());
	}

	// Frame the rear launch threshold with SM_ArenaArchway_6m (behind the player so the forward sky and timer stay clear)
	// and flanking decorative SM_RampSlope_4m brutalist side-aprons outside the player's run lane.
	const FRotator SpawnRot(0.f, Layout.SpawnYaw, 0.f);
	const FVector SpawnFwd = SpawnRot.Vector();
	const FVector SpawnRight = FRotationMatrix(SpawnRot).GetScaledAxis(EAxis::Y);
	const FVector SpawnDeck(Layout.PlayerSpawn.X, Layout.PlayerSpawn.Y, Layout.PlayerSpawn.Z - 100.f);
	if (IsValid(ISMModArchway))
	{
		const FVector ArchPos = SpawnDeck - SpawnFwd * 160.f;
		const FQuat ArchRot = FRotator(0.f, Layout.SpawnYaw + 90.f, 0.f).Quaternion();
		ISMModArchway->AddInstance(FTransform(ArchRot, ArchPos, FVector(1.18f, 0.95f, 1.08f)), true);
		for (const FTransform& ExtraArch : Layout.Archways)
		{
			ISMModArchway->AddInstance(ExtraArch, true);
		}
	}
	if (IsValid(ISMModRamp))
	{
		// Flanking sloped architectural wing buttresses hugging left/right outer edges of the archway (non-blocking).
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const FVector WingPos = SpawnDeck - SpawnFwd * 160.f + SpawnRight * (Side * 465.f);
			const FQuat WingRot = FRotator(0.f, Layout.SpawnYaw + (Side > 0 ? 180.f : 0.f), 0.f).Quaternion();
			ISMModRamp->AddInstance(FTransform(WingRot, WingPos, FVector(0.65f, 0.55f, 0.72f)), true);
		}
	}

	// Brutalist industrial floor stencil decals: Sector 01-08 / BOSS ahead of launch threshold + speedrun arrows.
	// Pushed forward so the stencil sits cleanly ahead of the bottom-centre Katana/Blink HUD icons.
	// In UE5 UDecalComponent, +X projects into the surface and -Y is texture top (+Z is texture right).
	const FRotator FloorDecalRot = FRotationMatrix::MakeFromXY(FVector::DownVector, -SpawnFwd).Rotator();
	AddArenaDecal(SpawnDeck + SpawnFwd * 440.f, FloorDecalRot, FVector(60.f, 145.f, 145.f),
		KineticVisuals::SectorDecalPathForArena(LayoutIndex, Layout.bBoss), Layout.bBoss ? 0.65f : 0.42f, 0.92f);
	if (!Layout.bBoss)
	{
		AddArenaDecal(SpawnDeck + SpawnFwd * 665.f, FloorDecalRot, FVector(60.f, 100.f, 100.f),
			TEXT("/Game/Textures/Decals/T_Decal_GuideArrow_Triple.T_Decal_GuideArrow_Triple"), 0.5f, 0.85f);
	}

	UWorld* World = GetWorld();
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	Portal = World->SpawnActor<AExitPortalActor>(AExitPortalActor::StaticClass(), Layout.PortalLocation, FRotator::ZeroRotator, P);
	StaticActors.Add(Portal);

	for (const FArenaJumpPad& Pad : Layout.JumpPads)
	{
		FActorSpawnParameters DP = P;
		DP.bDeferConstruction = true;
		AJumpPadActor* A = World->SpawnActor<AJumpPadActor>(AJumpPadActor::StaticClass(), Pad.Location, FRotator::ZeroRotator, DP);
		if (A)
		{
			A->SetLaunch(Pad.Launch);
			UGameplayStatics::FinishSpawningActor(A, FTransform(Pad.Location));
			StaticActors.Add(A);
			// Floor arrow stenciled in front of each jump pad pointing along its horizontal launch trajectory.
			const FVector LaunchXY(Pad.Launch.X, Pad.Launch.Y, 0.f);
			const float PadYaw = LaunchXY.SizeSquared() > 100.f ? LaunchXY.Rotation().Yaw : Layout.SpawnYaw;
			const FVector PadDir = FRotator(0.f, PadYaw, 0.f).Vector();
			const FRotator PadDecalRot = FRotationMatrix::MakeFromXY(FVector::DownVector, -PadDir).Rotator();
			AddArenaDecal(Pad.Location - PadDir * 195.f, PadDecalRot, FVector(55.f, 95.f, 95.f),
				TEXT("/Game/Textures/Decals/T_Decal_GuideArrow_Triple.T_Decal_GuideArrow_Triple"), 0.45f, 0.82f);
		}
	}
	for (const FVector& Loc : Layout.GrappleAnchors)
	{
		if (AGrappleAnchorActor* A = World->SpawnActor<AGrappleAnchorActor>(AGrappleAnchorActor::StaticClass(), Loc, FRotator::ZeroRotator, P))
		{
			StaticActors.Add(A);
		}
	}
	for (const FVector& Loc : Layout.BlinkAnchors)
	{
		if (ABlinkAnchorActor* A = World->SpawnActor<ABlinkAnchorActor>(ABlinkAnchorActor::StaticClass(), Loc, FRotator::ZeroRotator, P))
		{
			StaticActors.Add(A);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------
// Dynamic actors
// ---------------------------------------------------------------------------------------------------------
void AArenaManager::ClearDynamic()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	TArray<AActor*> ToDestroy;
	for (TActorIterator<ABaseEnemy> It(World); It; ++It) { ToDestroy.Add(*It); }
	for (TActorIterator<AKineticProjectile> It(World); It; ++It) { ToDestroy.Add(*It); }
	for (TActorIterator<AShardPickupActor> It(World); It; ++It) { ToDestroy.Add(*It); }
	for (TActorIterator<AKineticFX> It(World); It; ++It) { ToDestroy.Add(*It); }
	for (TActorIterator<APhantomTrailActor> It(World); It; ++It) { ToDestroy.Add(*It); }
	for (TActorIterator<AThrownKatanaActor> It(World); It; ++It) { ToDestroy.Add(*It); }
	for (TActorIterator<AKineticTargetActor> It(World); It; ++It) { ToDestroy.Add(*It); }
	for (TActorIterator<ALaserGateActor> It(World); It; ++It) { ToDestroy.Add(*It); }
	for (AActor* A : ToDestroy)
	{
		if (IsValid(A))
		{
			if (ABaseEnemy* E = Cast<ABaseEnemy>(A))
			{
				E->OnDied.RemoveAll(this);
				if (AController* C = E->GetController())
				{
					C->Destroy();
				}
			}
			A->Destroy();
		}
	}
	AliveEnemies = 0;
	TotalEnemies = 0;
}

ABaseEnemy* AArenaManager::SpawnEnemy(const FArenaEnemySpawn& Spawn)
{
	UWorld* World = GetWorld();
	TSubclassOf<ABaseEnemy> Class;
	switch (Spawn.Type)
	{
	case EEnemyType::Sentinel: Class = ASentinelEnemy::StaticClass(); break;
	case EEnemyType::Rusher: Class = ARusherEnemy::StaticClass(); break;
	case EEnemyType::Aegis: Class = AAegisEnemy::StaticClass(); break;
	case EEnemyType::Valkyrie: Class = AValkyrieEnemy::StaticClass(); break;
	case EEnemyType::Phantasm: Class = APhantasmEnemy::StaticClass(); break;
	case EEnemyType::Turret: Class = ALaserTurretEnemy::StaticClass(); break;
	case EEnemyType::Architect: Class = AArchitectBossEnemy::StaticClass(); break;
	}
	if (!World || !Class)
	{
		return nullptr;
	}
	FVector Loc = Spawn.Location;
	if (Spawn.Type == EEnemyType::Architect)
	{
		Loc.Z += KineticTuning::BossCoreHeight;
	}
	else if (Spawn.Type != EEnemyType::Valkyrie)
	{
		const ABaseEnemy* CDO = Class->GetDefaultObject<ABaseEnemy>();
		const float Half = (CDO && CDO->GetCapsuleComponent()) ? CDO->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 90.f;
		Loc.Z += Half + 4.f;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABaseEnemy* E = World->SpawnActor<ABaseEnemy>(Class, Loc, FRotator(0.f, Spawn.Yaw, 0.f), P);
	if (!E)
	{
		return nullptr;
	}
	E->SetDifficulty(GetDifficulty());
	E->SetDropCard(Spawn.Drop);
	if (ALaserTurretEnemy* T = Cast<ALaserTurretEnemy>(E))
	{
		T->SetHighBeam(Spawn.Variant == 1);
	}
	E->OnDied.AddUObject(this, &AArenaManager::OnEnemyDied);
	++AliveEnemies;
	++TotalEnemies;
	return E;
}

void AArenaManager::SpawnDynamic()
{
	const FArenaLayout* Layout = GetLayout();
	UWorld* World = GetWorld();
	if (!Layout || !World)
	{
		return;
	}
	AliveEnemies = 0;
	TotalEnemies = 0;
	for (const FArenaEnemySpawn& S : Layout->Enemies)
	{
		if (!S.bLoopOnly || Loop >= 1)
		{
			SpawnEnemy(S);
		}
	}
	// Endless density: extra drones above the arena for every loop past the first.
	for (int32 i = 1; i < Loop && i <= 4; ++i)
	{
		FArenaEnemySpawn Extra;
		Extra.Type = EEnemyType::Valkyrie;
		Extra.Location = ArenaCenter + FVector(FMath::Cos(i * 2.1f) * 900.f, FMath::Sin(i * 2.1f) * 900.f, 1100.f);
		SpawnEnemy(Extra);
	}
	SpawnEnvironment(*Layout);
	for (const FArenaPickupSpawn& Pk : Layout->Pickups)
	{
		AShardPickupActor::SpawnPickup(World, Pk.Location, Pk.Card, false);
	}
	if (IsValid(Portal))
	{
		Portal->SetOpen(AliveEnemies == 0);
	}
}

void AArenaManager::OnEnemyDied(ABaseEnemy* Enemy, EKillSource Source)
{
	AliveEnemies = FMath::Max(0, AliveEnemies - 1);
	if (AliveEnemies == 0 && IsValid(Portal) && !Portal->IsOpen())
	{
		Portal->SetOpen(true);
		Announce(TEXT("PORTAL OPEN"));
		if (AKineticCharacter* P = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			P->PlayFinisher(IsValid(Enemy) ? Enemy->GetActorLocation() : P->GetActorLocation());
		}
	}
}

bool AArenaManager::IsPortalOpen() const
{
	return IsValid(Portal) && Portal->IsOpen();
}

// ---------------------------------------------------------------------------------------------------------
// Flow
// ---------------------------------------------------------------------------------------------------------
void AArenaManager::LoadArena(int32 InLayoutIndex, int32 InLoop)
{
	if (Layouts.Num() == 0)
	{
		return;
	}
	LayoutIndex = FMath::Clamp(InLayoutIndex, 0, Layouts.Num() - 1);
	bHasGhostOverride = false;
	Loop = FMath::Max(0, InLoop);
	ClearDynamic();
	ClearGeometry();
	const FArenaLayout& Layout = Layouts[LayoutIndex];
	BuildGeometry(Layout);
	ApplySkybox(Layout);
	ApplyAtmosphere(Layout.Atmosphere);
	ResetArena();
	UE_LOG(LogKinetic, Log, TEXT("Arena loaded: %d %s (loop %d), %d enemies"), LayoutIndex, *Layout.Name, Loop, TotalEnemies);
}

void AArenaManager::ResetArena()
{
	ClearDynamic();
	if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
	{
		Time->ClearAll();
	}
	SpawnDynamic();
	ArenaTime = 0.f;
	bTimerRunning = false;
	bTimerFrozen = false;
	TimeSinceLoad = 0.f;
	Recording = FKineticGhostTrack();
	Recording.Interval = KineticTuning::GhostSampleInterval;
	NextGhostSample = 0.f;

	const FArenaLayout* Layout = GetLayout();
	if (Layout)
	{
		if (AKineticCharacter* Char = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			Char->ResetForArena(Layout->PlayerSpawn, Layout->SpawnYaw);
		}
	}
	RefreshGhost();
}

void AArenaManager::Announce(const FString& Text)
{
	AnnouncementText = Text;
	if (const UWorld* World = GetWorld())
	{
		AnnouncementTime = World->GetRealTimeSeconds();
	}
}

FString AArenaManager::GetAnnouncement(float& OutAge) const
{
	const UWorld* World = GetWorld();
	OutAge = World ? World->GetRealTimeSeconds() - AnnouncementTime : 100.f;
	return AnnouncementText;
}

void AArenaManager::CheckHazards(AKineticCharacter* Player)
{
	if (HazardBoxes.Num() == 0)
	{
		return;
	}
	const FVector P = Player->GetActorLocation();
	for (const FBox& B : HazardBoxes)
	{
		if (B.IsInside(P))
		{
			Player->Kill(B.GetCenter(), EKillSource::Katana, TEXT("RED HAZARD BLOCK"));
			return;
		}
	}
}

void AArenaManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Real = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);
	TimeSinceLoad += Real;

	const FArenaLayout* Layout = GetLayout();
	AKineticCharacter* Player = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Layout || !IsValid(Player) || Player->IsHidden())
	{
		return;
	}

	if (Player->IsAlive())
	{
		if (!bTimerRunning && !bTimerFrozen && Player->HasMovedThisAttempt())
		{
			bTimerRunning = true;
		}
		if (bTimerRunning && !bTimerFrozen)
		{
			if (ArenaTime >= NextGhostSample && ArenaTime < KineticTuning::GhostMaxSeconds)
			{
				const FRotator View = Player->GetControlRotation();
				Recording.Positions.Add(Player->GetActorLocation());
				Recording.YawPitch.Add(FVector2D(View.Yaw, View.Pitch));
				Recording.Time = ArenaTime;
				NextGhostSample += Recording.Interval;
			}
			ArenaTime += Real;
		}
		if (Player->GetActorLocation().Z < Layout->KillZ)
		{
			Player->Kill(Player->GetActorLocation(), EKillSource::Fall, TEXT("FALL"));
		}
		else
		{
			CheckHazards(Player);
		}
	}

	// Enemies that fall off the world die (counts as a kill).
	UWorld* World = GetWorld();
	for (TActorIterator<ABaseEnemy> It(World); It; ++It)
	{
		ABaseEnemy* E = *It;
		if (IsValid(E) && !E->IsDead() && E->GetActorLocation().Z < Layout->KillZ)
		{
			FKineticHit Hit;
			Hit.Source = EKillSource::Fall;
			Hit.From = E->GetActorLocation() + FVector(0.f, 0.f, 100.f);
			Hit.bBreaksShields = true;
			E->ReceiveHit(Hit);
		}
	}
}

void AArenaManager::RefreshGhost()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FKineticGhostTrack* Track = nullptr;
	bool bEnabled = true;
	if (bHasGhostOverride)
	{
		Track = &GhostOverride;
	}
	else if (UKineticGameInstance* GI = GetGameInstance<UKineticGameInstance>())
	{
		if (UKineticSaveGame* Save = GI->GetSave())
		{
			bEnabled = Save->bGhostEnabled;
			Track = Save->Ghosts.Find(LayoutIndex);
		}
	}
	if (!bEnabled || !Track || Track->Positions.Num() < 2)
	{
		if (AGhostRunnerActor* G = Ghost.Get())
		{
			G->Destroy();
		}
		Ghost.Reset();
		return;
	}
	AGhostRunnerActor* G = Ghost.Get();
	if (!G)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		G = World->SpawnActor<AGhostRunnerActor>(AGhostRunnerActor::StaticClass(), FTransform::Identity, P);
		Ghost = G;
	}
	if (G)
	{
		G->Init(this, *Track);
	}
}

// ---------------------------------------------------------------------------------------------------------
// Environment: barrels, laser gates + switches (reset with every attempt)
// ---------------------------------------------------------------------------------------------------------
void AArenaManager::SpawnEnvironment(const FArenaLayout& Layout)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	TArray<FVector> BarrelSpots = Layout.Barrels;
	// Endless: every loop adds a barrel next to a few ground enemies so the chain toys keep scaling up.
	if (Loop >= 1)
	{
		int32 Added = 0;
		for (int32 i = 0; i < Layout.Enemies.Num() && Added < FMath::Min(Loop, 3); ++i)
		{
			const FArenaEnemySpawn& S = Layout.Enemies[i];
			if (S.Type == EEnemyType::Valkyrie)
			{
				continue;
			}
			const float Ang = (i * 2.4f) + Loop;
			BarrelSpots.Add(S.Location + FVector(FMath::Cos(Ang) * 220.f, FMath::Sin(Ang) * 220.f, 0.f));
			++Added;
		}
	}
	for (const FVector& Loc : BarrelSpots)
	{
		World->SpawnActor<AEnergyBarrelActor>(AEnergyBarrelActor::StaticClass(), Loc, FRotator::ZeroRotator, P);
	}
	for (const FArenaLaserGate& G : Layout.LaserGates)
	{
		ALaserGateActor* Gate = World->SpawnActor<ALaserGateActor>(ALaserGateActor::StaticClass(), G.A, FRotator::ZeroRotator, P);
		if (!Gate)
		{
			continue;
		}
		Gate->Setup(G.A, G.B, G.Height);
		if (AEnergySwitchActor* Switch = World->SpawnActor<AEnergySwitchActor>(AEnergySwitchActor::StaticClass(), G.Switch, FRotator::ZeroRotator, P))
		{
			Switch->SetGate(Gate);
		}
	}
}
