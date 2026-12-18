#include "Arena/TrainingDirector.h"
#include "Arena/TrainingData.h"
#include "Arena/ArenaManager.h"
#include "Arena/BlinkAnchorActor.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Cards/CardInventoryComponent.h"
#include "Cards/ProjectileActor.h"
#include "Cards/ShardPickupActor.h"
#include "Core/KineticTimeSubsystem.h"
#include "Core/KineticVisuals.h"
#include "Enemies/BaseEnemy.h"
#include "FX/KineticFX.h"
#include "Player/KineticCharacter.h"
#include "Player/KineticMovementComponent.h"
#include "Player/ThrownKatanaActor.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Engine/World.h"

namespace
{
	const FLinearColor DoorClosedColor(1.f, 0.12f, 0.08f);
	const FLinearColor DoorOpenColor(0.1f, 1.f, 0.55f);
	constexpr float DoorOpenSeconds = 0.9f;

	float YawToward(const FVector& From, const FVector& To)
	{
		return (To - From).GetSafeNormal2D().Rotation().Yaw;
	}

	/** Player standing (or landing) on the deck between MinX and MaxX. */
	bool OnDeck(const FVector& P, float MinX, float MaxX, float TopZ = 0.f, float HalfY = KineticTraining::PlatHalfY)
	{
		return P.X >= MinX && P.X <= MaxX && FMath::Abs(P.Y) <= HalfY && P.Z > TopZ - 40.f && P.Z < TopZ + 400.f;
	}
}

ATrainingDirector::ATrainingDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	SetCanBeDamaged(false);
}

void ATrainingDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearStageContent();
	Super::EndPlay(EndPlayReason);
}

AKineticCharacter* ATrainingDirector::GetPlayer() const
{
	return Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

void ATrainingDirector::Begin(AArenaManager* InArena)
{
	using namespace KineticTraining;
	Arena = InArena;
	const float DoorXs[4] = { Door1X, Door2X, Door3X, Door4X };
	for (int32 i = 0; i < 4; ++i)
	{
		BuildDoor(i, DoorXs[i]);
	}
	StartStage(0, false);
}

void ATrainingDirector::BuildDoor(int32 Index, float X)
{
	using namespace KineticTraining;
	USceneComponent* Door = NewObject<USceneComponent>(this);
	Door->SetupAttachment(Root);
	Door->RegisterComponent();
	Door->SetRelativeLocation(FVector(X, 0.f, 0.f));
	UMaterialInstanceDynamic* Slab = KineticVisuals::MakeSurface(this, KineticPalette::Wall, 0.6f);
	UMaterialInstanceDynamic* Glow = KineticVisuals::MakeGlow(this, DoorClosedColor, 5.f);
	const float Width = PlatHalfY * 2.f + 40.f;
	UStaticMeshComponent* Block = KineticVisuals::AddPart(this, Door, EKineticShape::Cube, FVector(0.f, 0.f, DoorHeight * 0.5f),
		FVector(0.6f, Width / 100.f, DoorHeight / 100.f), FRotator::ZeroRotator, Slab, true, true);
	// Glowing bars on both faces so the locked state reads from far away.
	for (int32 k = 0; k < 4; ++k)
	{
		const float Z = 90.f + k * 150.f;
		KineticVisuals::AddPart(this, Door, EKineticShape::Cube, FVector(-32.f, 0.f, Z), FVector(0.04f, Width / 100.f * 0.92f, 0.1f), FRotator::ZeroRotator, Glow, false, false);
		KineticVisuals::AddPart(this, Door, EKineticShape::Cube, FVector(32.f, 0.f, Z), FVector(0.04f, Width / 100.f * 0.92f, 0.1f), FRotator::ZeroRotator, Glow, false, false);
	}
	Doors.Add(Door);
	DoorBlocks.Add(Block);
	DoorGlow.Add(Glow);
	DoorOpen.Add(0.f);
	bDoorOpening.Add(false);
	(void)Index;
}

void ATrainingDirector::StartStage(int32 NewStage, bool bMovePlayer)
{
	using namespace KineticTraining;
	ClearStageContent();
	Stage = NewStage;
	bTargetDown = false;
	bMidCheckpoint = false;
	RespawnTargetTimer = 0.f;
	bSawMove = bSawWallrun = bSawSlide = bSawThrowAnchor = bSawBlink = bSawCard = bSawSensory = bSawPad = false;
	if (const UWorld* World = GetWorld())
	{
		StageStartReal = World->GetRealTimeSeconds();
	}
	const FVector Spawns[5] = { Spawn1, Spawn2, Spawn3, Spawn4, Spawn5 };
	if (Stage < NumStages)
	{
		Checkpoint = Spawns[Stage];
		CheckpointYaw = 0.f;
	}
	SpawnStageContent();
	if (bMovePlayer)
	{
		if (AKineticCharacter* P = GetPlayer())
		{
			P->ResetForArena(Checkpoint, CheckpointYaw);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Training: stage %d"), Stage + 1);
}

void ATrainingDirector::CompleteStage()
{
	if (Stage >= KineticTraining::NumStages)
	{
		return;
	}
	if (DoorOpen.IsValidIndex(Stage))
	{
		bDoorOpening[Stage] = true;
		KineticVisuals::SetStrength(DoorGlow[Stage], 4.f);
		KineticVisuals::SetColor(DoorGlow[Stage], DoorOpenColor);
	}
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::ArenaClear);
	const int32 Cleared = Stage + 1;
	if (Cleared < KineticTraining::NumStages)
	{
		if (Arena)
		{
			Arena->Announce(FString::Printf(TEXT("STAGE %d CLEAR  //  DOOR OPEN"), Cleared));
		}
		StartStage(Cleared, false);
	}
	else
	{
		Stage = KineticTraining::NumStages;
		ClearStageContent();
	}
	UE_LOG(LogTemp, Log, TEXT("Training: stage %d complete"), Cleared);
}

void ATrainingDirector::DebugSkipToStage(int32 NewStage)
{
	NewStage = FMath::Clamp(NewStage, 0, KineticTraining::NumStages - 1);
	for (int32 i = 0; i < NewStage && i < DoorOpen.Num(); ++i)
	{
		DoorOpen[i] = 1.f;
		bDoorOpening[i] = true;
	}
	StartStage(NewStage, true);
}

ABaseEnemy* ATrainingDirector::SpawnStageEnemy(EEnemyType Type, const FVector& Surface, const FVector& LookAt)
{
	if (!Arena)
	{
		return nullptr;
	}
	FArenaEnemySpawn S;
	S.Type = Type;
	S.Location = Surface;
	S.Yaw = YawToward(Surface, LookAt);
	ABaseEnemy* E = Arena->SpawnEnemy(S);
	if (E)
	{
		E->SetDifficulty(KineticTraining::EnemySpeedScale);
		E->OnDied.AddUObject(this, &ATrainingDirector::OnStageEnemyDied);
		StageEnemies.Add(E);
	}
	return E;
}

void ATrainingDirector::SpawnStageContent()
{
	using namespace KineticTraining;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	switch (Stage)
	{
	case 1:
		if (!bTargetDown)
		{
			SpawnStageEnemy(EEnemyType::Sentinel, Sentinel2, Spawn2);
		}
		break;
	case 2:
		if (!bTargetDown)
		{
			SpawnStageEnemy(EEnemyType::Rusher, Enemy3, Spawn3);
		}
		break;
	case 3:
		if (!bTargetDown)
		{
			SpawnStageEnemy(EEnemyType::Sentinel, Sentinel4, Spawn4);
		}
		AShardPickupActor::SpawnPickup(World, Card4A + FVector(0.f, 0.f, 95.f), ECardType::Kunai, false);
		AShardPickupActor::SpawnPickup(World, Card4B + FVector(0.f, 0.f, 95.f), ECardType::Kunai, false);
		break;
	case 4:
		SpawnStageEnemy(EEnemyType::Sentinel, Sentinel5A, Spawn5);
		SpawnStageEnemy(EEnemyType::Sentinel, Sentinel5B, Spawn5);
		break;
	default:
		break;
	}
}

void ATrainingDirector::ClearStageContent()
{
	for (const TWeakObjectPtr<ABaseEnemy>& W : StageEnemies)
	{
		if (ABaseEnemy* E = W.Get())
		{
			E->OnDied.RemoveAll(this);
			if (AController* C = E->GetController())
			{
				C->Destroy();
			}
			E->Destroy();
		}
	}
	StageEnemies.Reset();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	TArray<AActor*> Kill;
	for (TActorIterator<AKineticProjectile> It(World); It; ++It) { Kill.Add(*It); }
	for (TActorIterator<AShardPickupActor> It(World); It; ++It) { Kill.Add(*It); }
	for (AActor* A : Kill)
	{
		if (IsValid(A))
		{
			A->Destroy();
		}
	}
}

void ATrainingDirector::RestartStage()
{
	if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
	{
		Time->ClearAll();
	}
	ClearStageContent();
	if (AKineticCharacter* P = GetPlayer())
	{
		P->ResetForArena(Checkpoint, CheckpointYaw);
	}
	RespawnTargetTimer = 0.f;
	SpawnStageContent();
	Flash(bMidCheckpoint ? TEXT("CHECKPOINT") : TEXT("TRY AGAIN  -  NO PENALTY"));
}

void ATrainingDirector::OnStageEnemyDied(ABaseEnemy* Enemy, EKillSource Source)
{
	switch (Stage)
	{
	case 1:
		if (Source == EKillSource::DeflectedShot)
		{
			bTargetDown = true;
			Flash(TEXT("PERFECT  -  SHOTS GO BACK WHERE THEY CAME FROM"));
		}
		else
		{
			// The lesson is the deflect: bring it back.
			RespawnTargetTimer = 1.2f;
			Flash(TEXT("NOT LIKE THAT  -  DEFLECT ITS SHOT  [LMB]"));
		}
		break;
	case 2:
		bTargetDown = true;
		Flash(TEXT("KILL  =  BLINK RECHARGED  [E]"));
		break;
	case 3:
		bTargetDown = true;
		Flash(TEXT("TARGET DOWN  -  NOW AIR DASH  [RMB]"));
		break;
	default:
		break;
	}
	StageEnemies.RemoveAll([Enemy](const TWeakObjectPtr<ABaseEnemy>& W) { return W.Get() == Enemy || !W.IsValid(); });
}

void ATrainingDirector::NotifyPortalEntered()
{
	if (Stage == KineticTraining::NumStages - 1)
	{
		CompleteStage();
	}
}

void ATrainingDirector::Flash(const FString& Text)
{
	FlashText = Text;
	if (const UWorld* World = GetWorld())
	{
		FlashTime = World->GetRealTimeSeconds();
	}
}

FString ATrainingDirector::GetFlash(float& OutAge) const
{
	const UWorld* World = GetWorld();
	OutAge = World ? World->GetRealTimeSeconds() - FlashTime : 100.f;
	return FlashText;
}

void ATrainingDirector::Tick(float DeltaSeconds)
{
	using namespace KineticTraining;
	Super::Tick(DeltaSeconds);
	const float Real = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);

	// Door animation: sink into the floor, then stop blocking.
	for (int32 i = 0; i < Doors.Num(); ++i)
	{
		if (!bDoorOpening[i] || !IsValid(Doors[i]))
		{
			continue;
		}
		DoorOpen[i] = FMath::Min(1.f, DoorOpen[i] + Real / DoorOpenSeconds);
		const float E = DoorOpen[i] * DoorOpen[i] * (3.f - 2.f * DoorOpen[i]);
		FVector L = Doors[i]->GetRelativeLocation();
		L.Z = -(DoorHeight + 20.f) * E;
		Doors[i]->SetRelativeLocation(L);
		if (DoorOpen[i] >= 1.f && Doors[i]->IsVisible())
		{
			Doors[i]->SetVisibility(false, true);
			if (IsValid(DoorBlocks[i]))
			{
				DoorBlocks[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
	}

	AKineticCharacter* P = GetPlayer();
	if (!P || !P->IsAlive() || Stage >= NumStages)
	{
		return;
	}
	const FVector Loc = P->GetActorLocation();
	const UKineticMovementComponent* Move = P->GetKineticMovement();
	const UWorld* World = GetWorld();
	const bool bAfterStageStart = World && P->GetLastBlinkRealTime() > StageStartReal;

	if (RespawnTargetTimer > 0.f)
	{
		RespawnTargetTimer -= Real;
		if (RespawnTargetTimer <= 0.f && Stage == 1 && !bTargetDown)
		{
			SpawnStageContent();
		}
	}

	switch (Stage)
	{
	case 0:
		bSawMove |= P->HasMovedThisAttempt() && P->GetHorizontalSpeed() > 300.f;
		bSawWallrun |= Move && Move->IsWallRunning();
		bSawSlide |= Move && Move->IsSliding();
		if (!bMidCheckpoint && OnDeck(Loc, P2MinX, P2MaxX))
		{
			bMidCheckpoint = true;
			Checkpoint = FVector((P2MinX + P2MaxX) * 0.5f, 0.f, 100.f);
			Flash(TEXT("CHECKPOINT"));
		}
		if (OnDeck(Loc, P3MinX, Door1X))
		{
			CompleteStage();
		}
		break;
	case 1:
		if (bTargetDown)
		{
			CompleteStage();
		}
		break;
	case 2:
		for (TActorIterator<ABlinkAnchorActor> It(GetWorld()); It; ++It)
		{
			bSawThrowAnchor |= It->HasKatana();
		}
		bSawBlink |= bAfterStageStart;
		bSawThrowAnchor |= bSawBlink;
		if (!bMidCheckpoint && OnDeck(Loc, P4MinX, Door3X) && !bTargetDown)
		{
			bMidCheckpoint = true;
			Checkpoint = FVector(P4MinX + 250.f, 0.f, 100.f);
		}
		if (bTargetDown && OnDeck(Loc, P4MinX, Door3X))
		{
			CompleteStage();
		}
		break;
	case 3:
		if (const UCardInventoryComponent* Cards = P->GetCards())
		{
			bSawCard |= Cards->HasAnyCard();
		}
		if (bTargetDown && OnDeck(Loc, P5MinX, Door4X))
		{
			CompleteStage();
		}
		break;
	case 4:
		bSawPad |= Loc.X > Pad5.X + 300.f;
		bSawSensory |= P->IsSensoryActive();
		break;
	default:
		break;
	}
}

FString ATrainingDirector::GetStageTitle() const
{
	switch (Stage)
	{
	case 0: return TEXT("1 / 5   MOVEMENT");
	case 1: return TEXT("2 / 5   SWORD & DEFLECT");
	case 2: return TEXT("3 / 5   THROW & BLINK");
	case 3: return TEXT("4 / 5   SOUL CARD");
	case 4: return TEXT("5 / 5   SENSORY BOOST");
	default: return TEXT("TRAINING COMPLETE");
	}
}

void ATrainingDirector::GetSteps(TArray<FTrainingStep>& Out) const
{
	Out.Reset();
	auto Add = [&Out](const TCHAR* Keys, const TCHAR* Label, bool bDone)
	{
		FTrainingStep S;
		S.Keys = Keys;
		S.Label = Label;
		S.bDone = bDone;
		Out.Add(S);
	};
	switch (Stage)
	{
	case 0:
		Add(TEXT("W A S D"), TEXT("RUN"), bSawMove);
		Add(TEXT("SPACE"), TEXT("JUMP ONTO THE CYAN WALL = WALLRUN"), bSawWallrun);
		Add(TEXT("CTRL + SPACE"), TEXT("SLIDE-JUMP OVER THE GAP"), bSawSlide);
		break;
	case 1:
		Add(TEXT("LMB"), TEXT("SLASH THE RED SHOT AS IT REACHES YOU"), bTargetDown);
		Add(TEXT(""), TEXT("THE DEFLECTED SHOT KILLS THE SENTINEL"), bTargetDown);
		break;
	case 2:
		Add(TEXT("V / MMB"), TEXT("THROW THE KATANA INTO THE CRYSTAL"), bSawThrowAnchor);
		Add(TEXT("E"), TEXT("BLINK TO IT  (FREE, RESTORES AIR JUMPS)"), bSawBlink);
		Add(TEXT("LMB / E"), TEXT("CUT THE ENEMY  -  A KILL RECHARGES BLINK"), bTargetDown);
		break;
	case 3:
		Add(TEXT(""), TEXT("PICK UP THE KUNAI CARDS"), bSawCard);
		Add(TEXT("F"), TEXT("CARD ATTACK: SHOOT THE TOWER SENTINEL"), bTargetDown);
		Add(TEXT("SPACE + RMB"), TEXT("SACRIFICE A CARD IN THE AIR = AIR DASH"), false);
		break;
	case 4:
		Add(TEXT("SPACE"), TEXT("RIDE THE JUMP PAD"), bSawPad);
		Add(TEXT("SHIFT"), TEXT("HOLD IN THE AIR: SLOW TIME, DODGE THE SHOTS"), bSawSensory);
		Add(TEXT(""), TEXT("ENTER THE PORTAL"), false);
		break;
	default:
		break;
	}
}

void ATrainingDirector::DebugKillStageEnemies(EKillSource Source)
{
	TArray<ABaseEnemy*> Live;
	for (const TWeakObjectPtr<ABaseEnemy>& W : StageEnemies)
	{
		if (ABaseEnemy* E = W.Get())
		{
			if (!E->IsDead())
			{
				Live.Add(E);
			}
		}
	}
	for (ABaseEnemy* E : Live)
	{
		FKineticHit Hit;
		Hit.Source = Source;
		Hit.From = E->GetActorLocation() + FVector(-200.f, 0.f, 0.f);
		Hit.bBreaksShields = true;
		E->ReceiveHit(Hit);
	}
}
