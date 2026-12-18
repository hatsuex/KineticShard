#include "Core/KineticGameMode.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Core/KineticGameInstance.h"
#include "Core/KineticSaveGame.h"
#include "Core/KineticAchievements.h"
#include "Core/KineticTimeSubsystem.h"
#include "Arena/ArenaManager.h"
#include "Arena/BlinkAnchorActor.h"
#include "Arena/EnergyBarrelActor.h"
#include "Arena/LaserGateActor.h"
#include "Arena/TrainingDirector.h"
#include "Arena/TrainingData.h"
#include "Enemies/ArchitectBossEnemy.h"
#include "Cards/ProjectileActor.h"
#include "Cards/CardInventoryComponent.h"
#include "Cards/ShardCardData.h"
#include "Core/KineticTuning.h"
#include "Core/KineticCombat.h"
#include "Enemies/BaseEnemy.h"
#include "Enemies/RusherEnemy.h"
#include "Enemies/SentinelEnemy.h"
#include "EngineUtils.h"
#include "Player/KineticCharacter.h"
#include "Player/ThrownKatanaActor.h"
#include "Player/KineticPlayerController.h"
#include "KineticShard.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "Roguelike/UpgradeManagerComponent.h"
#include "UI/KineticHUD.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"

AKineticGameMode::AKineticGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	DefaultPawnClass = AKineticCharacter::StaticClass();
	PlayerControllerClass = AKineticPlayerController::StaticClass();
	HUDClass = AKineticHUD::StaticClass();
}

AKineticCharacter* AKineticGameMode::GetPlayerCharacter() const
{
	return Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

AKineticPlayerController* AKineticGameMode::GetKineticPC() const
{
	return Cast<AKineticPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
}

void AKineticGameMode::RestartPlayer(AController* NewPlayer)
{
	// No PlayerStart needed: the arena places the pawn.
	RestartPlayerAtTransform(NewPlayer, FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 600.f)));
}

void AKineticGameMode::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Arena = World->SpawnActor<AArenaManager>(AArenaManager::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P);
	MenuCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector(0.f, 0.f, 1000.f), FRotator::ZeroRotator, P);
	if (IsValid(MenuCamera) && MenuCamera->GetCameraComponent())
	{
		MenuCamera->GetCameraComponent()->SetFieldOfView(75.f);
		MenuCamera->GetCameraComponent()->bConstrainAspectRatio = false;
	}

	bAutomation = FParse::Param(FCommandLine::Get(), TEXT("KineticAutoShot"));
	// -KineticProbe: balance probe. Each arena, the player stands still at the spawn (vulnerable) for
	// KineticProbeSeconds and the time until the first death is logged = how much spawn pressure an arena has.
	bProbe = FParse::Param(FCommandLine::Get(), TEXT("KineticProbe"));
	bAutomation |= bProbe;
	int32 StartArena = -1;
	FParse::Value(FCommandLine::Get(), TEXT("KineticArena="), StartArena);

	if (FParse::Param(FCommandLine::Get(), TEXT("KineticAutoPlay")) || StartArena >= 0)
	{
		StartNewRun();
		if (StartArena > 0)
		{
			RunArenaIndex = StartArena;
			LoadRunArena();
		}
	}
	else
	{
		EnterFlow(EKineticFlow::MainMenu);
	}
}

void AKineticGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
	{
		Time->ClearAll();
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------
// Flow
// ---------------------------------------------------------------------------------------------------------
void AKineticGameMode::EnterFlow(EKineticFlow NewFlow)
{
	Flow = NewFlow;
	FlowTime = 0.f;
	AKineticPlayerController* PC = GetKineticPC();
	AKineticCharacter* Char = GetPlayerCharacter();

	switch (NewFlow)
	{
	case EKineticFlow::MainMenu:
		UKineticAudioSubsystem::PlayMusicTrack(this, TEXT("Menu"));
		if (PC)
		{
			PC->SetPause(false);
		}
		if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
		{
			Time->ClearAll();
		}
		if (IsValid(Arena))
		{
			Arena->LoadArena(FMath::RandRange(0, FMath::Max(0, Arena->GetNumLayouts() - 1)), 0);
			Arena->ClearDynamic();
			Arena->SetTimerFrozen(true);
		}
		if (Char)
		{
			Char->SetGameplayEnabled(false);
		}
		if (PC)
		{
			PC->SetViewTarget(MenuCamera);
			PC->SetUIMode(true);
		}
		break;

	case EKineticFlow::Playing:
		UKineticAudioSubsystem::PlayMusicTrack(this, GetArenaMusicTrack());
		if (PC)
		{
			PC->SetPause(false);
			if (Char)
			{
				PC->SetViewTarget(Char);
			}
			PC->SetUIMode(false);
		}
		if (Char)
		{
			Char->SetGameplayEnabled(true);
		}
		break;

	case EKineticFlow::Dying:
		break;

	case EKineticFlow::Draft:
	case EKineticFlow::Paused:
		if (PC)
		{
			PC->SetUIMode(true);
			PC->SetPause(true);
		}
		break;
	}
}

void AKineticGameMode::StartNewRun(int32 StartArena)
{
	StopTraining();
	FinishRunRecord();
	RunStartArena = FMath::Clamp(StartArena, 0, IsValid(Arena) ? FMath::Max(0, Arena->GetNumLayouts() - 1) : 0);
	RunArenaIndex = RunStartArena;
	RunPerfectDeflects = 0;
	RunTime = 0.f;
	RunScore = 0;
	Deaths = 0;
	bRunRecorded = false;
	LastResult = FArenaResult();
	DraftChoices.Reset();
	if (AKineticCharacter* Char = GetPlayerCharacter())
	{
		if (UUpgradeManagerComponent* Up = Char->GetUpgrades())
		{
			Up->ResetRun();
		}
	}
	LoadRunArena();
}

void AKineticGameMode::StartTraining()
{
	FinishRunRecord();
	StopTraining();
	if (!IsValid(Arena) || Arena->GetNumLayouts() == 0)
	{
		return;
	}
	bArenaSelectOpen = false;
	RunArenaIndex = 0;
	RunTime = 0.f;
	RunScore = 0;
	Deaths = 0;
	bRunRecorded = true; // training never records a run
	if (AKineticCharacter* Char = GetPlayerCharacter())
	{
		if (UUpgradeManagerComponent* Up = Char->GetUpgrades())
		{
			Up->ResetRun();
		}
		Char->SetGameplayEnabled(true);
	}
	EnterFlow(EKineticFlow::Playing);
	Arena->LoadArena(Arena->GetTrainingIndex(), 0);
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Training = GetWorld()->SpawnActor<ATrainingDirector>(ATrainingDirector::StaticClass(), FTransform::Identity, P);
	if (Training)
	{
		Training->Begin(Arena);
	}
	UKineticAudioSubsystem::PlayMusicTrack(this, GetArenaMusicTrack());
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::CountdownGo);
	Arena->Announce(TEXT("ARENA 00  //  TRAINING"));
	UE_LOG(LogKinetic, Log, TEXT("Training started"));
}

void AKineticGameMode::StopTraining()
{
	TrainingExitTimer = 0.f;
	if (IsValid(Training))
	{
		Training->Destroy();
	}
	Training = nullptr;
}

void AKineticGameMode::LoadRunArena()
{
	if (!IsValid(Arena) || Arena->GetNumLayouts() == 0)
	{
		return;
	}
	const int32 N = Arena->GetNumLayouts();
	AKineticCharacter* Char = GetPlayerCharacter();
	if (Char)
	{
		Char->SetGameplayEnabled(true);
	}
	EnterFlow(EKineticFlow::Playing);
	Arena->LoadArena(RunArenaIndex % N, RunArenaIndex / N);
	// Switch music AFTER LoadArena so Arena 8 (Boss) immediately transitions to MUS_Boss_Architect_Loop.
	UKineticAudioSubsystem::PlayMusicTrack(this, GetArenaMusicTrack());
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::CountdownGo);
	if (const FArenaLayout* Layout = Arena->GetLayout())
	{
		Arena->Announce(FString::Printf(TEXT("ARENA %02d  //  %s"), RunArenaIndex + 1, *Layout->Name));
	}
}

void AKineticGameMode::OnPlayerDied()
{
	if (Flow != EKineticFlow::Playing)
	{
		return;
	}
	if (!Training)
	{
		++Deaths;
		if (UKineticSaveGame* Stats = GetStatsSave())
		{
			++Stats->TotalDeaths;
		}
	}
	// Death freeze: a short slow-mo beat so the death banner ("KILLED BY ...") can be read; R skips it.
	DyingTimer = KineticTuning::DeathFreezeTime;
	if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
	{
		Time->RequestSlowMo(TEXT("Death"), KineticTuning::DeathFreezeTimeScale, KineticTuning::DeathFreezeTime);
	}
	EnterFlow(EKineticFlow::Dying);
}

void AKineticGameMode::RequestReset()
{
	if (Flow == EKineticFlow::Paused)
	{
		EnterFlow(EKineticFlow::Playing);
	}
	if (Flow != EKineticFlow::Playing && Flow != EKineticFlow::Dying)
	{
		return;
	}
	if (Training)
	{
		Training->RestartStage();
	}
	else if (IsValid(Arena))
	{
		Arena->ResetArena();
	}
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::RunReset);
	EnterFlow(EKineticFlow::Playing);
}

void AKineticGameMode::TogglePause()
{
	if (Flow == EKineticFlow::Playing)
	{
		EnterFlow(EKineticFlow::Paused);
	}
	else if (Flow == EKineticFlow::Paused)
	{
		EnterFlow(EKineticFlow::Playing);
	}
}

void AKineticGameMode::OnPortalEntered()
{
	if (Flow != EKineticFlow::Playing || !IsValid(Arena))
	{
		return;
	}
	if (Training)
	{
		if (!Training->IsComplete() && Training->GetStage() == 4)
		{
			Training->NotifyPortalEntered();
			Arena->SetTimerFrozen(true);
			Arena->Announce(TEXT("TRAINING COMPLETE  //  YOU ARE READY"));
			UKineticAudioSubsystem::Play2D(this, EKineticSFX::MedalUnlock);
			TrainingExitTimer = KineticTuning::TrainingExitDelay;
		}
		return;
	}
	const FArenaLayout* Layout = Arena->GetLayout();
	if (!Layout)
	{
		return;
	}
	Arena->SetTimerFrozen(true);
	const float Time = Arena->GetArenaTime();
	const EMedal Medal = KineticMedals::Evaluate(*Layout, Time);

	FArenaResult R;
	R.RunArenaNumber = RunArenaIndex + 1;
	R.LayoutIndex = Arena->GetLayoutIndex();
	R.Loop = Arena->GetLoop();
	R.Name = Layout->Name;
	R.Time = Time;
	R.Medal = Medal;
	R.AceTime = Layout->AceTime;
	R.GoldTime = Layout->GoldTime;
	R.SilverTime = Layout->SilverTime;
	const float LoopMult = 1.f + 0.25f * Arena->GetLoop();
	R.ScoreGained = FMath::RoundToInt((KineticMedals::Points(Medal) + FMath::Max(0.f, Layout->SilverTime - Time) * 25.f) * LoopMult);

	UKineticGameInstance* GI = bAutomation ? nullptr : GetGameInstance<UKineticGameInstance>(); // automation never writes the save
	if (GI)
	{
		R.bNewBest = GI->RecordArenaResult(R.LayoutIndex, Time, Medal);
		if (R.bNewBest)
		{
			if (UKineticSaveGame* Save = GI->GetSave())
			{
				FKineticGhostTrack Track = Arena->GetRecording();
				Track.Time = Time;
				Save->Ghosts.Add(R.LayoutIndex, MoveTemp(Track));
				GI->Persist();
			}
		}
		R.BestTime = GI->GetBestTime(R.LayoutIndex);
	}
	if (UKineticSaveGame* Stats = GetStatsSave())
	{
		++Stats->TotalArenasCleared;
		if (Medal == EMedal::Ace)
		{
			KineticAchievements::Unlock(this, EKineticAchievement::CyberMedal);
			bool bAllCyber = true;
			for (int32 i = 0; i < 8; ++i)
			{
				const uint8* M = Stats->BestMedals.Find(i);
				const bool bThis = (i == R.LayoutIndex) || (M && *M == static_cast<uint8>(EMedal::Ace));
				bAllCyber &= bThis;
			}
			if (bAllCyber)
			{
				KineticAchievements::Unlock(this, EKineticAchievement::FullCyber);
			}
		}
		if (Layout->bBoss)
		{
			KineticAchievements::Unlock(this, EKineticAchievement::ArchitectFalls);
			if (Stats->BossBestTime <= 0.f || Time < Stats->BossBestTime)
			{
				Stats->BossBestTime = Time;
			}
			if (Time < 45.f)
			{
				KineticAchievements::Unlock(this, EKineticAchievement::SpeedDemon);
			}
		}
		if (RunStartArena == 0 && Deaths == 0 && RunArenaIndex + 1 >= 8)
		{
			KineticAchievements::Unlock(this, EKineticAchievement::Flawless);
		}
		UE_LOG(LogKinetic, Log, TEXT("Stats: arenas cleared=%d kills=%d deaths=%d perfect=%d achievements=%d"), Stats->TotalArenasCleared, Stats->TotalKills, Stats->TotalDeaths, Stats->TotalPerfectDeflects, KineticAchievements::CountUnlocked(this));
	}
	PersistStats();
	RunTime += Time;
	RunScore += R.ScoreGained;
	LastResult = R;

	DraftChoices.Reset();
	if (AKineticCharacter* Char = GetPlayerCharacter())
	{
		if (UUpgradeManagerComponent* Up = Char->GetUpgrades())
		{
			DraftChoices = Up->RollDraft(3);
		}
	}
	EnterFlow(EKineticFlow::Draft);
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::ArenaClear);
	if (Medal == EMedal::Ace || Medal == EMedal::Gold || R.bNewBest)
	{
		UKineticAudioSubsystem::Play2D(this, EKineticSFX::MedalUnlock);
	}
	if (DraftChoices.Num() == 0)
	{
		SelectUpgrade(-1);
	}
}

void AKineticGameMode::SelectUpgrade(int32 Index)
{
	if (Flow != EKineticFlow::Draft)
	{
		return;
	}
	if (DraftChoices.IsValidIndex(Index))
	{
		UKineticAudioSubsystem::Play2D(this, EKineticSFX::DraftSelect);
		if (AKineticCharacter* Char = GetPlayerCharacter())
		{
			if (UUpgradeManagerComponent* Up = Char->GetUpgrades())
			{
				Up->Grant(DraftChoices[Index]);
			}
		}
	}
	DraftChoices.Reset();
	++RunArenaIndex;
	LoadRunArena();
}

void AKineticGameMode::FinishRunRecord()
{
	if (bRunRecorded)
	{
		return;
	}
	bRunRecorded = true;
	const int32 Cleared = FMath::Max(0, RunArenaIndex);
	if (Cleared > 0)
	{
		UKineticGameInstance* GI = bAutomation ? nullptr : GetGameInstance<UKineticGameInstance>();
		if (GI)
		{
			GI->RecordRun(RunScore, Cleared, RunTime);
		}
	}
}

void AKineticGameMode::ReturnToMainMenu()
{
	StopTraining();
	FinishRunRecord();
	PersistStats();
	RunArenaIndex = -1;
	EnterFlow(EKineticFlow::MainMenu);
}

void AKineticGameMode::QuitGame()
{
	FinishRunRecord();
	UKismetSystemLibrary::QuitGame(this, GetKineticPC(), EQuitPreference::Quit, false);
}

// ---------------------------------------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------------------------------------
void AKineticGameMode::UpdateMenuCamera(float RealDelta)
{
	if (!IsValid(MenuCamera) || !IsValid(Arena))
	{
		return;
	}
	MenuOrbit += RealDelta * 5.f;
	const FVector Center = Arena->GetArenaCenter();
	const float Radius = Arena->GetArenaRadius() * 1.05f + 1500.f;
	const float Rad = FMath::DegreesToRadians(MenuOrbit);
	const FVector Loc = Center + FVector(FMath::Cos(Rad) * Radius, FMath::Sin(Rad) * Radius, 1400.f + FMath::Sin(Rad * 0.5f) * 300.f);
	MenuCamera->SetActorLocation(Loc);
	MenuCamera->SetActorRotation((Center + FVector(0.f, 0.f, 200.f) - Loc).Rotation());
}

void AKineticGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Real = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);
	FlowTime += Real;

	if (Flow == EKineticFlow::Playing)
	{
		PlayTimeUnsaved += Real;
	}
	if (TrainingExitTimer > 0.f)
	{
		TrainingExitTimer -= Real;
		if (TrainingExitTimer <= 0.f)
		{
			ReturnToMainMenu();
		}
	}
	if (Flow == EKineticFlow::MainMenu)
	{
		UpdateMenuCamera(Real);
	}
	if (Flow == EKineticFlow::Dying)
	{
		DyingTimer -= Real;
		if (DyingTimer <= 0.f)
		{
			if (Training)
			{
				Training->RestartStage();
			}
			else if (IsValid(Arena))
			{
				Arena->ResetArena();
			}
			EnterFlow(EKineticFlow::Playing);
		}
	}
	if (bAutomation)
	{
		HandleAutomation(Real);
	}
}

/** Captures the whole game window including Slate menus (FScreenshotRequest skips them). */
static void KineticShotUI(UWorld* World, const FString& Name)
{
	if (!World || !GEngine || !GEngine->GameViewport || !FSlateApplication::IsInitialized())
	{
		return;
	}
	TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
	if (!Window.IsValid())
	{
		return;
	}
	TArray<FColor> Pixels;
	FIntVector Size;
	if (!FSlateApplication::Get().TakeScreenshot(Window.ToSharedRef(), Pixels, Size) || Pixels.Num() == 0)
	{
		UE_LOG(LogKinetic, Warning, TEXT("AutoShotUI failed: %s"), *Name);
		return;
	}
	for (FColor& C : Pixels)
	{
		C.A = 255;
	}
	TArray64<uint8> Png;
	FImageUtils::PNGCompressImageArray(Size.X, Size.Y, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Png);
	const FString Path = FPaths::ProjectSavedDir() / TEXT("Screenshots/UI") / (Name + TEXT(".png"));
	FFileHelper::SaveArrayToFile(Png, *Path);
	UE_LOG(LogKinetic, Log, TEXT("AutoShotUI: %s (%dx%d)"), *Name, Size.X, Size.Y);
}

void AKineticGameMode::HandleAutomation(float RealDelta)
{
	if (bProbe)
	{
		HandleProbe(RealDelta);
		return;
	}
	AutomationTime += RealDelta;
	if (Flow == EKineticFlow::Playing && AutomationTime > 6.f)
	{
		const float Raw = static_cast<float>(FApp::GetDeltaTime());
		++PerfFrames;
		PerfTime += Raw;
		PerfWorst = FMath::Max(PerfWorst, Raw);
	}
	if (AutomationStep >= 11)
	{
		if (AKineticCharacter* Inv = GetPlayerCharacter())
		{
			Inv->GrantInvulnerability(0.5f); // keep the scripted capture path deterministic
		}
	}
	auto Shot = [](const FString& Name)
	{
		FScreenshotRequest::RequestScreenshot(Name, true, false);
		UE_LOG(LogKinetic, Log, TEXT("AutoShot: %s"), *Name);
	};
	// Step schedule (real seconds since start). Arenas are captured from their spawn point.
	const float StepTimes[] = { 4.f, 5.f, 8.f, 9.f, 9.08f, 9.3f, 9.36f, 9.75f, 9.8f, 9.9f, 9.95f, 10.7f, 11.f, 12.f, 13.f, 14.f, 15.f, 16.f, 17.f };
	const int32 NumFixed = UE_ARRAY_COUNT(StepTimes);
	if (AutomationStep < NumFixed)
	{
		if (AutomationTime < StepTimes[AutomationStep])
		{
			return;
		}
		AKineticCharacter* AC = GetPlayerCharacter();
		switch (AutomationStep)
		{
		case 0:
			Shot(TEXT("KS_00_menu"));
			bArenaSelectOpen = true;
			if (UKineticAudioSubsystem* Audio = UKineticAudioSubsystem::Get(this))
			{
				UE_LOG(LogKinetic, Log, TEXT("AutoTest: audio subsystem ok, %d/%d sounds imported"), Audio->CountAvailable(), Audio->CountTotalAssets());
			}
			break;
		case 1:
			KineticShotUI(GetWorld(), TEXT("KS_UI_arena_select"));
			bArenaSelectOpen = false;
			if (Flow == EKineticFlow::MainMenu) { StartNewRun(); }
			break;
		case 2: Shot(TEXT("KS_01_arena01")); break;
		case 3: if (AC) { AC->InputSlash(); } break;
		case 4: Shot(TEXT("KS_02_slash")); break;
		case 5:
			if (AC && AC->GetController())
			{
				FRotator R = AC->GetController()->GetControlRotation();
				R.Pitch = -28.f;
				AC->GetController()->SetControlRotation(R);
				AC->InputThrowKatana();
				UE_LOG(LogKinetic, Log, TEXT("AutoTest: thrown, inHand=%d"), AC->IsKatanaInHand() ? 1 : 0);
			}
			break;
		case 6: Shot(TEXT("KS_02d_throw")); break;
		case 7:
			Shot(TEXT("KS_02e_stuck"));
			if (AC)
			{
				const AThrownKatanaActor* K = AC->GetThrownKatana();
				UE_LOG(LogKinetic, Log, TEXT("AutoTest: stuck=%d"), (K && K->IsStuck()) ? 1 : 0);
			}
			break;
		case 8:
			if (AC)
			{
				const FVector Before = AC->GetActorLocation();
				AC->InputBlink();
				UE_LOG(LogKinetic, Log, TEXT("AutoTest: blink moved %.0f cm, inHand=%d, charges=%d"), FVector::Dist(Before, AC->GetActorLocation()), AC->IsKatanaInHand() ? 1 : 0, AC->GetBlinkCharges());
			}
			break;
		case 9:
			if (AC)
			{
				// Visual check of the style feed / flow meter (automation only).
				AC->PushStyleTag(TEXT("AIR SLASH"), FLinearColor(0.2f, 0.95f, 1.f, 1.f), 150);
				AC->PushStyleTag(TEXT("BLINK STRIKE"), FLinearColor(0.2f, 0.95f, 1.f, 1.f), 300);
				UE_LOG(LogKinetic, Log, TEXT("AutoTest: flow level=%d"), AC->GetFlowLevel());
			}
			Shot(TEXT("KS_02f_blink"));
			break;
		case 10:
			{
				const FKineticGhostTrack Rec = IsValid(Arena) ? Arena->GetRecording() : FKineticGhostTrack();
				if (AC) { AC->InputThrowKatana(); }
				RequestReset();
				if (IsValid(Arena) && Rec.Positions.Num() > 1)
				{
					Arena->SetGhostOverride(Rec);
					Arena->DebugStartTimer();
				}
				UE_LOG(LogKinetic, Log, TEXT("AutoTest: ghost samples recorded=%d over %.2fs"), Rec.Positions.Num(), Rec.Time);
			}
			if (AC)
			{
				UE_LOG(LogKinetic, Log, TEXT("AutoTest: after reset inHand=%d thrown=%d"), AC->IsKatanaInHand() ? 1 : 0, AC->GetThrownKatana() ? 1 : 0);
			}
			break;
		case 11: Shot(TEXT("KS_02g_ghost")); break;
		case 12: OnPortalEntered(); break;
		case 13: Shot(TEXT("KS_02b_draft")); break;
		case 14: SelectUpgrade(0); break;
		case 15: UE_LOG(LogKinetic, Log, TEXT("AutoTest: flow before pause = %d"), static_cast<int32>(Flow)); TogglePause(); UE_LOG(LogKinetic, Log, TEXT("AutoTest: flow after pause = %d"), static_cast<int32>(Flow)); break;
		case 16: Shot(TEXT("KS_02c_pause")); KineticShotUI(GetWorld(), TEXT("KS_UI_pause")); UE_LOG(LogKinetic, Log, TEXT("AutoTest: flow at pause shot = %d"), static_cast<int32>(Flow)); break;
		case 17: TogglePause(); break;
		case 18: break;
		}
		++AutomationStep;
		return;
	}
	// Remaining arenas: load, capture, then exercise the environment (barrel chain / laser switch).
	static const float SubOffsets[] = { 0.f, 1.25f, 2.5f, 3.0f, 3.75f };
	constexpr int32 SubSteps = UE_ARRAY_COUNT(SubOffsets);
	constexpr float ArenaPeriod = 4.25f;
	const int32 ArenaStep = AutomationStep - NumFixed;
	const int32 ArenaIdx = 1 + ArenaStep / SubSteps;
	const int32 Sub = ArenaStep % SubSteps;
	if (!IsValid(Arena) || ArenaIdx >= Arena->GetNumLayouts())
	{
		if (!IsValid(Arena))
		{
			FPlatformMisc::RequestExit(false);
			return;
		}
		// Boss sequence on the last (boss) arena, then quit.
		static const float BossOffsets[] = { 0.f, 0.5f, 1.3f, 2.6f, 5.0f, 5.4f, 5.8f, 6.3f, 6.9f, 7.5f, 9.6f, 10.2f, 10.8f, 11.3f, 11.7f };
		const int32 BossStep = AutomationStep - NumFixed - (Arena->GetNumLayouts() - 1) * SubSteps;
		const float BossBase = StepTimes[NumFixed - 1] + (Arena->GetNumLayouts() - 1) * ArenaPeriod;
		if (BossStep >= static_cast<int32>(UE_ARRAY_COUNT(BossOffsets)))
		{
			// Training sequence after the boss, then quit.
			static const float TrainOffsets[] = { 12.0f, 13.6f, 14.0f, 14.6f, 15.6f, 16.0f, 17.0f, 18.6f, 19.4f, 19.8f, 20.8f, 21.6f, 22.2f, 23.2f, 23.8f, 24.6f, 28.8f, 29.4f, 31.0f, 31.15f, 31.6f, 32.4f, 33.0f, 34.2f, 35.0f, 35.5f, 36.0f, 36.5f, 37.0f, 37.3f, 37.9f, 38.3f, 38.7f, 39.1f, 39.5f, 39.9f, 40.3f, 40.7f };
			constexpr int32 NumTrain = UE_ARRAY_COUNT(TrainOffsets);
			if (AutoTrainingStep < NumTrain)
			{
				if (AutomationTime >= BossBase + TrainOffsets[AutoTrainingStep])
				{
					AutomationTrainingStep(AutoTrainingStep);
					++AutoTrainingStep;
				}
				return;
			}
			if (AutomationTime > BossBase + 41.2f)
			{
				LogPerf();
				FPlatformMisc::RequestExit(false);
			}
			return;
		}
		if (AutomationTime >= BossBase + BossOffsets[BossStep])
		{
			AutomationBossStep(BossStep);
			++AutomationStep;
		}
		return;
	}
	const float Base = StepTimes[NumFixed - 1] + (ArenaIdx - 1) * ArenaPeriod + SubOffsets[Sub];
	if (AutomationTime < Base)
	{
		return;
	}
	AutomationEnvironmentStep(ArenaIdx, Sub);
	++AutomationStep;
}

void AKineticGameMode::AutomationEnvironmentStep(int32 ArenaIdx, int32 Sub)
{
	UWorld* World = GetWorld();
	AKineticCharacter* AC = GetPlayerCharacter();
	if (!World)
	{
		return;
	}
	TArray<AEnergyBarrelActor*> Barrels;
	TArray<AEnergySwitchActor*> Switches;
	TArray<ALaserGateActor*> Gates;
	int32 Anchors = 0;
	for (TActorIterator<AEnergyBarrelActor> It(World); It; ++It) { Barrels.Add(*It); }
	for (TActorIterator<AEnergySwitchActor> It(World); It; ++It) { Switches.Add(*It); }
	for (TActorIterator<ALaserGateActor> It(World); It; ++It) { Gates.Add(*It); }
	for (TActorIterator<ABlinkAnchorActor> It(World); It; ++It) { ++Anchors; }
	const bool bGateFocus = Gates.Num() > 0 && (ArenaIdx % 2 == 1 || Barrels.Num() == 0);

	auto Focus = [&](const FVector& Target)
	{
		if (!AC || !Arena || !Arena->GetLayout())
		{
			return;
		}
		FVector Away = (Arena->GetLayout()->PlayerSpawn - Target).GetSafeNormal2D();
		if (Away.IsNearlyZero())
		{
			Away = FVector(-1.f, 0.f, 0.f);
		}
		const FVector Eye = Target + Away * 650.f + FVector(0.f, 0.f, 260.f);
		AC->TeleportTo(Eye, AC->GetActorRotation(), false, true);
		if (AController* C = AC->GetController())
		{
			C->SetControlRotation((Target + FVector(0.f, 0.f, 80.f) - AC->GetViewLocation()).Rotation());
		}
	};

	switch (Sub)
	{
	case 0:
		bAutoEnvRan = false;
		RunArenaIndex = ArenaIdx;
		LoadRunArena();
		break;
	case 1:
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("KS_%02d_arena%02d"), ArenaIdx + 2, ArenaIdx + 1), true, false);
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: arena %d env barrels=%d gates=%d switches=%d anchors=%d enemies=%d"),
			ArenaIdx + 1, Barrels.Num(), Gates.Num(), Switches.Num(), Anchors, IsValid(Arena) ? Arena->GetAliveEnemies() : -1);
		break;
	case 2:
		if (bGateFocus && Gates.Num() > 0)
		{
			Focus(Gates[0]->GetMidPoint() - FVector(0.f, 0.f, 140.f));
		}
		else if (Barrels.Num() > 0)
		{
			Focus(Barrels[0]->GetActorLocation());
		}
		break;
	case 3:
		if (Gates.Num() > 0 || Barrels.Num() > 0)
		{
			AutoEnemiesBefore = IsValid(Arena) ? Arena->GetAliveEnemies() : 0;
			bAutoEnvRan = true;
			if (!bGateFocus && Barrels.Num() > 0)
			{
				for (TActorIterator<ABaseEnemy> It(World); It; ++It)
				{
					UE_LOG(LogKinetic, Log, TEXT("AutoTest:   enemy %s at %.0f cm from barrel"), *It->GetName(), FVector::Dist(It->GetAimPoint(), Barrels[0]->GetStrikePoint()));
				}
				UCardInventoryComponent* Cards = AC ? AC->GetCards() : nullptr;
				if (Cards && (ArenaIdx == 2 || ArenaIdx == 5))
				{
					// Card attacks on real targets: PRISM beam into the barrel (arena 3), VORTEX well onto it (arena 6).
					const ECardType Card = (ArenaIdx == 2) ? ECardType::Prism : ECardType::Vortex;
					Cards->Clear();
					Cards->AddCard(Card);
					const bool bUsed = Cards->UseAttack();
					UE_LOG(LogKinetic, Log, TEXT("AutoTest: card %s attack used=%d"), ShardCards::Get(Card).Name, bUsed ? 1 : 0);
				}
				else
				{
					FKineticHit Hit;
					Hit.Source = EKillSource::Katana;
					Hit.From = Barrels[0]->GetActorLocation();
					Barrels[0]->OnStruck(Hit);
				}
			}
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("KS_%02d_arena%02d_env"), ArenaIdx + 2, ArenaIdx + 1), true, false);
			for (AEnergySwitchActor* S : Switches)
			{
				FKineticHit Hit;
				KineticCombat::StrikeTargetsRadius(World, S->GetStrikePoint(), 10.f, Hit);
			}
		}
		break;
	case 4:
		if (bAutoEnvRan)
		{
			int32 BarrelsLeft = 0;
			for (AEnergyBarrelActor* B : Barrels)
			{
				BarrelsLeft += (IsValid(B) && !B->IsHidden()) ? 1 : 0;
			}
			int32 GatesActive = 0;
			for (ALaserGateActor* G : Gates)
			{
				GatesActive += (IsValid(G) && G->IsActive()) ? 1 : 0;
			}
			UE_LOG(LogKinetic, Log, TEXT("AutoTest: arena %d env result: enemies %d -> %d, barrels left %d/%d, gates active %d/%d, player alive=%d"),
				ArenaIdx + 1, AutoEnemiesBefore, IsValid(Arena) ? Arena->GetAliveEnemies() : -1, BarrelsLeft, Barrels.Num(), GatesActive, Gates.Num(), AC && AC->IsAlive() ? 1 : 0);
		}
		break;
	default:
		break;
	}
}

FName AKineticGameMode::GetArenaMusicTrack() const
{
	const FArenaLayout* Layout = IsValid(Arena) ? Arena->GetLayout() : nullptr;
	return (Layout && Layout->bBoss) ? FName(TEXT("Boss")) : FName(TEXT("Arena"));
}

void AKineticGameMode::AutomationTrainingStep(int32 Step)
{
	auto Shot = [](const FString& Name)
	{
		FScreenshotRequest::RequestScreenshot(Name, true, false);
		UE_LOG(LogKinetic, Log, TEXT("AutoShot: %s"), *Name);
	};
	AKineticCharacter* AC = GetPlayerCharacter();
	auto Place = [AC](const FVector& Loc, float Yaw, float Pitch)
	{
		if (!AC)
		{
			return;
		}
		AC->TeleportTo(Loc, FRotator(0.f, Yaw, 0.f), false, true);
		if (AController* C = AC->GetController())
		{
			C->SetControlRotation(FRotator(Pitch, Yaw, 0.f));
		}
	};
	auto Log = [this, AC](const TCHAR* What)
	{
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: training %s -> stage=%d complete=%d player=(%.0f, %.0f, %.0f) flow=%d"), What,
			Training ? Training->GetStage() + 1 : -1, (Training && Training->IsComplete()) ? 1 : 0,
			AC ? AC->GetActorLocation().X : 0.f, AC ? AC->GetActorLocation().Y : 0.f, AC ? AC->GetActorLocation().Z : 0.f, static_cast<int32>(Flow));
	};
	using namespace KineticTraining;
	switch (Step)
	{
	case 0:
		StartTraining();
		Log(TEXT("started"));
		break;
	case 1:
		Shot(TEXT("KS_20_training_movement"));
		break;
	case 2:
		// Mid checkpoint, then a reset must come back to it (not to the arena start).
		Place(FVector((P2MinX + P2MaxX) * 0.5f, 0.f, 100.f), 0.f, 0.f);
		break;
	case 3:
		Place(FVector(P2MaxX - 100.f, 0.f, -1400.f), 0.f, 0.f); // below KillZ next frame -> death -> checkpoint
		RequestReset();
		Log(TEXT("reset after mid checkpoint"));
		break;
	case 4:
		Place(FVector(P3MinX + 300.f, 0.f, 100.f), 0.f, -4.f);
		break;
	case 5:
		Log(TEXT("reached stage-1 goal"));
		Shot(TEXT("KS_21_training_deflect"));
		break;
	case 6:
		if (Training)
		{
			Training->DebugKillStageEnemies(EKillSource::Katana); // wrong way: must come back
		}
		Log(TEXT("sentinel cut (not deflected)"));
		break;
	case 7:
		if (Training)
		{
			Training->DebugKillStageEnemies(EKillSource::DeflectedShot);
		}
		Log(TEXT("sentinel deflect-killed"));
		break;
	case 8:
		Place(Spawn3, 0.f, 6.f);
		Shot(TEXT("KS_22_training_blink"));
		break;
	case 9:
		if (Training)
		{
			Training->DebugKillStageEnemies(EKillSource::Katana);
		}
		Place(FVector(P4MinX + 400.f, 0.f, 100.f), 0.f, 0.f);
		break;
	case 10:
		Log(TEXT("blink stage"));
		Place(Spawn4, 20.f, 14.f);
		Shot(TEXT("KS_23_training_card"));
		break;
	case 11:
		if (Training)
		{
			Training->DebugKillStageEnemies(EKillSource::Kunai);
		}
		Place(FVector(P5MinX + 200.f, 0.f, 100.f), 0.f, 0.f);
		break;
	case 12:
		Log(TEXT("card stage"));
		Place(Spawn5 + FVector(150.f, 0.f, 0.f), 0.f, 8.f);
		if (AC)
		{
			AC->ApplyLaunch(Pad5Launch);
			AC->InputSensoryPressed();
		}
		break;
	case 13:
		Shot(TEXT("KS_24_training_sensory"));
		if (AC)
		{
			UE_LOG(LogKinetic, Log, TEXT("AutoTest: training sensory active=%d"), AC->IsSensoryActive() ? 1 : 0);
			AC->InputSensoryReleased();
		}
		break;
	case 14:
		Place(Portal + FVector(-200.f, 0.f, 120.f), 0.f, 0.f);
		OnPortalEntered();
		Log(TEXT("portal"));
		break;
	case 15:
		Shot(TEXT("KS_25_training_complete"));
		break;
	case 16:
		Log(TEXT("after exit delay"));
		break;
	case 17:
		StartNewRun(Arena ? Arena->GetNumLayouts() - 1 : 0); // boss arena: death banner + threat arrows
		break;
	case 18:
		if (AC)
		{
			const FVector Fwd = AC->GetActorForwardVector();
			const FVector From = AC->GetActorLocation() - Fwd * 1400.f + FVector(0.f, 0.f, 60.f);
			AKineticProjectile::Fire(GetWorld(), From, Fwd * 500.f, EProjectileTeam::Hostile, KineticPalette::Hostile, EKillSource::DeflectedShot, nullptr);
			UE_LOG(LogKinetic, Log, TEXT("AutoTest: hostile shot fired from behind the player"));
		}
		break;
	case 19:
		Shot(TEXT("KS_26_threat_arrow"));
		break;
	case 20:
		if (AC)
		{
			AC->Kill(AC->GetActorLocation(), EKillSource::Fall, TEXT("SWEEPING LASER  (JUMP OVER IT)"));
			UE_LOG(LogKinetic, Log, TEXT("AutoTest: death cause='%s' flow=%d"), *AC->GetDeathCause(), static_cast<int32>(Flow));
		}
		Shot(TEXT("KS_27_death_banner"));
		break;
	case 21:
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: after death freeze flow=%d alive=%d"), static_cast<int32>(Flow), (AC && AC->IsAlive()) ? 1 : 0);
		break;
	case 22:
		StartNewRun(0); // Arena 01: Rusher across the gap, Kunai in the left hand, Sentinel after a blink
		break;
	case 23:
		if (AC)
		{
			if (UCardInventoryComponent* Cards = AC->GetCards())
			{
				Cards->Clear();
				Cards->AddCard(ECardType::Kunai);
			}
			Place(AC->GetActorLocation(), 0.f, -4.f);
		}
		if (Arena)
		{
			Arena->DebugStartTimer(); // wake the enemies (normally the first move does)
			if (AC)
			{
				AC->GrantInvulnerability(6.f); // the far Sentinels may fire while the Rusher is sampled
			}
		}
		AutoRusherYawTravel = 0.f;
		AutoRusherLastYaw = TNumericLimits<float>::Max();
		Shot(TEXT("KS_28_left_hand_kunai"));
		break;
	case 24:
	case 25:
	case 26:
	case 27:
		for (TActorIterator<ARusherEnemy> It(GetWorld()); It; ++It)
		{
			if (It->GetActorLocation().X > 1000.f && It->GetActorLocation().X < 2000.f)
			{
				const float Yaw = It->GetActorRotation().Yaw;
				if (AutoRusherLastYaw < TNumericLimits<float>::Max())
				{
					AutoRusherYawTravel += FMath::Abs(FRotator::NormalizeAxis(Yaw - AutoRusherLastYaw));
				}
				AutoRusherLastYaw = Yaw;
				UE_LOG(LogKinetic, Log, TEXT("AutoTest: rusher across gap at %s yaw=%.0f telegraph=%d yawTravel=%.0f"), *It->GetActorLocation().ToCompactString(), Yaw, It->IsTelegraphing() ? 1 : 0, AutoRusherYawTravel);
			}
		}
		if (Step == 27)
		{
			Shot(TEXT("KS_29_rusher_ledge"));
		}
		break;
	case 28:
		// Simulated Blink-Strike arrival in front of the first Sentinel in the arena.
		for (TActorIterator<ASentinelEnemy> It(GetWorld()); It; ++It)
		{
			const FVector SLoc = It->GetActorLocation();
			Place(SLoc + FVector(-480.f, -220.f, 40.f), 25.f, 0.f);
			break;
		}
		if (AC)
		{
			AC->DebugMarkBlink();
		}
		break;
	case 29:
	case 30:
		for (TActorIterator<ASentinelEnemy> It(GetWorld()); It; ++It)
		{
			if (AC && FVector::Dist(It->GetActorLocation(), AC->GetActorLocation()) < 850.f)
			{
				UE_LOG(LogKinetic, Log, TEXT("AutoTest: sentinel %.1fs after blink: aiming=%d player alive=%d"), Step == 29 ? 0.3f : 0.9f, It->IsTelegraphing() ? 1 : 0, AC->IsAlive() ? 1 : 0);
				break;
			}
		}
		break;
	case 31:
	case 32:
	case 33:
	case 34:
	case 35:
	case 36:
		// Left-hand ability object for every Soul Card (looking slightly down-left so the hand is framed).
		if (AC)
		{
			static const ECardType Order[] = { ECardType::Kunai, ECardType::Scatter, ECardType::Surge, ECardType::Tether, ECardType::Prism, ECardType::Vortex };
			const ECardType Type = Order[Step - 31];
			if (UCardInventoryComponent* Cards = AC->GetCards())
			{
				Cards->Clear();
				Cards->AddCard(Type);
			}
			Place(FVector(-350.f, 0.f, 100.f), 0.f, -6.f);
			AC->GrantInvulnerability(2.f);
			Shot(FString::Printf(TEXT("KS_3%d_ability_%d"), Step - 31, static_cast<int32>(Type)));
		}
		break;
	case 37:
		break;
	}
}

void AKineticGameMode::AutomationBossStep(int32 Step)
{
	UWorld* World = GetWorld();
	AKineticCharacter* AC = GetPlayerCharacter();
	AArchitectBossEnemy* Boss = nullptr;
	for (TActorIterator<AArchitectBossEnemy> It(World); It; ++It)
	{
		Boss = *It;
	}
	if (Step == 13)
	{
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: boss dead=%d alive enemies=%d portal open=%d"), IsValid(Boss) && !Boss->IsDead() ? 0 : 1, Arena ? Arena->GetAliveEnemies() : -1, (Arena && Arena->IsPortalOpen()) ? 1 : 0);
		FScreenshotRequest::RequestScreenshot(TEXT("KS_12_boss_dead"), true, false);
		return;
	}
	if (Step == 14)
	{
		if (IsValid(Arena) && Arena->IsPortalOpen())
		{
			OnPortalEntered(); // records stats + achievements into the throwaway automation save
			if (UKineticSaveGame* Stats = GetStatsSave())
			{
				UE_LOG(LogKinetic, Log, TEXT("AutoTest: achievements=%d/%d bits=0x%03x kills=%d bossBest=%.2f"), KineticAchievements::CountUnlocked(this), KineticAchievements::Num, Stats->AchievementBits, Stats->TotalKills, Stats->BossBestTime);
			}
		}
		return;
	}
	if (!World || !IsValid(Boss) || !AC)
	{
		UE_LOG(LogKinetic, Warning, TEXT("AutoTest: boss step %d skipped (boss=%d)"), Step, IsValid(Boss) ? 1 : 0);
		return;
	}
	auto Look = [&](const FVector& Eye)
	{
		AC->TeleportTo(Eye, AC->GetActorRotation(), false, true);
		if (AController* C = AC->GetController())
		{
			C->SetControlRotation((Boss->GetAimPoint() - FVector(0.f, 0.f, 250.f) - AC->GetViewLocation()).Rotation());
		}
	};
	auto HitUntilPhase = [&](int32 Target)
	{
		for (int32 i = 0; i < 10 && !Boss->IsDead() && Boss->GetPhase() < Target; ++i)
		{
			Boss->DebugDamage();
		}
	};
	switch (Step)
	{
	case 0:
		if (Arena)
		{
			Arena->DebugStartTimer();
		}
		Look(Boss->GetActorLocation() + FVector(-1500.f, -300.f, -KineticTuning::BossCoreHeight + 120.f));
		FScreenshotRequest::RequestScreenshot(TEXT("KS_09_boss_p1"), true, false);
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: boss phase=%d plates=%d exposed=%d"), Boss->GetPhase(), Boss->GetPlatesAlive(), Boss->IsCoreExposed() ? 1 : 0);
		if (UUpgradeManagerComponent* Up = AC->GetUpgrades())
		{
			for (int32 i = 0; i < Upgrades::Num; ++i)
			{
				Up->Grant(static_cast<uint8>(i));
			}
			UE_LOG(LogKinetic, Log, TEXT("AutoTest: upgrades owned=%d/%d blinkCharges=%d throwSpeed=%.2f recallWidth=%.2f flowWindow=%.1f sensoryMax=%.0f barrelRadius=%.2f afterburner=%d"),
				Up->GetOwned().Num(), Upgrades::Num, AC->MaxBlinkCharges, AC->ThrowSpeedMultiplier, AC->RecallWidthMultiplier, AC->GetFlowWindow(), AC->GetSensoryMax(), AEnergyBarrelActor::RadiusMultiplier, AC->bAfterburner ? 1 : 0);
		}
		break;
	case 1:
		// Real deflect path: hostile shots reflected into the boss with homing crack the armour.
		for (int32 i = 0; i < KineticTuning::BossArmorPlates; ++i)
		{
			const FVector Dir = FRotator(0.f, 90.f * i, 0.f).Vector();
			const FVector Start = Boss->GetAimPoint() + Dir * 700.f;
			if (AKineticProjectile* P = AKineticProjectile::Fire(World, Start, Dir * 1500.f, EProjectileTeam::Hostile, KineticPalette::Architect, EKillSource::DeflectedShot, Boss))
			{
				P->Deflect(-Dir, 1.f, Boss);
			}
		}
		break;
	case 2:
		// Real phase 1 path: once the armour is down, a thrown katana at the exposed core counts.
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: boss after deflects plates=%d exposed=%d"), Boss->GetPlatesAlive(), Boss->IsCoreExposed() ? 1 : 0);
		AutoBossHitsBefore = Boss->GetSegmentHealth(0);
		AC->TeleportTo(Boss->GetActorLocation() + FVector(-900.f, 0.f, -KineticTuning::BossCoreHeight + 100.f), AC->GetActorRotation(), false, true);
		if (AController* C = AC->GetController())
		{
			C->SetControlRotation((Boss->GetAimPoint() - AC->GetViewLocation()).Rotation());
		}
		AC->InputThrowKatana();
		break;
	case 3:
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: boss real throw hit core: seg0 %.2f -> %.2f"), AutoBossHitsBefore, Boss->GetSegmentHealth(0));
		if (!AC->IsKatanaInHand())
		{
			AC->InputThrowKatana(); // recall
		}
		HitUntilPhase(2);
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: boss phase=%d seg0=%.2f"), Boss->GetPhase(), Boss->GetSegmentHealth(0));
		break;
	case 4:
		if (AController* C = AC->GetController())
		{
			// Look down at the boss base so the phase 2 floor laser is in frame.
			const FVector Base = Boss->GetActorLocation() - FVector(0.f, 0.f, KineticTuning::BossCoreHeight - KineticTuning::BossLaserHeight);
			C->SetControlRotation((Base - AC->GetViewLocation()).Rotation());
		}
		FScreenshotRequest::RequestScreenshot(TEXT("KS_10_boss_p2"), true, false);
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: boss phase 2 alive enemies=%d"), Arena ? Arena->GetAliveEnemies() : -1);
		break;
	case 5:
	{
		// Real phase 2 crystal throw from the floor, with the boss core right behind the crystal (the old miss case).
		ABlinkAnchorActor* Target = nullptr;
		float BestX = TNumericLimits<float>::Max();
		for (TActorIterator<ABlinkAnchorActor> It(World); It; ++It)
		{
			if (It->GetActorLocation().X < BestX)
			{
				BestX = It->GetActorLocation().X;
				Target = *It;
			}
		}
		AutoAnchor = Target;
		if (!AC->IsKatanaInHand())
		{
			AC->InputThrowKatana(); // recall
		}
		AC->TeleportTo(FVector(Boss->GetActorLocation().X - 1400.f, Boss->GetActorLocation().Y + 60.f, Boss->GetActorLocation().Z - KineticTuning::BossCoreHeight + 100.f), AC->GetActorRotation(), false, true);
		break;
	}
	case 6:
		if (ABlinkAnchorActor* Target = AutoAnchor.Get())
		{
			if (AController* C = AC->GetController())
			{
				C->SetControlRotation((Target->GetActorLocation() - AC->GetViewLocation()).Rotation());
			}
			UE_LOG(LogKinetic, Log, TEXT("AutoTest: crystal aim highlighted=%d katana in hand=%d"), Target->IsAimHighlighted() ? 1 : 0, AC->IsKatanaInHand() ? 1 : 0);
			FScreenshotRequest::RequestScreenshot(TEXT("KS_10b_crystal_aim"), true, false);
			AC->InputThrowKatana();
		}
		break;
	case 7:
		if (ABlinkAnchorActor* Target = AutoAnchor.Get())
		{
			UE_LOG(LogKinetic, Log, TEXT("AutoTest: crystal throw stuck=%d (boss core behind the crystal)"), Target->HasKatana() ? 1 : 0);
		}
		AC->InputBlink();
		break;
	case 8:
		AutoBossHitsBefore = Boss->GetSegmentHealth(1);
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: after blink player at %s, %.0f cm from core"), *AC->GetActorLocation().ToCompactString(), FVector::Dist(AC->GetActorLocation(), Boss->GetAimPoint()));
		if (FVector::Dist(AC->GetActorLocation(), Boss->GetAimPoint()) > 380.f)
		{
			AC->TeleportTo(Boss->GetAimPoint() + FVector(-230.f, 0.f, -120.f), AC->GetActorRotation(), false, true);
		}
		if (AController* C = AC->GetController())
		{
			C->SetControlRotation((Boss->GetAimPoint() - AC->GetViewLocation()).Rotation());
		}
		AC->InputSlash();
		break;
	case 9:
	{
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: boss real anchor slash hit core: seg1 %.2f -> %.2f"), AutoBossHitsBefore, Boss->GetSegmentHealth(1));
		HitUntilPhase(3);
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: boss phase=%d seg1=%.2f"), Boss->GetPhase(), Boss->GetSegmentHealth(1));
		break;
	}
	case 10:
	{
		if (UKineticGameInstance* GI = GetGameInstance<UKineticGameInstance>())
		{
			if (UKineticSaveGame* Save = GI->GetSave())
			{
				Save->bShowFPS = true; // settings toggle check (throwaway automation save)
			}
		}
		// Stand on a cover block (SAFE) and look across the hot floor.
		const FVector Floor(Boss->GetActorLocation().X, Boss->GetActorLocation().Y, Boss->GetActorLocation().Z - KineticTuning::BossCoreHeight);
		AC->TeleportTo(Floor + KineticTuning::BossCoverOffsetXY(0) + FVector(0.f, 0.f, KineticTuning::BossCoverHeight + 100.f), AC->GetActorRotation(), false, true);
		if (AController* C = AC->GetController())
		{
			C->SetControlRotation((Floor + FVector(-200.f, -200.f, 0.f) - AC->GetViewLocation()).Rotation() + FRotator(12.f, 0.f, 0.f));
		}
		break;
	}
	case 11:
	{
		const FVector P = AC->GetActorLocation();
		UE_LOG(LogKinetic, Log, TEXT("AutoTest: phase 3 on cover alive=%d feetZ=%.0f safeAlpha=%.2f"), AC->IsAlive() ? 1 : 0, P.Z - 88.f - (Boss->GetActorLocation().Z - KineticTuning::BossCoreHeight), Boss->GetSafeMarkerAlpha());
		FScreenshotRequest::RequestScreenshot(TEXT("KS_11_boss_p3"), true, false);
		break;
	}
	case 12:
		HitUntilPhase(4);
		break;
	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------------------
// Stats + achievements
// ---------------------------------------------------------------------------------------------------------
UKineticSaveGame* AKineticGameMode::GetStatsSave()
{
	if (bAutomation)
	{
		if (!AutomationSave)
		{
			AutomationSave = NewObject<UKineticSaveGame>(this);
		}
		return AutomationSave;
	}
	UKineticGameInstance* GI = GetGameInstance<UKineticGameInstance>();
	return GI ? GI->GetSave() : nullptr;
}

void AKineticGameMode::PersistStats()
{
	UKineticSaveGame* Stats = GetStatsSave();
	if (!Stats)
	{
		return;
	}
	Stats->TotalPlayTime += PlayTimeUnsaved;
	PlayTimeUnsaved = 0.f;
	if (!bAutomation)
	{
		if (UKineticGameInstance* GI = GetGameInstance<UKineticGameInstance>())
		{
			GI->Persist();
		}
	}
}

void AKineticGameMode::NotifyKill(EKillSource Source)
{
	UKineticSaveGame* Stats = GetStatsSave();
	if (!Stats || Flow != EKineticFlow::Playing)
	{
		return;
	}
	++Stats->TotalKills;
	KineticAchievements::Unlock(this, EKineticAchievement::FirstBlood);
	if (Stats->TotalKills >= 500)
	{
		KineticAchievements::Unlock(this, EKineticAchievement::ShardHunter);
	}
}

void AKineticGameMode::NotifyPerfectDeflect()
{
	UKineticSaveGame* Stats = GetStatsSave();
	if (!Stats || Flow != EKineticFlow::Playing)
	{
		return;
	}
	++Stats->TotalPerfectDeflects;
	++RunPerfectDeflects;
	if (RunPerfectDeflects >= 5)
	{
		KineticAchievements::Unlock(this, EKineticAchievement::MirrorMaster);
	}
}

void AKineticGameMode::LogPerf() const
{
	const UKineticGameInstance* GI = GetGameInstance<UKineticGameInstance>();
	const int32 Gfx = GI ? GI->GetActiveGraphicsQuality() : -1;
	UE_LOG(LogKinetic, Log, TEXT("AutoTest: perf preset=%s frames=%d avg fps=%.1f worst frame=%.1f ms"),
		UKineticGameInstance::GraphicsQualityName(Gfx), PerfFrames, PerfTime > 0.f ? PerfFrames / PerfTime : 0.f, PerfWorst * 1000.f);
}

void AKineticGameMode::HandleProbe(float RealDelta)
{
	constexpr float ProbeSeconds = 10.f;
	AutomationTime += RealDelta;
	if (AutomationTime < 2.f || !IsValid(Arena))
	{
		return;
	}
	auto StartProbe = [this](int32 Index)
	{
		ProbeArena = Index;
		ProbeTimer = 0.f;
		StartNewRun(Index);
		ProbeDeaths = Deaths;
		if (IsValid(Arena))
		{
			Arena->DebugStartTimer(); // as if the player just moved
		}
	};
	if (ProbeArena < 0)
	{
		StartProbe(0);
		return;
	}
	ProbeTimer += RealDelta;
	const FArenaLayout* L = Arena->GetLayout();
	const bool bDied = Deaths > ProbeDeaths;
	if (bDied || ProbeTimer >= ProbeSeconds)
	{
		UE_LOG(LogKinetic, Log, TEXT("Probe: arena %d %-14s idle after first move -> %s after %.2fs"), ProbeArena + 1, L ? *L->Name : TEXT("?"),
			bDied ? TEXT("DIED") : TEXT("alive"), ProbeTimer);
		if (ProbeArena + 1 >= Arena->GetNumLayouts())
		{
			FPlatformMisc::RequestExit(false);
			return;
		}
		StartProbe(ProbeArena + 1);
	}
}
