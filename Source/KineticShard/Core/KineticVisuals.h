// Kinetic Shard - art direction helpers: Brutalist-Cyber palette, primitive meshes, material instances.
#pragma once

#include "CoreMinimal.h"
#include "Core/ArenaTypes.h"

class UStaticMesh;
class UTexture2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class USceneComponent;
class AActor;
enum class EMedal : uint8;
enum class EUpgradeId : uint8;
enum class EKineticAchievement : uint8;

enum class EKineticShape : uint8
{
	Cube,
	Sphere,
	Cylinder,
	Cone,
	Plane
};

enum class EKineticPBR : uint8
{
	BrutalistConcrete,
	CarbonMetal,
	FloorGrid,
	WallrunCyan,
	HazardIndustrial,
	CrystalShatter
};

/** Optional per-slot overrides when assigning PBR + dynamic glow materials to imported Brutalist-Cyber meshes. */
struct FCyberMaterialOverrides
{
	UMaterialInterface* DarkMetal = nullptr;
	UMaterialInterface* ArmorPlate = nullptr;
	UMaterialInterface* Concrete = nullptr;
	UMaterialInterface* Rubber = nullptr;
	/** Applied to any M_Cyber_Emissive_* slot that has no specific colour override below. */
	UMaterialInterface* EmissiveDefault = nullptr;
	UMaterialInterface* EmissiveCyan = nullptr;
	UMaterialInterface* EmissiveRed = nullptr;
	UMaterialInterface* EmissiveOrange = nullptr;
	UMaterialInterface* EmissiveGold = nullptr;
	UMaterialInterface* EmissivePurple = nullptr;
	UMaterialInterface* EmissiveGreen = nullptr;
};

/** Single source of truth for every colour in the game. Matte dark architecture + sharp functional neon codes. */
namespace KineticPalette
{
	// Architecture (matte, low saturation)
	const FLinearColor Concrete(0.060f, 0.062f, 0.068f);
	const FLinearColor ConcreteLight(0.11f, 0.112f, 0.118f);
	const FLinearColor Wall(0.034f, 0.035f, 0.040f);
	const FLinearColor Pillar(0.022f, 0.023f, 0.027f);
	const FLinearColor Trim(0.55f, 0.62f, 0.70f);

	// Functional colour codes
	const FLinearColor Wallrun(0.0f, 0.85f, 1.0f);
	const FLinearColor JumpPad(1.0f, 0.72f, 0.08f);
	const FLinearColor Grapple(0.10f, 1.0f, 0.45f);
	const FLinearColor PortalLocked(1.0f, 0.06f, 0.08f);
	const FLinearColor PortalOpen(1.0f, 0.90f, 0.62f);
	const FLinearColor Hazard(1.0f, 0.08f, 0.05f);

	// Cards
	const FLinearColor Kunai(0.0f, 0.95f, 1.0f);
	const FLinearColor Scatter(1.0f, 0.55f, 0.02f);
	const FLinearColor Surge(0.58f, 0.22f, 1.0f);
	const FLinearColor Tether(0.08f, 1.0f, 0.42f);
	const FLinearColor Prism(0.78f, 0.96f, 1.0f);
	const FLinearColor Vortex(1.0f, 0.22f, 0.78f);

	// Enemies (light bodies so silhouettes pop against dark concrete)
	const FLinearColor EnemyBody(0.70f, 0.71f, 0.73f);
	const FLinearColor EnemyDark(0.10f, 0.10f, 0.11f);
	const FLinearColor Sentinel(1.0f, 0.04f, 0.06f);
	const FLinearColor Rusher(1.0f, 0.30f, 0.0f);
	const FLinearColor Aegis(0.15f, 0.40f, 1.0f);
	const FLinearColor Valkyrie(1.0f, 0.10f, 0.55f);
	const FLinearColor Phantasm(0.72f, 0.38f, 1.0f);
	const FLinearColor Turret(1.0f, 0.05f, 0.04f);
	const FLinearColor Architect(1.0f, 0.22f, 0.08f);

	// Player weapon
	const FLinearColor Blade(0.92f, 0.95f, 1.0f);
	const FLinearColor BladeEdge(0.55f, 0.95f, 1.0f);
	const FLinearColor Hostile(1.0f, 0.12f, 0.10f);

	FLinearColor CardColor(ECardType Type);
	FLinearColor EnemyColor(EEnemyType Type);
}

namespace KineticVisuals
{
	UStaticMesh* GetMesh(EKineticShape Shape);

	/** Loads a custom mesh from /Game/Meshes/<AssetName>.<AssetName> with caching; returns nullptr if absent. */
	UStaticMesh* GetAssetMesh(const TCHAR* AssetName);

	/** Loads the custom Brutalist-Cyber katana mesh if imported; returns nullptr to fall back to procedural primitives. */
	UStaticMesh* GetKatanaMesh();

	/** Loads one of the 6 imported PBR Material Instances (/Game/Kinetic/Materials/PBR/MI_PBR_*), or nullptr if absent. */
	UMaterialInterface* GetPBRMaterial(EKineticPBR Type);

	/** Creates a MID wrapping a PBR material (with optional UVTiling / RoughnessMult / EmissiveBoost overrides), falling back to MakeSurface. */
	UMaterialInstanceDynamic* MakePBR(UObject* Outer, EKineticPBR Type, const FLinearColor& FallbackColor,
		float UVTiling = 1.f, float RoughnessMult = 1.f, float EmissiveBoost = -1.f);

	/** Assigns PBR + emissive materials onto an imported mesh by inspecting its M_Cyber_* material slot names. */
	void ApplyCyberMaterials(UStaticMeshComponent* Comp, UObject* Outer, const FCyberMaterialOverrides& Overrides = FCyberMaterialOverrides());

	/** Lit matte surface (concrete). Emissive optional. */
	UMaterialInstanceDynamic* MakeSurface(UObject* Outer, const FLinearColor& Color, float Roughness = 0.82f,
		const FLinearColor& Emissive = FLinearColor::Black, float EmissiveStrength = 0.f, float PanelScale = 400.f);

	/** Unlit opaque emissive (neon strips, cores, eyes). */
	UMaterialInstanceDynamic* MakeGlow(UObject* Outer, const FLinearColor& Color, float Strength = 6.f);

	/** Additive translucent (lasers, trails, shockwaves). */
	UMaterialInstanceDynamic* MakeAdditive(UObject* Outer, const FLinearColor& Color, float Strength = 4.f, float Opacity = 1.f);

	/** Loads a Texture2D by full object path with GC-safe caching; returns nullptr if absent. */
	UTexture2D* GetTexture(const TCHAR* ObjectPath);

	/** Asset path lookup helpers for imported UI icons, skyboxes, decals and VFX masks. */
	const TCHAR* CardIconPath(ECardType Type);
	const TCHAR* MedalIconPath(EMedal Medal);
	const TCHAR* UpgradeIconPath(EUpgradeId Id);
	const TCHAR* AchievementIconPath(EKineticAchievement Id);
	const TCHAR* SkyboxPathForArena(int32 LayoutIndex, bool bBoss);
	const TCHAR* SectorDecalPathForArena(int32 LayoutIndex, bool bBoss);

	/** Equirectangular 4K skybox MID (M_KS_Skybox), or nullptr if the material/texture is absent. */
	UMaterialInstanceDynamic* MakeSkybox(UObject* Outer, const TCHAR* SkyTexPath, float Brightness = 0.72f, float YawOffset = 0.f, const FLinearColor& Tint = FLinearColor::White);

	/** Deferred decal MID (M_KS_Decal), or nullptr if the material/texture is absent. */
	UMaterialInstanceDynamic* MakeDecal(UObject* Outer, const TCHAR* ColorTexPath, const TCHAR* EmissiveTexPath = nullptr,
		float EmissiveBoost = 0.f, float Opacity = 1.f, const FLinearColor& ColorTint = FLinearColor::White, const FLinearColor& EmissiveTint = FLinearColor::White);

	/** True if the VFX mask material and this mask texture both loaded (else MakeVFXMask falls back to a solid additive). */
	bool HasVFXMask(const TCHAR* MaskTexPath);
	/** Additive translucent grayscale VFX mask (M_KS_VFX_Mask), falling back to MakeAdditive. */
	UMaterialInstanceDynamic* MakeVFXMask(UObject* Outer, const TCHAR* MaskTexPath, const FLinearColor& Color,
		float Strength = 5.f, float Opacity = 1.f, float UVTiling = 1.f, float ScrollSpeed = 0.f);

	/** Additive flow-distorted portal energy disc (M_KS_PortalVFX), falling back to MakeAdditive. */
	UMaterialInstanceDynamic* MakePortalVFX(UObject* Outer, const FLinearColor& Color, float Strength = 5.5f, float Opacity = 0.9f);

	/** Additive fresnel / hexagonal energy shield (prefers M_KS_HexShield, falls back to M_KS_Shield). */
	UMaterialInstanceDynamic* MakeShield(UObject* Outer, const FLinearColor& Color, float Strength = 3.f, float UVTiling = 4.f);

	/** Creates, registers and attaches a primitive mesh component at runtime. */
	UStaticMeshComponent* AddPart(AActor* Owner, USceneComponent* Parent, EKineticShape Shape,
		const FVector& RelLocation, const FVector& Scale, const FRotator& RelRotation, UMaterialInterface* Material,
		bool bCollision = false, bool bCastShadow = true);

	/** Creates, registers and attaches a custom static mesh component at runtime. */
	UStaticMeshComponent* AddStaticMesh(AActor* Owner, USceneComponent* Parent, UStaticMesh* Mesh,
		const FVector& RelLocation, const FVector& Scale, const FRotator& RelRotation,
		bool bCollision = false, bool bCastShadow = true);

	/** Unit-cube sized scale for a box of given size (engine cube is 100cm). */
	inline FVector CubeScale(const FVector& SizeCm) { return SizeCm / 100.f; }

	/** Sets the Opacity scalar on an additive MID (no-op when invalid). */
	void SetOpacity(UMaterialInstanceDynamic* MID, float Opacity);
	void SetColor(UMaterialInstanceDynamic* MID, const FLinearColor& Color);
	void SetStrength(UMaterialInstanceDynamic* MID, float Strength);
}
