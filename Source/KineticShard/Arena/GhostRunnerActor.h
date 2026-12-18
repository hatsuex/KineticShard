// Kinetic Shard - speedrun ghost: replays the best recorded run of the current arena as a translucent cyan silhouette.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/KineticSaveGame.h"
#include "GhostRunnerActor.generated.h"

class UMaterialInstanceDynamic;
class AArenaManager;

UCLASS()
class KINETICSHARD_API AGhostRunnerActor : public AActor
{
	GENERATED_BODY()

public:
	AGhostRunnerActor();
	virtual void Tick(float DeltaSeconds) override;

	void Init(AArenaManager* InArena, const FKineticGhostTrack& InTrack);
	float GetTrackTime() const { return Track.Time; }

protected:
	void Build();
	bool Sample(float Time, FVector& OutPos, FVector2D& OutView) const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Body;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BodyMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> EdgeMID;

	TWeakObjectPtr<AArenaManager> Arena;
	FKineticGhostTrack Track;
};
