// Kinetic Shard - green diamond grapple anchor (Tether sacrifice target).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GrappleAnchorActor.generated.h"

class UMaterialInstanceDynamic;

UCLASS()
class KINETICSHARD_API AGrappleAnchorActor : public AActor
{
	GENERATED_BODY()

public:
	AGrappleAnchorActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** True when the player is aiming at this anchor within zip range (HUD / glow feedback). */
	bool IsTargeted() const { return bTargeted; }

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Spinner;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlowMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ShellMID;

	float Age = 0.f;
	bool bTargeted = false;
};
