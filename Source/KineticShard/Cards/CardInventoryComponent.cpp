#include "Cards/CardInventoryComponent.h"
#include "Cards/ShardCardData.h"
#include "Cards/ProjectileActor.h"
#include "Cards/VortexWellActor.h"
#include "Core/KineticTuning.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Player/KineticCharacter.h"
#include "Player/KineticMovementComponent.h"
#include "Player/FirstPersonKatanaComponent.h"
#include "Core/KineticCombat.h"
#include "Core/KineticTrace.h"
#include "Core/KineticTimeSubsystem.h"
#include "Core/KineticVisuals.h"
#include "FX/KineticFX.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	constexpr float KunaiRange = 7000.f;
	constexpr float ScatterRange = 720.f;
	constexpr float ScatterHalfAngle = 42.f;
	constexpr float SurgeRange = 2400.f;
	constexpr float SurgeWidth = 120.f;
	constexpr float TetherSpeed = 6500.f;
	constexpr float TetherInterval = 0.085f;
	constexpr float ShatterWaveRadius = 480.f;
}

UCardInventoryComponent::UCardInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

AKineticCharacter* UCardInventoryComponent::GetKineticOwner() const
{
	return Cast<AKineticCharacter>(GetOwner());
}

void UCardInventoryComponent::SetFeedback(const FString& Text)
{
	Feedback = Text;
	if (const UWorld* World = GetWorld())
	{
		FeedbackTime = World->GetRealTimeSeconds();
	}
}

float UCardInventoryComponent::GetFeedbackAge() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetRealTimeSeconds() - FeedbackTime : 100.f;
}

void UCardInventoryComponent::NotifyFull()
{
	SetFeedback(TEXT("SLOTS FULL"));
}

void UCardInventoryComponent::SetMaxSlots(int32 InMax)
{
	MaxSlots = FMath::Clamp(InMax, 1, 4);
	while (Slots.Num() > MaxSlots)
	{
		Slots.Pop();
	}
	ActiveIndex = FMath::Clamp(ActiveIndex, 0, FMath::Max(0, Slots.Num() - 1));
}

bool UCardInventoryComponent::AddCard(ECardType Card)
{
	if (Card == ECardType::None || Slots.Num() >= MaxSlots)
	{
		return false;
	}
	Slots.Add(Card);
	if (Slots.Num() == 1)
	{
		ActiveIndex = 0;
	}
	SetFeedback(FString::Printf(TEXT("+ %s"), ShardCards::Get(Card).Name));
	return true;
}

void UCardInventoryComponent::Cycle(int32 Direction)
{
	if (Slots.Num() <= 1)
	{
		return;
	}
	ActiveIndex = (ActiveIndex + (Direction >= 0 ? 1 : -1) + Slots.Num()) % Slots.Num();
}

void UCardInventoryComponent::Clear()
{
	Slots.Reset();
	ActiveIndex = 0;
	PendingTetherShots = 0;
	TetherTimer = 0.f;
	Feedback.Reset();
	FeedbackTime = -10.f;
	LastUseTime = -10.f;
	LastUsedCard = ECardType::None;
}

ECardType UCardInventoryComponent::GetActiveCard() const
{
	return Slots.IsValidIndex(ActiveIndex) ? Slots[ActiveIndex] : ECardType::None;
}

ECardType UCardInventoryComponent::RemoveActive()
{
	if (!Slots.IsValidIndex(ActiveIndex))
	{
		return ECardType::None;
	}
	const ECardType Card = Slots[ActiveIndex];
	Slots.RemoveAt(ActiveIndex);
	ActiveIndex = FMath::Clamp(ActiveIndex, 0, FMath::Max(0, Slots.Num() - 1));
	LastUsedCard = Card;
	if (const UWorld* World = GetWorld())
	{
		LastUseTime = World->GetTimeSeconds();
	}
	return Card;
}

// ---------------------------------------------------------------------------------------------------------
// Attacks
// ---------------------------------------------------------------------------------------------------------
bool UCardInventoryComponent::UseAttack()
{
	AKineticCharacter* Char = GetKineticOwner();
	if (!Char || !Char->IsAlive())
	{
		return false;
	}
	const ECardType Card = RemoveActive();
	if (Card == ECardType::None)
	{
		SetFeedback(TEXT("NO CARD"));
		return false;
	}
	if (UFirstPersonKatanaComponent* Katana = Char->GetKatana())
	{
		Katana->PlayFlourish(KineticPalette::CardColor(Card));
	}
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::SoulCardCast);
	switch (Card)
	{
	case ECardType::Kunai: AttackKunai(); break;
	case ECardType::Scatter: AttackScatter(); break;
	case ECardType::Surge: AttackSurge(); break;
	case ECardType::Tether: AttackTether(); break;
	case ECardType::Prism: AttackPrism(); break;
	case ECardType::Vortex: AttackVortex(); break;
	default: break;
	}
	TryEcho(Card);
	return true;
}

static FVector HandLocation(const AKineticCharacter* Char)
{
	const FVector View = Char->GetViewLocation();
	const FRotator Rot = Char->GetViewDirection().Rotation();
	const FRotationMatrix M(Rot);
	return View + M.GetUnitAxis(EAxis::X) * 35.f + M.GetUnitAxis(EAxis::Y) * 16.f - M.GetUnitAxis(EAxis::Z) * 14.f;
}

void UCardInventoryComponent::AttackKunai()
{
	AKineticCharacter* Char = GetKineticOwner();
	UWorld* World = GetWorld();
	if (!Char || !World)
	{
		return;
	}
	const FVector Start = Char->GetViewLocation();
	const FVector Dir = Char->GetViewDirection();
	FVector End;
	KineticTrace::ClearDistance(World, Start, Start + Dir * KunaiRange, &End);

	FKineticHit Hit;
	Hit.Source = EKillSource::Kunai;
	Hit.From = Start;
	TArray<ABaseEnemy*> Killed;
	int32 Blocked = 0;
	KineticCombat::HitSegment(World, Start, End, 30.f, Hit, 1, &Killed, &Blocked);

	FVector BeamEnd = End;
	if (Killed.Num() > 0 && IsValid(Killed[0]))
	{
		BeamEnd = Killed[0]->GetAimPoint();
	}
	AKineticFX::SpawnBeam(World, HandLocation(Char), BeamEnd, KineticPalette::Kunai, 5.f, 0.2f);
	AKineticFX::SpawnSpark(World, BeamEnd, KineticPalette::Kunai, 1.f);
	Char->AddTrauma(0.12f);

	// Ricochet Kunai: chain to nearby enemies after a kill.
	if (bRicochetKunai && Killed.Num() > 0 && IsValid(Killed[0]))
	{
		FVector From = Killed[0]->GetAimPoint();
		const AActor* Exclude = Killed[0];
		for (int32 Bounce = 0; Bounce < 2; ++Bounce)
		{
			ABaseEnemy* Next = KineticCombat::FindNearest(World, From, 1900.f, Exclude, true);
			if (!Next)
			{
				break;
			}
			const FVector To = Next->GetAimPoint();
			AKineticFX::SpawnBeam(World, From, To, KineticPalette::Kunai, 4.f, 0.22f);
			FKineticHit H;
			H.Source = EKillSource::Kunai;
			H.From = From;
			if (Next->ReceiveHit(H) != EEnemyHitResult::Killed)
			{
				break;
			}
			From = To;
			Exclude = Next;
		}
	}
}

void UCardInventoryComponent::AttackScatter()
{
	AKineticCharacter* Char = GetKineticOwner();
	UWorld* World = GetWorld();
	if (!Char || !World)
	{
		return;
	}
	const FVector Start = Char->GetViewLocation();
	const FVector Dir = Char->GetViewDirection();

	FKineticHit Hit;
	Hit.Source = EKillSource::Scatter;
	Hit.From = Start;
	Hit.bBreaksShields = true;
	KineticCombat::HitCone(World, Start, Dir, ScatterRange, ScatterHalfAngle, Hit, true);

	// The blast also erases hostile shots in front.
	const float CosA = FMath::Cos(FMath::DegreesToRadians(ScatterHalfAngle + 10.f));
	for (TActorIterator<AKineticProjectile> It(World); It; ++It)
	{
		AKineticProjectile* P = *It;
		if (!IsValid(P) || !P->IsHostile())
		{
			continue;
		}
		const FVector To = P->GetActorLocation() - Start;
		const float D = To.Size();
		if (D < ScatterRange && FVector::DotProduct(To / FMath::Max(D, 1.f), Dir) > CosA)
		{
			P->Expire(true);
		}
	}

	// FX: fan of kinetic streaks + muzzle ring.
	const FVector Hand = HandLocation(Char);
	const FRotator Base = Dir.Rotation();
	for (int32 i = 0; i < 9; ++i)
	{
		const FRotator R = Base + FRotator(FMath::FRandRange(-ScatterHalfAngle, ScatterHalfAngle) * 0.6f, FMath::FRandRange(-ScatterHalfAngle, ScatterHalfAngle), 0.f);
		FVector End;
		KineticTrace::ClearDistance(World, Start, Start + R.Vector() * ScatterRange * FMath::FRandRange(0.6f, 1.f), &End);
		AKineticFX::SpawnBeam(World, Hand, End, KineticPalette::Scatter, 4.f, 0.16f);
	}
	AKineticFX::SpawnSpark(World, Hand + Dir * 40.f, KineticPalette::Scatter, 2.f);

	// Recoil.
	if (UKineticMovementComponent* Move = Char->GetKineticMovement())
	{
		Move->Velocity -= Dir * 380.f;
	}
	Char->AddTrauma(0.4f);
	Char->AddFOVKick(4.f);
}

void UCardInventoryComponent::AttackSurge()
{
	AKineticCharacter* Char = GetKineticOwner();
	UWorld* World = GetWorld();
	if (!Char || !World)
	{
		return;
	}
	const FVector Start = Char->GetViewLocation();
	const FVector Dir = Char->GetViewDirection();
	FVector End;
	KineticTrace::ClearDistance(World, Start, Start + Dir * SurgeRange, &End);

	FKineticHit Hit;
	Hit.Source = EKillSource::Surge;
	Hit.From = Start;
	KineticCombat::HitSegment(World, Start, End, SurgeWidth, Hit, 0);

	AKineticFX::SpawnBeam(World, HandLocation(Char) + Dir * 30.f, End, KineticPalette::Surge, 38.f, 0.28f);
	AKineticFX::SpawnBeam(World, HandLocation(Char) + Dir * 30.f, End, FLinearColor(0.9f, 0.8f, 1.f), 8.f, 0.2f);
	AKineticFX::SpawnRing(World, End, KineticPalette::Surge, 220.f, 0.3f);
	Char->AddTrauma(0.3f);
	Char->AddFOVKick(5.f);
}

void UCardInventoryComponent::AttackTether()
{
	PendingTetherShots = 3;
	TetherTimer = 0.f;
	FireTetherBolt();
}

void UCardInventoryComponent::FireTetherBolt()
{
	AKineticCharacter* Char = GetKineticOwner();
	UWorld* World = GetWorld();
	if (!Char || !World || PendingTetherShots <= 0)
	{
		PendingTetherShots = 0;
		return;
	}
	--PendingTetherShots;
	TetherTimer = TetherInterval;

	const FVector Start = Char->GetViewLocation();
	const FVector Dir = Char->GetViewDirection();
	FVector Aim;
	KineticTrace::ClearDistance(World, Start, Start + Dir * 9000.f, &Aim);

	// Light aim assist: home on the enemy closest to the crosshair inside a narrow cone.
	AActor* Homing = nullptr;
	float BestDot = FMath::Cos(FMath::DegreesToRadians(7.f));
	for (TActorIterator<ABaseEnemy> It(World); It; ++It)
	{
		ABaseEnemy* E = *It;
		if (!IsValid(E) || E->IsDead())
		{
			continue;
		}
		const FVector To = (E->GetAimPoint() - Start);
		const float Dot = FVector::DotProduct(To.GetSafeNormal(), Dir);
		if (Dot > BestDot && !KineticTrace::IsBlocked(World, Start, E->GetAimPoint(), E))
		{
			BestDot = Dot;
			Homing = E;
		}
	}
	const FVector Hand = HandLocation(Char);
	const FVector Spread = FMath::VRand() * 0.012f;
	const FVector ShotDir = ((Aim - Hand).GetSafeNormal() + Spread).GetSafeNormal();
	AKineticProjectile* P = AKineticProjectile::Fire(World, Hand, ShotDir * TetherSpeed, EProjectileTeam::Friendly,
		KineticPalette::Tether, EKillSource::Tether, Char);
	if (P && Homing)
	{
		P->SetHoming(Homing);
	}
	Char->AddTrauma(0.07f);
}

void UCardInventoryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (PendingTetherShots > 0)
	{
		TetherTimer -= DeltaTime;
		if (TetherTimer <= 0.f)
		{
			FireTetherBolt();
		}
	}
}

// ---------------------------------------------------------------------------------------------------------
// Sacrifice
// ---------------------------------------------------------------------------------------------------------
bool UCardInventoryComponent::Sacrifice()
{
	AKineticCharacter* Char = GetKineticOwner();
	UWorld* World = GetWorld();
	if (!Char || !World || !Char->IsAlive())
	{
		return false;
	}
	const ECardType Card = GetActiveCard();
	if (Card == ECardType::None)
	{
		SetFeedback(TEXT("NO CARD"));
		return false;
	}

	switch (Card)
	{
	case ECardType::Kunai:
		Char->PerformAirDash();
		break;
	case ECardType::Scatter:
	{
		Char->PerformBlastJump();
		const FVector Below = Char->GetActorLocation() - FVector(0.f, 0.f, 250.f);
		KineticCombat::StunRadius(World, Below, 560.f, 2.5f);
		AKineticFX::SpawnRing(World, Char->GetActorLocation() - FVector(0.f, 0.f, 85.f), KineticPalette::Scatter, 560.f, 0.35f);
		break;
	}
	case ECardType::Surge:
		Char->PerformMeteorSlam();
		break;
	case ECardType::Tether:
		if (!Char->PerformGrappleZip())
		{
			SetFeedback(TEXT("NO GRAPPLE TARGET"));
			return false;
		}
		break;
	case ECardType::Prism:
		Char->PerformPrismDash();
		break;
	case ECardType::Vortex:
		SacrificeVortex();
		break;
	default:
		return false;
	}

	RemoveActive();
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::SoulCardSacrifice);
	TryEcho(Card);
	if (UFirstPersonKatanaComponent* Katana = Char->GetKatana())
	{
		Katana->PlayFlourish(KineticPalette::CardColor(Card));
	}
	AKineticFX::SpawnSpark(World, Char->GetActorLocation(), KineticPalette::CardColor(Card), 2.f);
	if (bShatterWave)
	{
		TriggerShatterWave();
	}
	return true;
}

void UCardInventoryComponent::TriggerShatterWave()
{
	AKineticCharacter* Char = GetKineticOwner();
	UWorld* World = GetWorld();
	if (!Char || !World)
	{
		return;
	}
	FKineticHit Hit;
	Hit.Source = EKillSource::Shockwave;
	Hit.From = Char->GetActorLocation();
	Hit.bBreaksShields = true;
	KineticCombat::HitRadius(World, Char->GetActorLocation(), ShatterWaveRadius, Hit, true);
	AKineticFX::SpawnRing(World, Char->GetActorLocation(), FLinearColor(0.9f, 0.95f, 1.f), ShatterWaveRadius, 0.3f);
	Char->AddTrauma(0.25f);
}

ECardType UCardInventoryComponent::RefundLastUsed()
{
	const ECardType Card = LastUsedCard;
	if (Card == ECardType::None || !AddCard(Card))
	{
		return ECardType::None;
	}
	LastUsedCard = ECardType::None;
	return Card;
}

// ---------------------------------------------------------------------------------------------------------
// PRISM: refractor beam that bounces off walls twice
// ---------------------------------------------------------------------------------------------------------
void UCardInventoryComponent::AttackPrism()
{
	AKineticCharacter* Char = GetKineticOwner();
	UWorld* World = GetWorld();
	if (!Char || !World)
	{
		return;
	}
	FVector Start = Char->GetViewLocation();
	FVector Dir = Char->GetViewDirection();
	FVector VisualStart = HandLocation(Char);
	float Remaining = KineticTuning::PrismRange;
	FKineticHit Hit;
	Hit.Source = EKillSource::Prism;
	Hit.bBreaksShields = true; // light refracts around shields
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PrismBeam), false, Char);
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);
	for (int32 Bounce = 0; Bounce <= KineticTuning::PrismBounces && Remaining > 10.f; ++Bounce)
	{
		FHitResult Wall;
		const FVector End = Start + Dir * Remaining;
		const bool bHitWall = World->LineTraceSingleByObjectType(Wall, Start, End, Obj, Params);
		const FVector SegEnd = bHitWall ? FVector(Wall.ImpactPoint) : End;
		Hit.From = Start;
		Hit.Impulse = Dir * 1100.f;
		KineticCombat::HitSegment(World, Start, SegEnd, KineticTuning::PrismWidth, Hit, 0);
		AKineticFX::SpawnBeam(World, VisualStart, SegEnd, KineticPalette::Prism, 9.f, 0.3f);
		AKineticFX::SpawnBeam(World, VisualStart, SegEnd, KineticPalette::Kunai, 3.f, 0.45f);
		Remaining -= FVector::Dist(Start, SegEnd);
		if (!bHitWall)
		{
			break;
		}
		AKineticFX::SpawnSpark(World, SegEnd, KineticPalette::Prism, 1.3f);
		Dir = Dir.MirrorByVector(Wall.ImpactNormal).GetSafeNormal();
		Start = SegEnd + Wall.ImpactNormal * 4.f;
		VisualStart = Start;
	}
	Char->AddTrauma(0.15f);
}

// ---------------------------------------------------------------------------------------------------------
// VORTEX: gravity well (attack) / repulse wave that flings airborne shots back (sacrifice)
// ---------------------------------------------------------------------------------------------------------
void UCardInventoryComponent::AttackVortex()
{
	AKineticCharacter* Char = GetKineticOwner();
	UWorld* World = GetWorld();
	if (!Char || !World)
	{
		return;
	}
	const FVector Start = Char->GetViewLocation();
	FVector Point;
	const float Dist = KineticTrace::ClearDistance(World, Start, Start + Char->GetViewDirection() * KineticTuning::VortexRange, &Point);
	// Pull the well slightly out of the wall it hit.
	if (Dist < KineticTuning::VortexRange - 1.f)
	{
		Point -= Char->GetViewDirection() * 120.f;
	}
	AVortexWellActor::Spawn(World, Point);
	AKineticFX::SpawnBeam(World, HandLocation(Char), Point, KineticPalette::Vortex, 5.f, 0.25f);
	Char->AddTrauma(0.12f);
}

void UCardInventoryComponent::SacrificeVortex()
{
	AKineticCharacter* Char = GetKineticOwner();
	UWorld* World = GetWorld();
	if (!Char || !World)
	{
		return;
	}
	const FVector C = Char->GetActorLocation();
	FKineticHit Hit;
	Hit.Source = EKillSource::Vortex;
	Hit.From = C;
	Hit.bBreaksShields = true;
	KineticCombat::HitRadius(World, C, KineticTuning::VortexShockRadius, Hit, true);

	// Every hostile shot in the air is reflected toward the enemy closest to it.
	int32 Redirected = 0;
	for (TActorIterator<AKineticProjectile> It(World); It; ++It)
	{
		AKineticProjectile* P = *It;
		if (!IsValid(P) || !P->IsHostile())
		{
			continue;
		}
		ABaseEnemy* Best = nullptr;
		float BestD = TNumericLimits<float>::Max();
		for (TActorIterator<ABaseEnemy> E(World); E; ++E)
		{
			if (IsValid(*E) && !E->IsDead())
			{
				const float D = FVector::DistSquared(E->GetAimPoint(), P->GetActorLocation());
				if (D < BestD)
				{
					BestD = D;
					Best = *E;
				}
			}
		}
		const FVector NewDir = Best ? (Best->GetAimPoint() - P->GetActorLocation()).GetSafeNormal() : -P->GetShotVelocity().GetSafeNormal();
		P->Deflect(NewDir, KineticTuning::VortexRedirectSpeed, Best);
		++Redirected;
	}
	AKineticFX::SpawnRing(World, C, KineticPalette::Vortex, KineticTuning::VortexShockRadius, 0.35f);
	AKineticFX::SpawnRing(World, C + FVector(0.f, 0.f, 60.f), FLinearColor::White, KineticTuning::VortexShockRadius * 0.7f, 0.25f);
	Char->GrantInvulnerability(0.3f);
	Char->AddTrauma(0.35f);
	if (Redirected > 0)
	{
		SetFeedback(FString::Printf(TEXT("REPULSE  x%d"), Redirected));
	}
}

void UCardInventoryComponent::TryEcho(ECardType Card)
{
	if (!bCardEcho || Card == ECardType::None || FMath::FRand() >= KineticTuning::UpCardEchoChance)
	{
		return;
	}
	if (AddCard(Card))
	{
		SetFeedback(FString::Printf(TEXT("CARD ECHO  +%s"), ShardCards::Get(Card).Name));
	}
}
