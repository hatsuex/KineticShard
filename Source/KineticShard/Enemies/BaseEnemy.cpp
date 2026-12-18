#include "Enemies/BaseEnemy.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Player/KineticCharacter.h"
#include "Cards/ShardPickupActor.h"
#include "Core/KineticTrace.h"
#include "Core/KineticTuning.h"
#include "Core/KineticGameMode.h"
#include "Arena/ArenaManager.h"
#include "FX/KineticFX.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

ABaseEnemy::ABaseEnemy()
{
	PrimaryActorTick.bCanEverTick = true;

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(42.f, 90.f);
	Capsule->SetCollisionProfileName(TEXT("Pawn"));
	// The player dashes / zips through enemies; contact is resolved by distance checks.
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Capsule->SetCanEverAffectNavigation(false);

	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		MeshComp->SetVisibility(false);
		MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(Capsule);

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->bOrientRotationToMovement = false;
		Move->MaxWalkSpeed = 400.f;
		Move->GravityScale = 1.6f;
		Move->bRunPhysicsWithNoController = true;
	}

	Tags.Add(TEXT("KineticEnemy"));
	Tags.Add(TEXT("GrappleTarget"));
}

void ABaseEnemy::BeginPlay()
{
	Super::BeginPlay();
	BodyMID = KineticVisuals::MakeSurface(this, KineticPalette::EnemyBody, 0.35f, FLinearColor::Black, 0.f, 9999.f);
	if (BodyMID)
	{
		BodyMID->SetScalarParameterValue(TEXT("SeamDarken"), 1.f);
	}
	DarkMID = KineticVisuals::MakeSurface(this, KineticPalette::EnemyDark, 0.4f, FLinearColor::Black, 0.f, 9999.f);
	AccentColor = KineticPalette::EnemyColor(EnemyType);
	AccentMID = KineticVisuals::MakeGlow(this, AccentColor, BaseAccentStrength);
	HoverPhase = FMath::FRandRange(0.f, 6.28f);
	BuildVisual();
}

UStaticMeshComponent* ABaseEnemy::AddBodyPart(EKineticShape Shape, const FVector& Loc, const FVector& Scale, const FRotator& Rot, bool bAccent, USceneComponent* Parent)
{
	return KineticVisuals::AddPart(this, Parent ? Parent : VisualRoot.Get(), Shape, Loc, Scale, Rot,
		bAccent ? static_cast<UMaterialInterface*>(AccentMID) : static_cast<UMaterialInterface*>(BodyMID), false, !bAccent);
}

AKineticCharacter* ABaseEnemy::GetPlayer() const
{
	return Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

bool ABaseEnemy::HasLineOfSight(const AActor* Target, const FVector& From) const
{
	if (!IsValid(Target))
	{
		return false;
	}
	FVector To = Target->GetActorLocation();
	if (const AKineticCharacter* Char = Cast<AKineticCharacter>(Target))
	{
		To = Char->GetViewLocation() - FVector(0.f, 0.f, 20.f);
	}
	return !KineticTrace::IsBlocked(GetWorld(), From, To, this, Target);
}

void ABaseEnemy::TurnToward(const FVector& Point, float DeltaSeconds, float DegreesPerSecond)
{
	const FVector Dir = (Point - GetActorLocation()).GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		return;
	}
	const float TargetYaw = Dir.Rotation().Yaw;
	const float CurrentYaw = GetActorRotation().Yaw;
	const float Delta = FRotator::NormalizeAxis(TargetYaw - CurrentYaw);
	const float Step = FMath::Clamp(Delta, -DegreesPerSecond * DeltaSeconds, DegreesPerSecond * DeltaSeconds);
	SetActorRotation(FRotator(0.f, CurrentYaw + Step, 0.f));
}

void ABaseEnemy::SetAccentStrength(float Strength)
{
	KineticVisuals::SetStrength(AccentMID, Strength);
}

void ABaseEnemy::SetAccentColor(const FLinearColor& Color)
{
	KineticVisuals::SetColor(AccentMID, Color);
}

void ABaseEnemy::Stun(float Duration)
{
	if (bDead)
	{
		return;
	}
	if (const UWorld* World = GetWorld())
	{
		StunnedUntil = FMath::Max(StunnedUntil, World->GetTimeSeconds() + Duration);
	}
	bTelegraphing = false;
	SetAccentColor(FLinearColor(0.6f, 0.6f, 0.65f));
	SetAccentStrength(2.f);
	AKineticFX::SpawnSpark(GetWorld(), GetAimPoint(), FLinearColor(1.f, 0.9f, 0.4f), 1.2f);
	OnStunned();
}

bool ABaseEnemy::IsStunned() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < StunnedUntil;
}

void ABaseEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDead)
	{
		return;
	}
	HoverPhase += DeltaSeconds;

	if (IsStunned())
	{
		return;
	}
	if (StunnedUntil > 0.f)
	{
		// Recovering from stun: restore colours once.
		StunnedUntil = 0.f;
		SetAccentColor(AccentColor);
		SetAccentStrength(BaseAccentStrength);
	}

	AKineticCharacter* Player = GetPlayer();
	// Dormant until the run timer starts (first move) + a short grace: the player gets to read the arena.
	const AKineticGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKineticGameMode>() : nullptr;
	const AArenaManager* Arena = GM ? GM->GetArena() : nullptr;
	const bool bDormant = Arena && (!Arena->IsTimerRunning() || Arena->GetArenaTime() < KineticTuning::EnemyWakeDelay);
	if (!bDormant && IsValid(Player) && Player->IsAlive() && !Player->IsHidden())
	{
		TickAI(DeltaSeconds, Player);
	}
}

EEnemyHitResult ABaseEnemy::ReceiveHit(const FKineticHit& Hit)
{
	if (bDead)
	{
		return EEnemyHitResult::Ignored;
	}
	EEnemyHitResult Absorbed = EEnemyHitResult::Ignored;
	if (AbsorbHit(Hit, Absorbed))
	{
		return Absorbed;
	}
	if (!Hit.bBreaksShields && IsShieldBlocking(Hit))
	{
		const FVector Impact = GetAimPoint() + (Hit.From - GetAimPoint()).GetSafeNormal() * 60.f;
		AKineticFX::SpawnSpark(GetWorld(), Impact, KineticPalette::Aegis, 1.6f);
		UKineticAudioSubsystem::Play(this, EKineticSFX::EnemyAegisShieldClang, Impact);
		return EEnemyHitResult::Blocked;
	}
	Die(Hit);
	return EEnemyHitResult::Killed;
}

void ABaseEnemy::Die(const FKineticHit& Hit)
{
	if (bDead)
	{
		return;
	}
	bDead = true;
	bTelegraphing = false;
	UWorld* World = GetWorld();
	const FVector Center = GetAimPoint();

	FVector Impulse = Hit.Impulse;
	if (Impulse.IsNearlyZero())
	{
		Impulse = (Center - Hit.From).GetSafeNormal() * 700.f;
	}
	AKineticFX::SpawnShatter(World, Center, AccentColor, KineticPalette::EnemyBody, Impulse, 1.f);
	UKineticAudioSubsystem::Play(this, EKineticSFX::EnemyShatter, Center);
	AKineticFX::SpawnRing(World, Center, AccentColor, 180.f, 0.25f);

	if (DropCard != ECardType::None)
	{
		AShardPickupActor::SpawnPickup(World, Center + FVector(0.f, 0.f, 30.f), DropCard, true);
	}

	OnDied.Broadcast(this, Hit.Source);

	if (AKineticCharacter* Player = GetPlayer())
	{
		Player->NotifyEnemyKilled(this, Hit.Source);
	}

	SetActorEnableCollision(false);
	SetActorHiddenInGame(true);
	SetLifeSpan(0.05f);
}

bool ABaseEnemy::UpdateReaction(bool bSees, float DeltaSeconds, const AKineticCharacter* Player)
{
	bBlinkNoticed = false;
	if (Player && Player->GetLastBlinkTime() > SeenBlinkTime)
	{
		SeenBlinkTime = Player->GetLastBlinkTime();
		if (FVector::Dist(Player->GetActorLocation(), GetActorLocation()) < KineticTuning::EnemyBlinkReactRadius)
		{
			bBlinkNoticed = true;
			SightTime = 0.f;
		}
	}
	SightTime = bSees ? SightTime + DeltaSeconds : 0.f;
	return SightTime >= KineticTuning::EnemyReactionDelay;
}
