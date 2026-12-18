// Kinetic Shard - Soul Card inventory: slots, cycling, card attacks (LMB/F) and sacrifices (RMB).
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/ArenaTypes.h"
#include "CardInventoryComponent.generated.h"

class AKineticCharacter;

UCLASS(ClassGroup = (Kinetic), meta = (BlueprintSpawnableComponent))
class KINETICSHARD_API UCardInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCardInventoryComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	bool AddCard(ECardType Card);
	/** Perfect deflect reward: gives back the last spent Soul Card if a slot is free. Returns the card or None. */
	ECardType RefundLastUsed();
	void Cycle(int32 Direction);
	void Clear();

	/** Uses the active card's weapon attack (card is consumed). */
	bool UseAttack();
	/** Sacrifices the active card for its movement ability. */
	bool Sacrifice();

	ECardType GetActiveCard() const;
	int32 GetActiveIndex() const { return ActiveIndex; }
	const TArray<ECardType>& GetSlots() const { return Slots; }
	int32 GetMaxSlots() const { return MaxSlots; }
	void SetMaxSlots(int32 InMax);
	bool HasAnyCard() const { return Slots.Num() > 0; }

	void NotifyFull();
	/** Short HUD feedback text (e.g. "SLOTS FULL") and its age in seconds. */
	const FString& GetFeedback() const { return Feedback; }
	float GetFeedbackAge() const;
	/** Time (world seconds) of the last card use, for HUD flashes. */
	float GetLastUseTime() const { return LastUseTime; }
	ECardType GetLastUsedCard() const { return LastUsedCard; }

	// Upgrade flags
	bool bRicochetKunai = false;
	bool bShatterWave = false;
	bool bCardEcho = false;

	void SetFeedback(const FString& Text);

protected:
	AKineticCharacter* GetKineticOwner() const;
	ECardType RemoveActive();

	void AttackKunai();
	void AttackScatter();
	void AttackSurge();
	void AttackTether();
	void AttackPrism();
	void AttackVortex();
	void SacrificeVortex();
	void TryEcho(ECardType Card);
	void FireTetherBolt();
	void TriggerShatterWave();

	TArray<ECardType> Slots;
	int32 MaxSlots = 2;
	int32 ActiveIndex = 0;

	int32 PendingTetherShots = 0;
	float TetherTimer = 0.f;

	FString Feedback;
	float FeedbackTime = -10.f;
	float LastUseTime = -10.f;
	ECardType LastUsedCard = ECardType::None;
};
