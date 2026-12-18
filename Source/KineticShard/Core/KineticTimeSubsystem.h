// Kinetic Shard - real-time driven time dilation: hitstop + slow motion requests, never leaves dangling timers.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "KineticTimeSubsystem.generated.h"

UCLASS()
class KINETICSHARD_API UKineticTimeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual ETickableTickType GetTickableTickType() const override { return ETickableTickType::Always; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual void Deinitialize() override;

	/** Freezes time to Scale for Duration real seconds (default spec: 0.04s @ 0.05). */
	void Hitstop(float Duration = 0.04f, float Scale = 0.05f);

	/** Keyed slow motion: re-requesting a key refreshes it. Duration < 0 = until cleared. */
	void RequestSlowMo(FName Key, float Scale, float Duration);
	void ClearSlowMo(FName Key);

	/** Drops every request and restores 1.0 immediately (arena reset / menus). */
	void ClearAll();

	float GetCurrentDilation() const { return CurrentDilation; }

	static UKineticTimeSubsystem* Get(const UObject* WorldContext);

private:
	struct FSlowRequest
	{
		float Scale = 1.f;
		float Remaining = -1.f;
	};

	void Apply(float Dilation);

	float HitstopRemaining = 0.f;
	float HitstopScale = 1.f;
	TMap<FName, FSlowRequest> SlowRequests;
	float CurrentDilation = 1.f;
};
