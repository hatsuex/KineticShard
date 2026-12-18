// Kinetic Shard - lightweight procedural FX built from primitive meshes (no Niagara assets needed).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KineticFX.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UENUM()
enum class EKineticFXType : uint8
{
	Shatter,    // enemy death: kinetic fragment burst
	Spark,      // small impact / deflect spark
	Ring,       // expanding shockwave ring
	Beam,       // fading straight beam (kunai, surge, tracers)
	Pillar,     // vertical light pillar (portal / pickups feedback)
	Decal       // temporary fading world decal (katana slash scar, explosion scorch)
};

UCLASS()
class KINETICSHARD_API AKineticFX : public AActor
{
	GENERATED_BODY()

public:
	AKineticFX();

	virtual void Tick(float DeltaSeconds) override;

	static AKineticFX* SpawnShatter(UWorld* World, const FVector& Location, const FLinearColor& Accent, const FLinearColor& Body, const FVector& Impulse, float Scale = 1.f);
	static AKineticFX* SpawnSpark(UWorld* World, const FVector& Location, const FLinearColor& Color, float Scale = 1.f);
	static AKineticFX* SpawnRing(UWorld* World, const FVector& Location, const FLinearColor& Color, float Radius, float Duration = 0.35f);
	static AKineticFX* SpawnBeam(UWorld* World, const FVector& From, const FVector& To, const FLinearColor& Color, float Width = 6.f, float Duration = 0.18f);
	static AKineticFX* SpawnPillar(UWorld* World, const FVector& Location, const FLinearColor& Color, float Height = 1200.f, float Duration = 0.6f);
	static AKineticFX* SpawnDecal(UWorld* World, const FVector& Location, const FVector& Normal, const FVector& DecalSize,
		const TCHAR* ColorTexPath, const TCHAR* EmissiveTexPath = nullptr, float EmissiveBoost = 0.f, float Duration = 16.f, float RollDeg = 0.f);

protected:
	struct FFragment
	{
		TWeakObjectPtr<UStaticMeshComponent> Comp;
		FVector Velocity = FVector::ZeroVector;
		FRotator Spin = FRotator::ZeroRotator;
		FVector BaseScale = FVector::OneVector;
	};

	void Init(EKineticFXType InType, float InDuration);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> FadeMIDs;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY(Transient)
	TObjectPtr<class UDecalComponent> DecalComp;

	TArray<FFragment> Fragments;
	EKineticFXType Type = EKineticFXType::Spark;
	float Age = 0.f;
	float Duration = 0.5f;
	float RingRadius = 400.f;
	FVector BeamScale = FVector::OneVector;
};
