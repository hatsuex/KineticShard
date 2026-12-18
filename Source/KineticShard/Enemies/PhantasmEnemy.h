// Kinetic Shard - Phantasm: agile violet duelist. Blinks sideways when the player closes in, answers every
// blink with a quick deflectable shot, and is exposed once its blink charges are spent.
#pragma once

#include "CoreMinimal.h"
#include "Enemies/BaseEnemy.h"
#include "PhantasmEnemy.generated.h"

UCLASS()
class KINETICSHARD_API APhantasmEnemy : public ABaseEnemy
{
	GENERATED_BODY()

public:
	APhantasmEnemy();
	virtual FVector GetAimPoint() const override { return GetActorLocation() + FVector(0.f, 0.f, 25.f); }
	int32 GetBlinksLeft() const { return BlinksLeft; }

protected:
	virtual void BuildVisual() override;
	virtual void TickAI(float DeltaSeconds, AKineticCharacter* Player) override;
	virtual void OnStunned() override;

	bool TryBlink(const FVector& PlayerLoc);
	bool IsValidBlinkSpot(const FVector& From, const FVector& Dest) const;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> Halo;
	int32 BlinksLeft = 2;
	float BlinkCooldown = 0.f;
	float RechargeTimer = 0.f;
	float PendingShot = -1.f;
	float Side = 1.f;
};
