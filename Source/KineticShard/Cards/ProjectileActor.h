// Kinetic Shard - fast kinematic projectile (enemy plasma, Tether bolts, deflected shots). No physics, manual sweeps.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/ArenaTypes.h"
#include "ProjectileActor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UENUM()
enum class EProjectileTeam : uint8
{
	Hostile,
	Friendly
};

UCLASS()
class KINETICSHARD_API AKineticProjectile : public AActor
{
	GENERATED_BODY()

public:
	AKineticProjectile();

	virtual void Tick(float DeltaSeconds) override;

	static AKineticProjectile* Fire(UWorld* World, const FVector& Location, const FVector& Velocity, EProjectileTeam Team,
		const FLinearColor& Color, EKillSource Source, AActor* InstigatorActor);

	/** Reflects the shot back as a friendly projectile. Optional homing target. */
	void Deflect(const FVector& NewDirection, float SpeedMultiplier, AActor* HomingTarget);

	void SetHoming(AActor* Target) { Homing = Target; }
	bool IsHostile() const { return Team == EProjectileTeam::Hostile; }
	bool WasDeflected() const { return bDeflected; }
	FVector GetShotVelocity() const { return ShotVelocity; }
	AActor* GetShooter() const { return InstigatorRef.Get(); }
	float GetRadius() const { return Radius; }

	/** Removes the projectile with a small spark. */
	void Expire(bool bSpark);

protected:
	void Setup(const FVector& Velocity, EProjectileTeam InTeam, const FLinearColor& Color, EKillSource InSource);
	void UpdateVisual();
	bool StepHostile(const FVector& From, const FVector& To);
	bool StepFriendly(const FVector& From, const FVector& To);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Core;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Streak;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CoreMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> StreakMID;

	FVector ShotVelocity = FVector::ZeroVector;
	EProjectileTeam Team = EProjectileTeam::Hostile;
	EKillSource Source = EKillSource::DeflectedShot;
	FLinearColor ShotColor = FLinearColor::Red;
	float Radius = 14.f;
	float Life = 0.f;
	float MaxLife = 5.f;
	bool bDeflected = false;
	TWeakObjectPtr<AActor> Homing;
	TWeakObjectPtr<AActor> InstigatorRef;
};
