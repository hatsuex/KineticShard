// Kinetic Shard - first person player character.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Core/ArenaTypes.h"
#include "Core/KineticTuning.h"
#include "KineticCharacter.generated.h"

class UCameraComponent;
class USceneComponent;
class UKineticMovementComponent;
class UFirstPersonKatanaComponent;
class UCardInventoryComponent;
class UUpgradeManagerComponent;

UCLASS()
class KINETICSHARD_API AKineticCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AKineticCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;

	// --- Input (routed by AKineticPlayerController) ------------------------------------------------------
	void InputMove(const FVector2D& Axis);
	void InputLook(const FVector2D& Axis);
	void InputJumpPressed();
	void InputJumpReleased();
	void InputSlidePressed();
	void InputSlideReleased();
	void InputSlash();
	void InputCardAttack();
	void InputSacrificePressed();
	void InputSacrificeReleased();
	void InputCycleCard(int32 Direction);
	void InputThrowKatana();
	void InputBlink();
	void InputSensoryPressed();
	void InputSensoryReleased();

	// --- Game feel ---------------------------------------------------------------------------------------
	/** Adds camera trauma (0..1). Shake scales with trauma^2. Runs on real time so hitstop never freezes it. */
	void AddTrauma(float Amount);
	/** Temporary FOV widening impulse in degrees. */
	void AddFOVKick(float Degrees);

	// --- Queries -----------------------------------------------------------------------------------------
	UCameraComponent* GetCamera() const { return Camera; }
	UKineticMovementComponent* GetKineticMovement() const { return KineticMovement; }
	UFirstPersonKatanaComponent* GetKatana() const { return Katana; }
	UCardInventoryComponent* GetCards() const { return Cards; }

	// Upgrade flags (applied by UUpgradeManagerComponent)
	bool bTimeDilator = false;
	bool bBloodReset = false;
	bool bPhantomDash = false;
	bool bMeteorRadius = false;
	// Phase 6 upgrades
	float ThrowSpeedMultiplier = 1.f;
	float ThrowWidthMultiplier = 1.f;
	float RecallWidthMultiplier = 1.f;
	float BlinkExitMultiplier = 1.f;
	float SensoryCapacityMultiplier = 1.f;
	float FlowWindowBonus = 0.f;
	int32 MaxBlinkCharges = 1;
	bool bAfterburner = false;
	float GetSensoryMax() const;
	float GetFlowWindow() const;
	bool bSecondWindReady = false;
	float SlamRadius = 650.f;
	UUpgradeManagerComponent* GetUpgrades() const;
	FVector GetViewLocation() const;
	FVector GetViewDirection() const;
	float GetHorizontalSpeed() const;
	bool IsAlive() const { return !bDead; }
	bool IsInvulnerable() const;
	bool HasMovedThisAttempt() const { return bHasMovedThisAttempt; }

	// --- Abilities used by cards -------------------------------------------------------------------------
	void PerformAirDash();
	/** PRISM sacrifice: invulnerable super-dash along the view direction. */
	void PerformPrismDash();
	/** Last kill of an arena: short slow-mo + FOV zoom toward the kill. */
	void PlayFinisher(const FVector& KillLocation);
	void PerformBlastJump();
	void PerformMeteorSlam();
	bool PerformGrappleZip();
	/** Jump pad launch: sets vertical velocity, adds horizontal push, refunds the air jump. */
	void ApplyLaunch(const FVector& Launch);
	void GrantInvulnerability(float Seconds);
	void RestoreAirJumps();
	bool IsSlamming() const { return bSlamming; }
	bool IsZipping() const { return bZipping; }

	// --- Life cycle --------------------------------------------------------------------------------------
	/** Lethal hit. Returns true if the player actually died (false when invulnerable / saved). */
	/** Cause is shown on the death banner ("KILLED BY: ..."); null = derived from Source. */
	bool Kill(const FVector& FromLocation, EKillSource Source, const TCHAR* Cause = nullptr);
	const FString& GetDeathCause() const { return DeathCause; }
	/** Called by the arena on reset: teleport, zero velocity, clear transient state. */
	void ResetForArena(const FVector& Location, float Yaw);
	/** Freezes / unfreezes the pawn (menus). */
	void SetGameplayEnabled(bool bEnabled);

	/** Called by enemy kill logic so upgrades and HUD can react. */
	void NotifyEnemyKilled(class ABaseEnemy* Enemy, EKillSource Source);

	// --- Katana throw / blink-strike -----------------------------------------------------------------------
	/** Called by the thrown katana when it reaches the hand. */
	/** bApplyThrowCooldown: a recall / missed throw coming home starts the throw cooldown (a blink does not). */
	void CatchKatana(bool bApplyThrowCooldown = false);
	/** 0 = ready .. 1 = just started (HUD fill on the katana icon). */
	float GetLastBlinkTime() const { return LastBlinkTime; }
	/** Automation: mark a blink arrival now (enemy reaction test). */
	void DebugMarkBlink() { LastBlinkTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f; }
	float GetThrowCooldown01() const { return ThrowCooldown > 0.f ? ThrowCooldown / KineticTuning::ThrowCooldownTime : 0.f; }
	bool IsKatanaInHand() const { return bKatanaInHand; }
	class AThrownKatanaActor* GetThrownKatana() const;

	// --- Sensory boost / perfect deflect / HUD feedback -----------------------------------------------------
	float GetSensoryEnergy01() const;
	bool IsSensoryActive() const { return bSensoryActive; }
	float GetLastPerfectDeflectTime() const { return LastPerfectDeflectTime; }
	float GetLastKillRealTime() const { return LastKillRealTime; }
	float GetLastHitRealTime() const { return LastHitRealTime; }
	float GetLastBlinkRealTime() const { return LastBlinkRealTime; }
	void NotifyHitFeedback();
	void NotifyPerfectDeflect(const FVector& Location);

	// --- Blink charges ---------------------------------------------------------------------------------------
	int32 GetBlinkCharges() const { return BlinkCharges; }
	/** 0..1 progress of the next blink charge (1 = full). */
	float GetBlinkRecharge01() const;
	void RefillBlink();

	// --- User view settings (pause menu) -------------------------------------------------------------------
	/** Re-reads FOV and screen shake from the save. */
	void RefreshUserSettings();

	// --- Flow multiplier + style tags ------------------------------------------------------------------------
	struct FStyleTag
	{
		FString Text;
		int32 Points = 0;
		FLinearColor Color = FLinearColor::White;
		float RealTime = 0.f;
	};
	int32 GetFlowLevel() const { return FlowLevel; }
	/** 0..1 time left in the current flow window. */
	float GetFlow01() const;
	const TArray<FStyleTag>& GetStyleTags() const { return StyleTags; }
	void PushStyleTag(const FString& Text, const FLinearColor& Color, int32 Points);
	void SetKillContext(EKineticKillContext InContext) { KillContext = InContext; }
	EKineticKillContext GetKillContext() const { return KillContext; }
	/** Run statistics for achievements. */
	int32 GetAttemptPerfectDeflects() const { return AttemptPerfectDeflects; }

protected:
	void TickJumpBuffer(float DeltaSeconds);
	bool TryJump(bool bAllowAirJump);
	void DoGroundJump();
	void UpdateCamera(float DeltaSeconds, float RealDelta);
	void UpdateAbilities(float DeltaSeconds);
	void EndZip(bool bArrived);
	void ExecuteSlamImpact();
	void UpdateSensory(float RealDelta);
	void TryMantle();
	void UpdateMantle(float DeltaSeconds);
	void DropThrownKatana();

	UPROPERTY(VisibleAnywhere, Category = "Kinetic")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "Kinetic")
	TObjectPtr<UFirstPersonKatanaComponent> Katana;

	UPROPERTY(VisibleAnywhere, Category = "Kinetic")
	TObjectPtr<UCardInventoryComponent> Cards;

	UPROPERTY(VisibleAnywhere, Category = "Kinetic")
	TObjectPtr<UUpgradeManagerComponent> Upgrades;

	UPROPERTY(Transient)
	TObjectPtr<UKineticMovementComponent> KineticMovement;

	// Jump state
	float JumpBufferTimer = 0.f;
	float LastGroundedTime = -10.f;
	bool bJumpedSinceGrounded = false;
	int32 AirJumpsLeft = 1;
	int32 MaxAirJumps = 1;
	bool bSlideHeld = false;

	// Camera state
	float BaseFOV = 90.f;
	float MaxFOV = 108.f;
	float CurrentFOV = 90.f;
	float FOVKick = 0.f;
	float CurrentRoll = 0.f;
	float CameraHeight = 64.f;
	float CurrentCameraHeight = 64.f;
	float Trauma = 0.f;
	float ShakeTime = 0.f;
	float BobPhase = 0.f;
	float LastStepPhase = 0.f;
	float LandDip = 0.f;
	FVector2D LastMoveInput = FVector2D::ZeroVector;

	// Ability state
	bool bDead = false;
	bool bHasMovedThisAttempt = false;
	float InvulnerableUntil = 0.f;
	bool bDashing = false;
	float DashEndTime = 0.f;
	FVector DashDirection = FVector::ZeroVector;
	FVector DashStart = FVector::ZeroVector;
	bool bSlamming = false;
	float SlamStartZ = 0.f;
	bool bZipping = false;
	float ZipEndTime = 0.f;
	TWeakObjectPtr<AActor> ZipTarget;
	FVector ZipPoint = FVector::ZeroVector;
	bool bSacrificeHeld = false;
	float SacrificeHeldTime = 0.f;

	// Katana throw state
	TWeakObjectPtr<class AThrownKatanaActor> ThrownKatana;
	bool bKatanaInHand = true;
	float LastBlinkTime = -10.f;
	int32 BlinkCharges = 1;
	FString DeathCause;
	float ThrowCooldown = 0.f;
	float BlinkRechargeTimer = 0.f;
	float ShakeScale = 1.f;
	int32 FlowLevel = 0;
	float FlowTimer = 0.f;
	TArray<FStyleTag> StyleTags;
	EKineticKillContext KillContext = EKineticKillContext::None;
	int32 AttemptPerfectDeflects = 0;
	int32 BarrelChainKills = 0;
	float LastBarrelKillTime = -100.f;
	bool bAfterburnerUsed = false;
	float FinisherZoomTimer = 0.f;
	void UpdateFlow(float DeltaSeconds);
	void OnKillForStyle(class ABaseEnemy* Enemy, EKillSource Source);
	void ResetFlow();

	// Sensory boost / mantle / perfect deflect
	bool bSensoryHeld = false;
	bool bSensoryActive = false;
	float SensoryEnergy = 1.5f;
	float LastMantleTime = -10.f;
	float LastPerfectDeflectTime = -10.f;
	float LastKillRealTime = -10.f;
	float LastHitRealTime = -10.f;
	float LastBlinkRealTime = -10.f;
	bool bMantling = false;
	float MantleAlpha = 0.f;
	FVector MantleFrom = FVector::ZeroVector;
	FVector MantleTo = FVector::ZeroVector;
	FVector MantleExitVelocity = FVector::ZeroVector;
};
