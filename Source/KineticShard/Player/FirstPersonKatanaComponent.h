// Kinetic Shard - procedural first person katana: mesh built from primitives, interpolated poses, slash trail,
// hit detection, projectile deflection.
#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "FirstPersonKatanaComponent.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class AKineticCharacter;
class AKineticProjectile;

UCLASS(ClassGroup = (Kinetic), meta = (BlueprintSpawnableComponent))
class KINETICSHARD_API UFirstPersonKatanaComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UFirstPersonKatanaComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Starts a slash if off cooldown. Returns true when a slash started. */
	bool TrySlash();
	/** Forces an immediate slash regardless of cooldown (grapple arrival). */
	void ForceSlash();

	bool IsSlashing() const { return SlashTime >= 0.f; }
	float GetSlashElapsed() const { return SlashTime; }

	/** Katana in hand? When thrown: no slash, no deflect, first person blade hidden. */
	void SetArmed(bool bInArmed);
	bool IsArmed() const { return bArmed; }
	bool IsDeflectWindowOpen() const;

	/** HUD helpers. */
	bool IsEnemyInRange() const;
	bool IsDeflectableShotNear() const;

	/** Quick flourish when a card is used / sacrificed. */
	void PlayFlourish(const FLinearColor& Color);

	void ResetState();

	// Upgrade-driven tuning
	float RangeMultiplier = 1.f;
	float DeflectWindowMultiplier = 1.f;
	float PerfectWindowMultiplier = 1.f;
	float DeflectSpeedMultiplier = 1.5f;
	bool bHomingDeflect = false;
	bool bShieldBreaker = false;

	float GetSlashRange() const { return BaseRange * RangeMultiplier; }
	float GetSlashHalfAngle() const;

protected:
	struct FPose
	{
		FVector Loc;
		FQuat Rot;
	};

	void BuildMesh();
	FPose GetIdlePose() const;
	FPose MirrorPose(const FPose& P) const;
	void ApplyPose(const FPose& P);
	void UpdateAnimation(float RealDelta, float GameDelta);
	void UpdateTrail(float GameDelta);
	void EmitTrailSegment(const FVector& PrevTip, const FVector& PrevMid, const FVector& Tip, const FVector& Mid);
	void ResolveSlashHits();
	/** bPressFrame: the click itself (only then can a deflect be PERFECT). Later frames of the window are normal deflects. */
	int32 ResolveDeflects(bool bPressFrame = false);
	FVector GetAimPoint() const;
	AActor* FindHomingTarget(const FVector& From) const;
	AKineticCharacter* GetKineticOwner() const;

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> TrailPool;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> TrailMIDs;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> EdgeMID;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> LeftHandRoot;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> LeftHandMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> HeldCardMesh;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> HeldCardMID;
	/** Per-card left-hand ability objects (index = ECardType); null where the mesh is not imported (card fallback). */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> AbilityMeshes;
	TArray<float> AbilityBaseScale;

	TArray<float> TrailAge;
	int32 TrailCursor = 0;

	float BaseRange = 340.f;
	float BaseHalfAngle = 58.f;
	float DeflectRadius = 430.f;
	float DeflectWindow = 0.18f;
	float SlashDuration = 0.17f;
	float RecoverDuration = 0.2f;
	float Cooldown = 0.3f;
	float BladeLength = 78.f;

	float SlashTime = -1.f;
	float RecoverTime = -1.f;
	float LastSlashWorldTime = -10.f;
	bool bMirror = false;
	bool bHitsResolved = false;
	FPose CurrentPose;
	FPose RecoverFrom;
	FVector PrevTip = FVector::ZeroVector;
	FVector PrevMid = FVector::ZeroVector;
	bool bHasPrevTip = false;
	float SwayPhase = 0.f;
	FRotator LastControlRot = FRotator::ZeroRotator;
	FVector2D LookLag = FVector2D::ZeroVector;
	float FlourishTime = -1.f;
	float EdgeGlow = 0.f;
	bool bArmed = true;
};
