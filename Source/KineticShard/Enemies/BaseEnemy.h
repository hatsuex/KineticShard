// Kinetic Shard - base class for all one-hit enemies: shield rules, stun, death shatter, card drops, simple AI tick.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Core/ArenaTypes.h"
#include "Core/KineticVisuals.h"
#include "BaseEnemy.generated.h"

class AKineticCharacter;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class ABaseEnemy;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnKineticEnemyDied, ABaseEnemy* /*Enemy*/, EKillSource /*Source*/);

UENUM()
enum class EEnemyHitResult : uint8
{
	Killed,
	Blocked,
	Ignored
};

/** Describes an attack hitting an enemy. */
struct FKineticHit
{
	EKillSource Source = EKillSource::Katana;
	/** Where the attack comes from (used for shield facing). */
	FVector From = FVector::ZeroVector;
	/** Ignores shields (Scatter, Slam, deflected shots, Shield Breaker...). */
	bool bBreaksShields = false;
	/** Push applied to the death fragments. */
	FVector Impulse = FVector::ZeroVector;
};

UCLASS(Abstract)
class KINETICSHARD_API ABaseEnemy : public ACharacter
{
	GENERATED_BODY()

public:
	ABaseEnemy();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Applies an attack. One hit kills unless a shield blocks it. */
	EEnemyHitResult ReceiveHit(const FKineticHit& Hit);

	/** Lets special enemies (boss) absorb a hit instead of dying. Return true with OutResult set to handle it. */
	virtual bool AbsorbHit(const FKineticHit& Hit, EEnemyHitResult& OutResult) { return false; }
	/** Extra hit tolerance for large enemies (combat segment / radius queries). */
	virtual float GetHitRadiusBonus() const { return 0.f; }

	/** Shield check (Aegis overrides). */
	virtual bool IsShieldBlocking(const FKineticHit& Hit) const { return false; }

	/** Disables AI for Duration seconds (Blast Jump). */
	void Stun(float Duration);
	bool IsStunned() const;

	bool IsDead() const { return bDead; }
	EEnemyType GetEnemyType() const { return EnemyType; }

	/** Endless scaling: >1 = faster reactions / shots. */
	void SetDifficulty(float InSpeedScale) { SpeedScale = FMath::Max(0.5f, InSpeedScale); OnDifficultyChanged(); }
	void SetDropCard(ECardType Card) { DropCard = Card; }

	/** Visual centre used by aim assist, crosshair and zip. */
	virtual FVector GetAimPoint() const { return GetActorLocation(); }

	/** True while the enemy is in its attack telegraph (HUD can highlight). */
	bool IsTelegraphing() const { return bTelegraphing; }

	FOnKineticEnemyDied OnDied;

protected:
	/** Builds the primitive-mesh body. */
	virtual void BuildVisual() {}
	/** Per-frame behaviour while active (not stunned, player alive). */
	virtual void TickAI(float DeltaSeconds, AKineticCharacter* Player) {}
	virtual void OnDifficultyChanged() {}
	virtual void OnStunned() {}

	void Die(const FKineticHit& Hit);

	AKineticCharacter* GetPlayer() const;
	bool HasLineOfSight(const AActor* Target, const FVector& From) const;
	/** Rotates the actor yaw toward a point at a max turn speed (deg/s). */
	void TurnToward(const FVector& Point, float DeltaSeconds, float DegreesPerSecond);
	/** Reaction gate for ranged enemies: true once the player has been in clear sight for KineticTuning::EnemyReactionDelay.
	 *  Losing sight or the player blinking in resets it (no pre-charged shots, no instant punish after a Blink-Strike). */
	bool UpdateReaction(bool bSees, float DeltaSeconds, const AKineticCharacter* Player);
	/** True on the frame a new player blink was noticed (resets any wind-up). */
	bool bBlinkNoticed = false;
	float SightTime = 0.f;
	float SeenBlinkTime = -10.f;
	/** Sets the strength of every accent glow material (telegraph flashes). */
	void SetAccentStrength(float Strength);
	void SetAccentColor(const FLinearColor& Color);

	UStaticMeshComponent* AddBodyPart(EKineticShape Shape, const FVector& Loc, const FVector& Scale, const FRotator& Rot, bool bAccent, USceneComponent* Parent = nullptr);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> VisualRoot;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DarkMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AccentMID;

	EEnemyType EnemyType = EEnemyType::Sentinel;
	FLinearColor AccentColor = FLinearColor::Red;
	ECardType DropCard = ECardType::None;
	float SpeedScale = 1.f;
	float StunnedUntil = 0.f;
	float BaseAccentStrength = 8.f;
	bool bDead = false;
	bool bTelegraphing = false;
	float HoverPhase = 0.f;
};
