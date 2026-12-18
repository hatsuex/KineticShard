// Kinetic Shard - lethal red laser gate and the cyan energy switch that shuts it down.
// Slash the switch or throw the katana into it: the gate powers off for the rest of the attempt.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Arena/KineticTargetActor.h"
#include "LaserGateActor.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class AEnergySwitchActor;

UCLASS()
class KINETICSHARD_API ALaserGateActor : public AActor
{
	GENERATED_BODY()

public:
	ALaserGateActor();
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Builds posts + beams between two surface points. */
	void Setup(const FVector& InA, const FVector& InB, float InHeight);
	void ShutDown();
	bool IsActive() const { return bActive; }
	/** Lowest / highest beam (HUD + tests). */
	FVector GetMidPoint() const { return (A + B) * 0.5f + FVector(0.f, 0.f, Height * 0.5f); }

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Beams;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BeamMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CoreMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LampMID;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> HumAudio;

	FVector A = FVector::ZeroVector;
	FVector B = FVector::ZeroVector;
	float Height = 280.f;
	float Age = 0.f;
	float Fade = 1.f;
	bool bActive = true;
};

UCLASS()
class KINETICSHARD_API AEnergySwitchActor : public AKineticTargetActor
{
	GENERATED_BODY()

public:
	AEnergySwitchActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void SetGate(ALaserGateActor* InGate) { Gate = InGate; }
	virtual FVector GetStrikePoint() const override { return GetActorLocation() + FVector(0.f, 0.f, 110.f); }
	virtual float GetStrikeRadius() const override;
	virtual bool OnStruck(const FKineticHit& Hit) override;

protected:
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Spinner;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlowMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> RingMID;
	TWeakObjectPtr<ALaserGateActor> Gate;
	float Age = 0.f;
};
