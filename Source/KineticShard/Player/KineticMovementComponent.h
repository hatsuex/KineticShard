// Kinetic Shard - high-speed first person movement: momentum cap, slide, wallrun, gravity overrides.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KineticMovementComponent.generated.h"

UCLASS()
class KINETICSHARD_API UKineticMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UKineticMovementComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual float GetMaxSpeed() const override;

	// --- Tuning -----------------------------------------------------------------------------------------
	float BaseWalkSpeed = 1050.f;
	float BaseGravityScale = 1.75f;
	/** Momentum above walk speed bleeds off at this rate while grounded (cm/s^2). */
	float MomentumDecay = 2200.f;

	float SlideBoost = 620.f;
	float SlideMaxSpeed = 2300.f;
	float SlideDecel = 520.f;
	float SlideMaxTime = 1.05f;
	float SlideMinSpeed = 480.f;

	float WallRunSpeed = 1180.f;
	float WallRunMaxTime = 1.9f;
	float WallRunGravity = 0.22f;
	float WallJumpOut = 720.f;
	float WallJumpUp = 820.f;
	float WallJumpForward = 380.f;

	/** Multipliers driven by upgrades (Kinetic Overdrive / Wallrun Surge). */
	float SpeedMultiplier = 1.f;
	float WallRunMultiplier = 1.f;
	/** Katana thrown: lighter and faster (KineticTuning::UnarmedSpeedMultiplier). */
	float UnarmedMultiplier = 1.f;
	/** Flow chain: +5% per level (KineticTuning::FlowSpeedPerLevel). */
	float FlowMultiplier = 1.f;

	// --- Slide -----------------------------------------------------------------------------------------
	bool StartSlide();
	void StopSlide();
	bool IsSliding() const { return bSliding; }

	// --- Wallrun ---------------------------------------------------------------------------------------
	bool IsWallRunning() const { return bWallRunning; }
	/** +1 wall on the right, -1 wall on the left, 0 none. */
	float GetWallSide() const { return bWallRunning ? WallSide : 0.f; }
	FVector GetWallNormal() const { return WallNormal; }
	/** Launches diagonally off the current wall. Returns false when not wall running. */
	bool WallJump();
	void EndWallRun(float Cooldown = 0.25f);

	// --- Overrides -------------------------------------------------------------------------------------
	/** Overrides gravity for Duration seconds (game time). Used by dashes / zips. */
	void SetGravityOverride(float Scale, float Duration);
	void ClearGravityOverride();
	/** Raises the momentum cap so the given horizontal speed is preserved (dash, pads). */
	void PreserveMomentum(float HorizontalSpeed);
	float GetMomentumCap() const { return MomentumCap; }

	/** Fully stops all motion and transient state (arena reset). */
	void HardReset();

private:
	void UpdateSlide(float DeltaTime);
	void TryStartWallRun();
	void UpdateWallRun(float DeltaTime);
	bool TraceWall(const FVector& Direction, FHitResult& OutHit) const;
	bool IsWallRunSurface(const FHitResult& Hit) const;

	bool bSliding = false;
	float SlideTime = 0.f;
	float LastSlideEndTime = -10.f;

	bool bWallRunning = false;
	float WallSide = 0.f;
	FVector WallNormal = FVector::ZeroVector;
	float WallRunTime = 0.f;
	float WallRunCooldownUntil = 0.f;
	FVector LastWallNormal = FVector::ZeroVector;
	float LastWallEndTime = -10.f;

	float GravityOverride = -1.f;
	float GravityOverrideUntil = 0.f;

	float MomentumCap = 1050.f;
};
