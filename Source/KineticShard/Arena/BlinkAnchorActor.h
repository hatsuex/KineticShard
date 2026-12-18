// Kinetic Shard - floating cyan crystal cube. The thrown katana snaps into it (magnet radius); blinking to an
// anchor is free (no charge spent) and pops the player upward with the air jumps restored.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BlinkAnchorActor.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UCLASS()
class KINETICSHARD_API ABlinkAnchorActor : public AActor
{
	GENERATED_BODY()

public:
	ABlinkAnchorActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Visual + audio feedback when the katana sticks / the player blinks here. */
	void NotifyKatanaStuck(bool bStuck);
	void NotifyBlinked();
	bool HasKatana() const { return bHasKatana; }

	/** Closest anchor to the segment within the magnet radius (thrown katana homing). */
	static ABlinkAnchorActor* FindAlongSegment(const UWorld* World, const FVector& From, const FVector& To, float Radius);

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Spinner;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Crystal;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlowMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> HaloMID;
	float Age = 0.f;
	float Flash = 0.f;
	float AimGlow = 0.f;
public:
	bool IsAimHighlighted() const { return AimGlow > 0.5f; }
protected:
	bool bHasKatana = false;
};
