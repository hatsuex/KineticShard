// Kinetic Shard - exit portal. Red & sealed until every enemy is dead, then bright white-gold.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ExitPortalActor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class KINETICSHARD_API AExitPortalActor : public AActor
{
	GENERATED_BODY()

public:
	AExitPortalActor();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	void SetOpen(bool bOpen);
	bool IsOpen() const { return bIsOpen; }

protected:
	void Build();
	void ApplyColors();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Ring;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FrameMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CoreMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BeamMID;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> AmbientAudio;

	bool bIsOpen = false;
	bool bTriggered = false;
	float Age = 0.f;
	float OpenTime = -10.f;
};
