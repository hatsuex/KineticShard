// Kinetic Shard - thrown katana: spins along a straight line killing enemies, sticks into architecture,
// flies back to the player on recall (killing on the way back) and anchors the Blink-Strike teleport.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ThrownKatanaActor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class AKineticCharacter;

UENUM()
enum class EThrownKatanaState : uint8
{
	Flying,
	Stuck,
	Returning
};

UCLASS()
class KINETICSHARD_API AThrownKatanaActor : public AActor
{
	GENERATED_BODY()

public:
	AThrownKatanaActor();
	virtual void Tick(float DeltaSeconds) override;

	static AThrownKatanaActor* Throw(AKineticCharacter* Owner, const FVector& Start, const FVector& Direction, bool bBreaksShields);

	/** Starts flying back to the owner (from the air or from a surface). */
	void Recall();
	EThrownKatanaState GetState() const { return State; }
	bool IsStuck() const { return State == EThrownKatanaState::Stuck; }
	const FVector& GetStuckNormal() const { return StuckNormal; }
	const FVector& GetStuckPoint() const { return StuckPoint; }
	/** Crystal blink anchor the blade is lodged in (free blink + vertical pop), if any. */
	class ABlinkAnchorActor* GetStuckAnchor() const { return StuckAnchor.Get(); }

protected:
	void Build();
	void StickInto(const FVector& Point, const FVector& Normal);
	void SweepKills(const FVector& From, const FVector& To);
	void Catch();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Spinner;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ThrownRing;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Streak;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> Marker;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> EdgeMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> StreakMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MarkerMID;

	TWeakObjectPtr<AKineticCharacter> OwnerChar;
	TWeakObjectPtr<class ABlinkAnchorActor> StuckAnchor;
	EThrownKatanaState State = EThrownKatanaState::Flying;
	FVector Velocity = FVector::ZeroVector;
	FVector TravelDir = FVector::ForwardVector;
	FVector StuckNormal = FVector::UpVector;
	FVector StuckPoint = FVector::ZeroVector;
	float Travelled = 0.f;
	float Age = 0.f;
	float StateTime = 0.f;
	bool bBreaksShields = false;
};
