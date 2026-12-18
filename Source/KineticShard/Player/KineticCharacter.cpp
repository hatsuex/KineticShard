#include "Player/KineticCharacter.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Player/KineticMovementComponent.h"
#include "KineticShard.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "Player/FirstPersonKatanaComponent.h"
#include "Cards/CardInventoryComponent.h"
#include "Roguelike/UpgradeManagerComponent.h"
#include "Core/KineticTuning.h"
#include "Core/KineticTimeSubsystem.h"

AKineticCharacter::AKineticCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UKineticMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, CameraHeight));
	Camera->bUsePawnControlRotation = false;
	Camera->SetFieldOfView(BaseFOV);
	Camera->PostProcessSettings.bOverride_MotionBlurAmount = true;
	Camera->PostProcessSettings.MotionBlurAmount = 0.f;

	Katana = CreateDefaultSubobject<UFirstPersonKatanaComponent>(TEXT("Katana"));
	Katana->SetupAttachment(Camera);

	Cards = CreateDefaultSubobject<UCardInventoryComponent>(TEXT("Cards"));
	Upgrades = CreateDefaultSubobject<UUpgradeManagerComponent>(TEXT("Upgrades"));

	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		MeshComp->SetVisibility(false);
		MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	KineticMovement = Cast<UKineticMovementComponent>(GetCharacterMovement());
	JumpMaxCount = 1;
}

void AKineticCharacter::BeginPlay()
{
	Super::BeginPlay();
	RefreshUserSettings();
	CurrentFOV = BaseFOV;
	KineticMovement = Cast<UKineticMovementComponent>(GetCharacterMovement());
	CurrentFOV = BaseFOV;
	CurrentCameraHeight = CameraHeight;
	AirJumpsLeft = MaxAirJumps;
	bAfterburnerUsed = false;
}

UUpgradeManagerComponent* AKineticCharacter::GetUpgrades() const
{
	return Upgrades;
}

FVector AKineticCharacter::GetViewLocation() const
{
	return IsValid(Camera) ? Camera->GetComponentLocation() : GetActorLocation();
}

FVector AKineticCharacter::GetViewDirection() const
{
	if (const AController* C = GetController())
	{
		return C->GetControlRotation().Vector();
	}
	return GetActorForwardVector();
}

float AKineticCharacter::GetHorizontalSpeed() const
{
	return GetVelocity().Size2D();
}

bool AKineticCharacter::IsInvulnerable() const
{
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.f;
	return Now < InvulnerableUntil || bDashing || bSlamming || bZipping;
}

void AKineticCharacter::GrantInvulnerability(float Seconds)
{
	if (const UWorld* World = GetWorld())
	{
		InvulnerableUntil = FMath::Max(InvulnerableUntil, World->GetTimeSeconds() + Seconds);
	}
}

void AKineticCharacter::RestoreAirJumps()
{
	AirJumpsLeft = MaxAirJumps;
	bAfterburnerUsed = false;
}

// ---------------------------------------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------------------------------------
void AKineticCharacter::InputMove(const FVector2D& Axis)
{
	if (bDead)
	{
		return;
	}
	LastMoveInput = Axis;
	if (!Axis.IsNearlyZero())
	{
		bHasMovedThisAttempt = true;
	}
	const FRotator YawRot(0.f, GetControlRotation().Yaw, 0.f);
	const FVector Fwd = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
	AddMovementInput(Fwd, Axis.Y);
	AddMovementInput(Right, Axis.X);
}

void AKineticCharacter::InputLook(const FVector2D& Axis)
{
	AController* C = GetController();
	if (!C)
	{
		return;
	}
	FRotator R = C->GetControlRotation();
	R.Yaw = FRotator::NormalizeAxis(R.Yaw + Axis.X);
	R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch + Axis.Y), -88.f, 88.f);
	R.Roll = 0.f;
	C->SetControlRotation(R);
}

void AKineticCharacter::InputJumpPressed()
{
	if (bDead)
	{
		return;
	}
	bHasMovedThisAttempt = true;
	JumpBufferTimer = 0.12f;
	if (TryJump(true))
	{
		JumpBufferTimer = 0.f;
	}
}

void AKineticCharacter::InputJumpReleased()
{
	// Short-hop: releasing early while still rising trims the jump (more control).
	if (IsValid(KineticMovement) && KineticMovement->IsFalling() && !bDashing && !bZipping && GetVelocity().Z > 300.f
		&& !KineticMovement->IsWallRunning())
	{
		KineticMovement->Velocity.Z *= 0.6f;
	}
}

void AKineticCharacter::InputSlidePressed()
{
	if (bDead || !IsValid(KineticMovement))
	{
		return;
	}
	bSlideHeld = true;
	bHasMovedThisAttempt = true;
	if (KineticMovement->IsFalling() && !bSlamming && GetVelocity().Z < 200.f)
	{
		// Slide pressed mid-air: queue it so it fires on landing (handled in Landed()).
		return;
	}
	if (KineticMovement->StartSlide())
	{
		AddFOVKick(6.f);
		AddTrauma(0.12f);
	}
}

void AKineticCharacter::InputSlideReleased()
{
	bSlideHeld = false;
	if (IsValid(KineticMovement))
	{
		KineticMovement->StopSlide();
	}
}

// ---------------------------------------------------------------------------------------------------------
// Jumping (coyote time + buffering + air jump + wall jump)
// ---------------------------------------------------------------------------------------------------------
bool AKineticCharacter::TryJump(bool bAllowAirJump)
{
	if (!IsValid(KineticMovement) || bSlamming || bZipping)
	{
		return false;
	}
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.f;

	if (KineticMovement->IsWallRunning())
	{
		if (KineticMovement->WallJump())
		{
			UKineticAudioSubsystem::Play2D(this, EKineticSFX::Jump);
			AddFOVKick(5.f);
			AddTrauma(0.1f);
			AirJumpsLeft = MaxAirJumps;
			bAfterburnerUsed = false;
			bJumpedSinceGrounded = true;
			return true;
		}
	}

	const bool bGrounded = KineticMovement->IsMovingOnGround();
	const bool bCoyote = !bJumpedSinceGrounded && (Now - LastGroundedTime) <= 0.12f;
	if (bGrounded || bCoyote)
	{
		DoGroundJump();
		return true;
	}

	if (bAllowAirJump && AirJumpsLeft > 0)
	{
		--AirJumpsLeft;
		FVector V = KineticMovement->Velocity;
		// Air jump re-steers part of the horizontal momentum toward the input direction.
		const FVector InputDir = KineticMovement->GetCurrentAcceleration().GetSafeNormal2D();
		const float H = FVector(V.X, V.Y, 0.f).Size();
		if (!InputDir.IsNearlyZero())
		{
			const FVector NewH = FMath::Lerp(FVector(V.X, V.Y, 0.f).GetSafeNormal(), InputDir, 0.65f).GetSafeNormal() * FMath::Max(H, 700.f);
			V.X = NewH.X;
			V.Y = NewH.Y;
		}
		V.Z = FMath::Max(V.Z, KineticMovement->JumpZVelocity * 0.92f);
		KineticMovement->Velocity = V;
		KineticMovement->SetMovementMode(MOVE_Falling);
		UKineticAudioSubsystem::Play2D(this, EKineticSFX::DoubleJump);
		AddTrauma(0.06f);
		return true;
	}
	// Afterburner upgrade: one extra air dash once the double jump is spent.
	if (bAllowAirJump && bAfterburner && !bAfterburnerUsed && AirJumpsLeft <= 0 && KineticMovement->IsFalling() && !bDashing)
	{
		bAfterburnerUsed = true;
		PerformAirDash();
		return true;
	}
	return false;
}

void AKineticCharacter::DoGroundJump()
{
	if (!IsValid(KineticMovement))
	{
		return;
	}
	const bool bWasSliding = KineticMovement->IsSliding();
	KineticMovement->StopSlide();
	FVector V = KineticMovement->Velocity;
	V.Z = KineticMovement->JumpZVelocity;
	if (bWasSliding)
	{
		// Slide-jump: horizontal speed is kept untouched and gets a forward push on top (KineticTuning).
		FVector Dir = V.GetSafeNormal2D();
		if (Dir.IsNearlyZero())
		{
			Dir = FRotationMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::X);
		}
		V += Dir * KineticTuning::SlideJumpBoost;
		KineticMovement->PreserveMomentum(V.Size2D());
		AddFOVKick(2.5f);
	}
	KineticMovement->Velocity = V;
	KineticMovement->SetMovementMode(MOVE_Falling);
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::Jump);
	bJumpedSinceGrounded = true;
}

void AKineticCharacter::TickJumpBuffer(float DeltaSeconds)
{
	if (!IsValid(KineticMovement))
	{
		return;
	}
	if (KineticMovement->IsMovingOnGround())
	{
		LastGroundedTime = GetWorld()->GetTimeSeconds();
		bJumpedSinceGrounded = false;
		AirJumpsLeft = MaxAirJumps;
		bAfterburnerUsed = false;
	}
	if (JumpBufferTimer > 0.f)
	{
		// A buffered press only resolves into a ground / coyote / wall jump (never burns the air jump).
		if (TryJump(false))
		{
			JumpBufferTimer = 0.f;
		}
		else
		{
			JumpBufferTimer -= DeltaSeconds;
		}
	}
}

void AKineticCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const float ImpactSpeed = -GetVelocity().Z;
	AirJumpsLeft = MaxAirJumps;
	bAfterburnerUsed = false;
	bJumpedSinceGrounded = false;
	if (ImpactSpeed > 850.f)
	{
		const float Vol = FMath::Clamp((ImpactSpeed - 700.f) / 1400.f, 0.35f, 1.f);
		UKineticAudioSubsystem::Play2D(this, EKineticSFX::LandHard, Vol);
	}
	if (ImpactSpeed > 1200.f)
	{
		LandDip = FMath::Clamp(ImpactSpeed / 3000.f, 0.f, 1.f) * 14.f;
		AddTrauma(FMath::Clamp(ImpactSpeed / 6000.f, 0.f, 0.3f));
	}
	if (bSlamming)
	{
		ExecuteSlamImpact();
	}
	if (bSlideHeld && IsValid(KineticMovement) && JumpBufferTimer <= 0.f)
	{
		if (KineticMovement->StartSlide())
		{
			AddFOVKick(5.f);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------
// Tick & camera
// ---------------------------------------------------------------------------------------------------------
void AKineticCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float RealDelta = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);

	TickJumpBuffer(DeltaSeconds);
	UpdateAbilities(DeltaSeconds);
	UpdateSensory(RealDelta);
	UpdateFlow(DeltaSeconds);
	if (UKineticAudioSubsystem* Audio = UKineticAudioSubsystem::Get(this))
	{
		const bool bAlive = !bDead && IsValid(KineticMovement);
		Audio->SetLoop(EKineticSFX::WallrunLoop, bAlive && KineticMovement->IsWallRunning());
		Audio->SetLoop(EKineticSFX::SlideLoop, bAlive && KineticMovement->IsSliding());
	}
	ThrowCooldown = FMath::Max(0.f, ThrowCooldown - DeltaSeconds);
	if (BlinkCharges < MaxBlinkCharges)
	{
		BlinkRechargeTimer -= DeltaSeconds;
		if (BlinkRechargeTimer <= 0.f)
		{
			++BlinkCharges;
			BlinkRechargeTimer = BlinkCharges < MaxBlinkCharges ? KineticTuning::BlinkCooldown : 0.f;
		}
	}
	if (bMantling)
	{
		UpdateMantle(DeltaSeconds);
	}
	else
	{
		TryMantle();
	}
	UpdateCamera(DeltaSeconds, RealDelta);
}

void AKineticCharacter::AddTrauma(float Amount)
{
	Trauma = FMath::Clamp(Trauma + Amount, 0.f, 1.f);
}

void AKineticCharacter::AddFOVKick(float Degrees)
{
	FOVKick = FMath::Clamp(FOVKick + Degrees, 0.f, 18.f);
}

void AKineticCharacter::UpdateCamera(float DeltaSeconds, float RealDelta)
{
	if (!IsValid(Camera) || !IsValid(KineticMovement))
	{
		return;
	}
	const AController* C = GetController();
	const FRotator ControlRot = C ? C->GetControlRotation() : GetActorRotation();
	const float Speed = GetVelocity().Size();

	// FOV: speed driven 90 -> 108 plus decaying kicks.
	const float SpeedAlpha = FMath::Clamp((Speed - 1150.f) / (2600.f - 1150.f), 0.f, 1.f);
	float TargetFOV = FMath::Min(MaxFOV, BaseFOV + SpeedAlpha * (MaxFOV - BaseFOV) * 0.8f + FOVKick);
	if (FinisherZoomTimer > 0.f)
	{
		FinisherZoomTimer = FMath::Max(0.f, FinisherZoomTimer - RealDelta);
		const float Z = FMath::Sin(PI * FMath::Clamp(1.f - FinisherZoomTimer / KineticTuning::FinisherDuration, 0.f, 1.f));
		TargetFOV -= KineticTuning::FinisherFOVZoom * Z;
	}
	CurrentFOV = FMath::FInterpTo(CurrentFOV, TargetFOV, RealDelta, FinisherZoomTimer > 0.f ? 22.f : 9.f);
	FOVKick = FMath::FInterpTo(FOVKick, 0.f, RealDelta, 5.f);
	Camera->SetFieldOfView(CurrentFOV);

	// Roll: tilt away from the wall while wall running, lean while sliding, a touch of strafe lean.
	float TargetRoll = 0.f;
	if (KineticMovement->IsWallRunning())
	{
		TargetRoll = -KineticMovement->GetWallSide() * 10.f;
	}
	else if (KineticMovement->IsSliding())
	{
		TargetRoll = -4.f;
	}
	else
	{
		TargetRoll = LastMoveInput.X * 1.2f;
	}
	CurrentRoll = FMath::FInterpTo(CurrentRoll, TargetRoll, RealDelta, 10.f);

	// Height: slide drops the eye, head bob while running, dip on heavy landings.
	const float TargetHeight = KineticMovement->IsSliding() ? CameraHeight - 48.f : CameraHeight;
	CurrentCameraHeight = FMath::FInterpTo(CurrentCameraHeight, TargetHeight, RealDelta, 14.f);
	float Bob = 0.f;
	if (KineticMovement->IsMovingOnGround() && !KineticMovement->IsSliding())
	{
		const float GroundSpeed = GetVelocity().Size2D();
		BobPhase += DeltaSeconds * GroundSpeed * 0.011f;
		Bob = FMath::Sin(BobPhase) * FMath::Clamp(GroundSpeed / 1100.f, 0.f, 1.f) * 1.6f;
		if (!bDead && GroundSpeed > 180.f && (BobPhase - LastStepPhase) >= PI)
		{
			LastStepPhase = BobPhase;
			UKineticAudioSubsystem::Play2D(this, EKineticSFX::FootstepConcrete, FMath::Clamp(GroundSpeed / 950.f, 0.45f, 1.f));
		}
	}
	LandDip = FMath::FInterpTo(LandDip, 0.f, RealDelta, 8.f);

	// Trauma shake (real time, perlin).
	ShakeTime += RealDelta;
	const float Shake = Trauma * Trauma * ShakeScale;
	const float ShakePitch = Shake * 3.0f * FMath::PerlinNoise1D(ShakeTime * 31.f + 11.3f);
	const float ShakeYaw = Shake * 3.0f * FMath::PerlinNoise1D(ShakeTime * 29.f + 47.1f);
	const float ShakeRoll = Shake * 4.0f * FMath::PerlinNoise1D(ShakeTime * 23.f + 91.7f);
	const FVector ShakeLoc = FVector(0.f,
		Shake * 3.f * FMath::PerlinNoise1D(ShakeTime * 37.f + 3.1f),
		Shake * 3.f * FMath::PerlinNoise1D(ShakeTime * 41.f + 7.9f));
	Trauma = FMath::Max(0.f, Trauma - RealDelta * 2.4f);

	Camera->SetRelativeLocation(FVector(0.f, 0.f, CurrentCameraHeight + Bob - LandDip) + ShakeLoc);
	const FRotator CamRot(ControlRot.Pitch + ShakePitch, ControlRot.Yaw + ShakeYaw, CurrentRoll + ShakeRoll);
	Camera->SetWorldRotation(CamRot);
}

// ---------------------------------------------------------------------------------------------------------
// Life cycle
// ---------------------------------------------------------------------------------------------------------
void AKineticCharacter::ResetForArena(const FVector& Location, float Yaw)
{
	bDead = false;
	bHasMovedThisAttempt = false;
	bDashing = false;
	bSlamming = false;
	bZipping = false;
	ZipTarget.Reset();
	bSacrificeHeld = false;
	SacrificeHeldTime = 0.f;
	InvulnerableUntil = 0.f;
	JumpBufferTimer = 0.f;
	bJumpedSinceGrounded = false;
	AirJumpsLeft = MaxAirJumps;
	bAfterburnerUsed = false;
	Trauma = 0.f;
	FOVKick = 0.f;
	FinisherZoomTimer = 0.f;
	LandDip = 0.f;
	BobPhase = 0.f;
	LastStepPhase = 0.f;
	bSlideHeld = false;
	bMantling = false;
	LastMantleTime = -10.f;
	LastBlinkTime = -10.f;
	LastPerfectDeflectTime = -10.f;
	BlinkCharges = MaxBlinkCharges;
	BlinkRechargeTimer = 0.f;
	ThrowCooldown = 0.f;
	ResetFlow();
	StyleTags.Reset();
	KillContext = EKineticKillContext::None;
	AttemptPerfectDeflects = 0;
	BarrelChainKills = 0;
	bSensoryHeld = false;
	bSensoryActive = false;
	SensoryEnergy = GetSensoryMax();
	if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
	{
		Time->ClearSlowMo(TEXT("SensoryBoost"));
	}
	DropThrownKatana();

	if (IsValid(KineticMovement))
	{
		KineticMovement->HardReset();
	}
	SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	const FRotator Rot(0.f, Yaw, 0.f);
	SetActorRotation(Rot);
	if (AController* C = GetController())
	{
		C->SetControlRotation(Rot);
	}
	if (IsValid(Katana))
	{
		Katana->ResetState();
	}
	if (IsValid(Cards))
	{
		Cards->Clear();
	}
	if (IsValid(Upgrades))
	{
		Upgrades->OnAttemptStart();
	}
}

void AKineticCharacter::SetGameplayEnabled(bool bEnabled)
{
	if (!IsValid(KineticMovement))
	{
		return;
	}
	if (bEnabled)
	{
		KineticMovement->SetMovementMode(MOVE_Falling);
		SetActorHiddenInGame(false);
	}
	else
	{
		DropThrownKatana();
		if (UKineticAudioSubsystem* Audio = UKineticAudioSubsystem::Get(this))
		{
			Audio->SetLoop(EKineticSFX::WallrunLoop, false);
			Audio->SetLoop(EKineticSFX::SlideLoop, false);
		}
		bMantling = false;
		KineticMovement->StopMovementImmediately();
		KineticMovement->DisableMovement();
		SetActorHiddenInGame(true);
	}
	SetActorTickEnabled(bEnabled);
}
