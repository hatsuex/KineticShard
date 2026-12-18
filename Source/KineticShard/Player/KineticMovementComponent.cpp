#include "Player/KineticMovementComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

UKineticMovementComponent::UKineticMovementComponent()
{
	MaxWalkSpeed = BaseWalkSpeed;
	MaxAcceleration = 9000.f;
	BrakingDecelerationWalking = 5200.f;
	GroundFriction = 10.f;
	bUseSeparateBrakingFriction = true;
	BrakingFriction = 4.f;
	BrakingFrictionFactor = 1.f;
	GravityScale = BaseGravityScale;
	JumpZVelocity = 780.f;
	AirControl = 0.85f;
	AirControlBoostMultiplier = 1.f;
	AirControlBoostVelocityThreshold = 0.f;
	BrakingDecelerationFalling = 0.f;
	FallingLateralFriction = 0.f;
	MaxStepHeight = 45.f;
	SetWalkableFloorAngle(50.f);
	bOrientRotationToMovement = false;
	bUseControllerDesiredRotation = false;
	NavAgentProps.bCanCrouch = false;
	NavAgentProps.bCanJump = true;
	bCanWalkOffLedges = true;
	bMaintainHorizontalGroundVelocity = true;
	PerchRadiusThreshold = 12.f;
	LedgeCheckThreshold = 4.f;
	MaxWalkSpeedCrouched = BaseWalkSpeed;
}

float UKineticMovementComponent::GetMaxSpeed() const
{
	switch (MovementMode)
	{
	case MOVE_Walking:
	case MOVE_NavWalking:
	case MOVE_Falling:
		return FMath::Max(MomentumCap, BaseWalkSpeed * (SpeedMultiplier * UnarmedMultiplier * FlowMultiplier));
	default:
		return Super::GetMaxSpeed();
	}
}

void UKineticMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	if (!IsValid(CharacterOwner) || !UpdatedComponent)
	{
		Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
		return;
	}

	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.f;
	const float Speed2D = Velocity.Size2D();
	const float WalkCap = BaseWalkSpeed * (SpeedMultiplier * UnarmedMultiplier * FlowMultiplier);
	MaxWalkSpeed = WalkCap;

	// Momentum cap: preserved in the air, bleeds off on the ground (unless sliding).
	if (IsMovingOnGround() && !bSliding)
	{
		MomentumCap = FMath::Max(WalkCap, FMath::Min(MomentumCap, FMath::Max(Speed2D, WalkCap)) - MomentumDecay * DeltaTime);
	}
	else
	{
		MomentumCap = FMath::Max3(MomentumCap, Speed2D, WalkCap);
		if (IsFalling())
		{
			// Slowly relax the cap in the air so air control can't be infinite, but momentum feels kept.
			MomentumCap = FMath::Max(FMath::Max(Speed2D, WalkCap), MomentumCap - 300.f * DeltaTime);
		}
	}

	if (bSliding)
	{
		UpdateSlide(DeltaTime);
	}

	if (IsFalling())
	{
		if (bWallRunning)
		{
			UpdateWallRun(DeltaTime);
		}
		else if (Now >= WallRunCooldownUntil)
		{
			TryStartWallRun();
		}
	}
	else if (bWallRunning)
	{
		EndWallRun(0.f);
	}

	// Gravity resolution (override > wallrun > base)
	if (GravityOverride >= 0.f && Now < GravityOverrideUntil)
	{
		GravityScale = GravityOverride;
	}
	else
	{
		GravityOverride = -1.f;
		GravityScale = bWallRunning ? WallRunGravity : BaseGravityScale;
	}

	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

// ---------------------------------------------------------------------------------------------------------
// Slide
// ---------------------------------------------------------------------------------------------------------
bool UKineticMovementComponent::StartSlide()
{
	if (bSliding || !IsMovingOnGround())
	{
		return false;
	}
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.f;

	FVector Dir = Velocity.GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = GetCurrentAcceleration().GetSafeNormal2D();
	}
	if (Dir.IsNearlyZero() && CharacterOwner)
	{
		Dir = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
	}

	const float Speed2D = Velocity.Size2D();
	// Boost only when not spammed.
	const bool bBoost = (Now - LastSlideEndTime) > 0.45f;
	const float NewSpeed = FMath::Min(SlideMaxSpeed, FMath::Max(Speed2D, BaseWalkSpeed * 0.8f) + (bBoost ? SlideBoost : 0.f));
	Velocity = Dir * NewSpeed + FVector(0.f, 0.f, Velocity.Z);
	MomentumCap = FMath::Max(MomentumCap, NewSpeed);

	bSliding = true;
	SlideTime = 0.f;
	BrakingFriction = 0.15f;
	GroundFriction = 0.6f;
	return true;
}

void UKineticMovementComponent::StopSlide()
{
	if (!bSliding)
	{
		return;
	}
	bSliding = false;
	BrakingFriction = 4.f;
	GroundFriction = 10.f;
	if (const UWorld* World = GetWorld())
	{
		LastSlideEndTime = World->GetTimeSeconds();
	}
}

void UKineticMovementComponent::UpdateSlide(float DeltaTime)
{
	SlideTime += DeltaTime;
	if (!IsMovingOnGround())
	{
		// Slide-jump / slide off a ledge: keep momentum but leave slide state.
		StopSlide();
		return;
	}
	const float Speed2D = Velocity.Size2D();
	if (SlideTime > SlideMaxTime || Speed2D < SlideMinSpeed)
	{
		StopSlide();
		return;
	}
	const float NewSpeed = FMath::Max(0.f, Speed2D - SlideDecel * DeltaTime);
	const FVector Dir = Velocity.GetSafeNormal2D();
	Velocity.X = Dir.X * NewSpeed;
	Velocity.Y = Dir.Y * NewSpeed;
	MomentumCap = FMath::Max(NewSpeed, BaseWalkSpeed * (SpeedMultiplier * UnarmedMultiplier * FlowMultiplier));
}

// ---------------------------------------------------------------------------------------------------------
// Wallrun
// ---------------------------------------------------------------------------------------------------------
bool UKineticMovementComponent::IsWallRunSurface(const FHitResult& Hit) const
{
	if (!Hit.bBlockingHit)
	{
		return false;
	}
	if (FMath::Abs(Hit.ImpactNormal.Z) > 0.35f)
	{
		return false;
	}
	const UPrimitiveComponent* Comp = Hit.GetComponent();
	if (IsValid(Comp) && Comp->ComponentHasTag(TEXT("Wallrun")))
	{
		return true;
	}
	const AActor* Actor = Hit.GetActor();
	return IsValid(Actor) && Actor->ActorHasTag(TEXT("Wallrun"));
}

bool UKineticMovementComponent::TraceWall(const FVector& Direction, FHitResult& OutHit) const
{
	const UWorld* World = GetWorld();
	if (!World || !CharacterOwner)
	{
		return false;
	}
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float Radius = Capsule ? Capsule->GetScaledCapsuleRadius() : 34.f;
	const FVector Start = UpdatedComponent->GetComponentLocation();
	const FVector End = Start + Direction.GetSafeNormal() * (Radius + 55.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KineticWallTrace), false, CharacterOwner);
	return World->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params);
}

void UKineticMovementComponent::TryStartWallRun()
{
	if (!CharacterOwner)
	{
		return;
	}
	const FVector VelH(Velocity.X, Velocity.Y, 0.f);
	if (VelH.Size() < 420.f)
	{
		return;
	}

	const FVector Right = CharacterOwner->GetActorRightVector().GetSafeNormal2D();
	FHitResult Hit;
	float Side = 0.f;
	if (TraceWall(Right, Hit) && IsWallRunSurface(Hit))
	{
		Side = 1.f;
	}
	else if (TraceWall(-Right, Hit) && IsWallRunSurface(Hit))
	{
		Side = -1.f;
	}
	if (Side == 0.f)
	{
		return;
	}

	const FVector N = Hit.ImpactNormal.GetSafeNormal2D();
	// Moving away from the wall?
	if (FVector::DotProduct(VelH, N) > 120.f)
	{
		return;
	}
	// Re-attaching to the same wall right after jumping off it is not allowed.
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.f;
	if ((Now - LastWallEndTime) < 0.6f && FVector::DotProduct(N, LastWallNormal) > 0.9f)
	{
		return;
	}
	const FVector Along = (VelH - FVector::DotProduct(VelH, N) * N);
	if (Along.Size() < 260.f)
	{
		return;
	}

	bWallRunning = true;
	WallSide = Side;
	WallNormal = N;
	WallRunTime = 0.f;
	Velocity.Z = FMath::Clamp(Velocity.Z * 0.5f, 120.f, 520.f);
	MomentumCap = FMath::Max(MomentumCap, WallRunSpeed * WallRunMultiplier);
}

void UKineticMovementComponent::UpdateWallRun(float DeltaTime)
{
	WallRunTime += DeltaTime;
	if (WallRunTime > WallRunMaxTime)
	{
		EndWallRun(0.35f);
		return;
	}

	FHitResult Hit;
	if (!TraceWall(-WallNormal, Hit) || !IsWallRunSurface(Hit))
	{
		EndWallRun(0.15f);
		return;
	}
	WallNormal = Hit.ImpactNormal.GetSafeNormal2D();

	// Player pulling away from the wall ends the run.
	const FVector Accel = GetCurrentAcceleration().GetSafeNormal2D();
	if (FVector::DotProduct(Accel, WallNormal) > 0.65f)
	{
		EndWallRun(0.25f);
		return;
	}

	FVector VelH(Velocity.X, Velocity.Y, 0.f);
	FVector Along = VelH - FVector::DotProduct(VelH, WallNormal) * WallNormal;
	if (Along.Size() < 150.f)
	{
		EndWallRun(0.3f);
		return;
	}
	const float Target = WallRunSpeed * WallRunMultiplier * (SpeedMultiplier * UnarmedMultiplier * FlowMultiplier);
	const float AlongSpeed = FMath::Max(Along.Size(), FMath::FInterpTo(Along.Size(), Target, DeltaTime, 6.f));
	Along = Along.GetSafeNormal() * AlongSpeed;

	Velocity.X = Along.X - WallNormal.X * 60.f;
	Velocity.Y = Along.Y - WallNormal.Y * 60.f;
	Velocity.Z = FMath::Max(Velocity.Z, -220.f);
	MomentumCap = FMath::Max(MomentumCap, AlongSpeed);
}

bool UKineticMovementComponent::WallJump()
{
	if (!bWallRunning)
	{
		return false;
	}
	const FVector N = WallNormal;
	FVector Along = FVector(Velocity.X, Velocity.Y, 0.f);
	Along = (Along - FVector::DotProduct(Along, N) * N).GetSafeNormal();
	if (CharacterOwner)
	{
		// Bias toward where the player is looking (diagonal forward launch).
		const FVector Look = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
		if (FVector::DotProduct(Look, Along) > 0.f)
		{
			Along = (Along + Look * 0.35f).GetSafeNormal();
		}
	}
	const float Mult = WallRunMultiplier;
	const float Keep = FVector(Velocity.X, Velocity.Y, 0.f).Size();
	FVector NewVel = Along * (Keep + WallJumpForward * Mult) + N * (WallJumpOut * Mult);
	NewVel.Z = WallJumpUp * FMath::Lerp(1.f, Mult, 0.5f);
	Velocity = NewVel;
	MomentumCap = FMath::Max(MomentumCap, NewVel.Size2D());
	EndWallRun(0.2f);
	return true;
}

void UKineticMovementComponent::EndWallRun(float Cooldown)
{
	if (!bWallRunning)
	{
		return;
	}
	bWallRunning = false;
	LastWallNormal = WallNormal;
	WallSide = 0.f;
	if (const UWorld* World = GetWorld())
	{
		LastWallEndTime = World->GetTimeSeconds();
		WallRunCooldownUntil = LastWallEndTime + Cooldown;
	}
}

// ---------------------------------------------------------------------------------------------------------
// Overrides
// ---------------------------------------------------------------------------------------------------------
void UKineticMovementComponent::SetGravityOverride(float Scale, float Duration)
{
	if (const UWorld* World = GetWorld())
	{
		GravityOverride = FMath::Max(0.f, Scale);
		GravityOverrideUntil = World->GetTimeSeconds() + Duration;
	}
}

void UKineticMovementComponent::ClearGravityOverride()
{
	GravityOverride = -1.f;
	GravityOverrideUntil = 0.f;
}

void UKineticMovementComponent::PreserveMomentum(float HorizontalSpeed)
{
	MomentumCap = FMath::Max(MomentumCap, HorizontalSpeed);
}

void UKineticMovementComponent::HardReset()
{
	StopSlide();
	bWallRunning = false;
	WallSide = 0.f;
	WallRunCooldownUntil = 0.f;
	LastWallEndTime = -10.f;
	LastSlideEndTime = -10.f;
	ClearGravityOverride();
	GravityScale = BaseGravityScale;
	MomentumCap = BaseWalkSpeed * (SpeedMultiplier * UnarmedMultiplier * FlowMultiplier);
	Velocity = FVector::ZeroVector;
	StopMovementImmediately();
	SetMovementMode(MOVE_Falling);
}
