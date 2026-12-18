// Kinetic Shard - run flow: main menu -> arena -> portal -> medal + draft -> next arena (endless loop),
// instant resets, pause, save integration. Everything is bound from C++ (no Blueprints).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/ArenaTypes.h"
#include "KineticGameMode.generated.h"

class AArenaManager;
class AKineticCharacter;
class AKineticPlayerController;
class ACameraActor;

UENUM()
enum class EKineticFlow : uint8
{
	MainMenu,
	Playing,
	Dying,
	Draft,
	Paused
};

/** Result of the last cleared arena (shown on the draft screen). */
struct FArenaResult
{
	int32 RunArenaNumber = 0;
	int32 LayoutIndex = 0;
	int32 Loop = 0;
	FString Name;
	float Time = 0.f;
	float BestTime = -1.f;
	bool bNewBest = false;
	EMedal Medal = EMedal::None;
	float AceTime = 0.f;
	float GoldTime = 0.f;
	float SilverTime = 0.f;
	int32 ScoreGained = 0;
};

UCLASS()
class KINETICSHARD_API AKineticGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AKineticGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// --- Flow ---------------------------------------------------------------------------------------------
	/** Starts a run; StartArena > 0 jumps straight to that arena (Arena Select). */
	void StartNewRun(int32 StartArena = 0);
	/** ARENA 00 // TRAINING: five gated tutorial stages, checkpoint respawns, back to the menu at the end. */
	void StartTraining();
	class ATrainingDirector* GetTraining() const { return Training; }
	bool IsAutomation() const { return bAutomation; }
	/** Main-menu Arena Select / Stats panel visibility (owned here so automation can open it). */
	bool bArenaSelectOpen = false;
	/** Save used for stats + achievements: the real save, or a throwaway one during automation. */
	class UKineticSaveGame* GetStatsSave();
	void NotifyKill(EKillSource Source);
	void NotifyPerfectDeflect();
	int32 GetRunPerfectDeflects() const { return RunPerfectDeflects; }
	int32 GetRunStartArena() const { return RunStartArena; }
	void ReturnToMainMenu();
	void QuitGame();
	void RequestReset();
	void TogglePause();
	void OnPlayerDied();
	void OnPortalEntered();
	/** Draft pick (0..2). */
	void SelectUpgrade(int32 Index);

	// --- Queries (HUD) ------------------------------------------------------------------------------------
	EKineticFlow GetFlow() const { return Flow; }
	AArenaManager* GetArena() const { return Arena; }
	int32 GetRunArenaNumber() const { return Training ? 0 : RunArenaIndex + 1; }
	float GetRunTime() const { return RunTime; }
	int32 GetRunScore() const { return RunScore; }
	void AddStylePoints(int32 Points) { if (Flow == EKineticFlow::Playing) { RunScore += Points; AttemptStylePoints += Points; } }
	int32 GetAttemptStylePoints() const { return AttemptStylePoints; }
	int32 GetDeaths() const { return Deaths; }
	const FArenaResult& GetLastResult() const { return LastResult; }
	const TArray<uint8>& GetDraftChoices() const { return DraftChoices; }
	float GetFlowTime() const { return FlowTime; }
	bool HasRunInProgress() const { return RunArenaIndex >= 0 && Flow != EKineticFlow::MainMenu; }

protected:
	void EnterFlow(EKineticFlow NewFlow);
	void LoadRunArena();
	void UpdateMenuCamera(float RealDelta);
	void FinishRunRecord();
	AKineticCharacter* GetPlayerCharacter() const;
	FName GetArenaMusicTrack() const;
	AKineticPlayerController* GetKineticPC() const;
	void HandleAutomation(float RealDelta);
	void AutomationEnvironmentStep(int32 ArenaIdx, int32 Sub);
	void AutomationBossStep(int32 Step);
	void AutomationTrainingStep(int32 Step);
	int32 AutoTrainingStep = 0;
	int32 AutoEnemiesBefore = 0;
	int32 PerfFrames = 0;
	float PerfTime = 0.f;
	float PerfWorst = 0.f;
	void LogPerf() const;
	bool bProbe = false;
	int32 ProbeArena = -1;
	int32 ProbeDeaths = 0;
	float ProbeTimer = 0.f;
	void HandleProbe(float RealDelta);
	bool bAutoEnvRan = false;
	float AutoBossHitsBefore = 0.f;
	TWeakObjectPtr<class ABlinkAnchorActor> AutoAnchor;
	float AutoRusherYawTravel = 0.f;
	float AutoRusherLastYaw = 0.f;

	UPROPERTY(Transient) TObjectPtr<AArenaManager> Arena;
	UPROPERTY(Transient) TObjectPtr<ACameraActor> MenuCamera;
	UPROPERTY(Transient) TObjectPtr<class ATrainingDirector> Training;
	float TrainingExitTimer = 0.f;
	void StopTraining();
	UPROPERTY(Transient) TObjectPtr<class UKineticSaveGame> AutomationSave;
	int32 RunStartArena = 0;
	int32 RunPerfectDeflects = 0;
	float PlayTimeUnsaved = 0.f;
	void PersistStats();

	EKineticFlow Flow = EKineticFlow::MainMenu;
	float FlowTime = 0.f;
	float DyingTimer = 0.f;
	int32 RunArenaIndex = -1;
	float RunTime = 0.f;
	int32 RunScore = 0;
	int32 AttemptStylePoints = 0;
	int32 Deaths = 0;
	FArenaResult LastResult;
	TArray<uint8> DraftChoices;
	float MenuOrbit = 0.f;
	bool bRunRecorded = true;

	// Dev automation (-KineticAutoShot): screenshots + exit for unattended verification.
	bool bAutomation = false;
	float AutomationTime = 0.f;
	int32 AutomationStep = 0;
};
