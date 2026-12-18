// Kinetic Shard - owns the run's upgrades: draft rolls, applying flags to the player's components,
// and the runtime upgrades (Kinetic Overdrive stacks, Vampire Shard counter, Second Wind).
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Roguelike/UpgradeData.h"
#include "Core/ArenaTypes.h"
#include "UpgradeManagerComponent.generated.h"

class AKineticCharacter;

UCLASS(ClassGroup = (Kinetic))
class KINETICSHARD_API UUpgradeManagerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUpgradeManagerComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	bool Has(EUpgradeId Id) const { return Owned.Contains(static_cast<uint8>(Id)); }
	const TArray<uint8>& GetOwned() const { return Owned; }
	void Grant(uint8 Id);
	/** Up to Count distinct upgrades the player does not own yet. */
	TArray<uint8> RollDraft(int32 Count) const;
	/** New run: removes every upgrade and restores base tuning. */
	void ResetRun();
	/** Each arena attempt: re-arms Second Wind, clears Overdrive and the Vampire counter. */
	void OnAttemptStart();
	void OnKill(EKillSource Source);
	/** Consumes Second Wind if armed. */
	bool TryConsumeSecondWind();

	int32 GetOverdriveStacks() const { return OverdriveStacks; }
	float GetOverdriveRemaining() const { return OverdriveTimer; }
	int32 GetVampireCounter() const { return VampireKills; }
	bool IsSecondWindArmed() const { return bSecondWindArmed; }

protected:
	AKineticCharacter* GetCharacter() const;
	void ApplyAll();
	void ApplySpeed();

	TArray<uint8> Owned;
	int32 OverdriveStacks = 0;
	float OverdriveTimer = 0.f;
	int32 VampireKills = 0;
	bool bSecondWindArmed = false;
};
