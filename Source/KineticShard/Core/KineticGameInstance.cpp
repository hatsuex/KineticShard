#include "Core/KineticGameInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Core/KineticSaveGame.h"
#include "KineticShard.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "Core/KineticTuning.h"
#include "Player/KineticCharacter.h"
#include "Player/KineticPlayerController.h"

const FString UKineticGameInstance::SlotName = TEXT("KineticShard_Save");

void UKineticGameInstance::Init()
{
	Super::Init();
	if (UKineticSaveGame* S = GetSave())
	{
		int32 Override = -1;
		// -KineticGfx=0/1/2 forces a preset for this session only (preset stress tests); the save is untouched.
		if (FParse::Value(FCommandLine::Get(), TEXT("KineticGfx="), Override))
		{
			ApplyGraphicsQuality(Override);
		}
		else
		{
			ApplyGraphicsQuality(S->GraphicsQuality);
		}
	}
}

UKineticSaveGame* UKineticGameInstance::GetSave()
{
	if (!IsValid(Save))
	{
		if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
		{
			Save = Cast<UKineticSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
		}
		if (!IsValid(Save))
		{
			Save = Cast<UKineticSaveGame>(UGameplayStatics::CreateSaveGameObject(UKineticSaveGame::StaticClass()));
		}
	}
	return Save;
}

bool UKineticGameInstance::RecordArenaResult(int32 ArenaIndex, float Seconds, EMedal Medal)
{
	UKineticSaveGame* S = GetSave();
	if (!IsValid(S))
	{
		return false;
	}
	bool bBest = false;
	const float* Existing = S->BestTimes.Find(ArenaIndex);
	if (!Existing || Seconds < *Existing)
	{
		S->BestTimes.Add(ArenaIndex, Seconds);
		bBest = true;
	}
	const uint8* ExistingMedal = S->BestMedals.Find(ArenaIndex);
	if (!ExistingMedal || static_cast<uint8>(Medal) > *ExistingMedal)
	{
		S->BestMedals.Add(ArenaIndex, static_cast<uint8>(Medal));
	}
	Persist();
	return bBest;
}

bool UKineticGameInstance::RecordRun(int32 Score, int32 ArenasCleared, float TotalTime)
{
	UKineticSaveGame* S = GetSave();
	if (!IsValid(S))
	{
		return false;
	}
	S->TotalRuns++;
	bool bBest = false;
	if (Score > S->BestRunScore)
	{
		S->BestRunScore = Score;
		S->BestRunArenas = ArenasCleared;
		S->BestRunTime = TotalTime;
		bBest = true;
	}
	Persist();
	return bBest;
}

void UKineticGameInstance::Persist()
{
	if (IsValid(Save))
	{
		UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
	}
}

float UKineticGameInstance::GetBestTime(int32 ArenaIndex) const
{
	if (IsValid(Save))
	{
		if (const float* T = Save->BestTimes.Find(ArenaIndex))
		{
			return *T;
		}
	}
	return -1.f;
}

EMedal UKineticGameInstance::GetBestMedal(int32 ArenaIndex) const
{
	if (IsValid(Save))
	{
		if (const uint8* M = Save->BestMedals.Find(ArenaIndex))
		{
			return static_cast<EMedal>(*M);
		}
	}
	return EMedal::None;
}

namespace
{
	void SetCVar(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			V->Set(Value, ECVF_SetByCode);
		}
	}
	void SetCVarF(const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			V->Set(Value, ECVF_SetByCode);
		}
	}
}

const TCHAR* UKineticGameInstance::GraphicsQualityName(int32 Level)
{
	switch (Level)
	{
	case 1: return TEXT("MEDIUM");
	case 2: return TEXT("HIGH");
	default: return TEXT("LOW");
	}
}

int32 UKineticGameInstance::GetGraphicsQuality()
{
	const UKineticSaveGame* S = GetSave();
	return S ? FMath::Clamp(S->GraphicsQuality, 0, 2) : 0;
}

void UKineticGameInstance::CycleGraphicsQuality()
{
	const int32 Next = (GetGraphicsQuality() + 1) % 3;
	if (UKineticSaveGame* S = GetSave())
	{
		S->GraphicsQuality = Next;
		Persist();
	}
	ApplyGraphicsQuality(Next);
}

void UKineticGameInstance::ApplyGraphicsQuality(int32 Level)
{
	Level = FMath::Clamp(Level, 0, 2);
	ActiveQuality = Level;
	if (GEngine)
	{
		if (UGameUserSettings* Settings = GEngine->GetGameUserSettings())
		{
			// Engine scalability groups: LOW -> 0, MEDIUM -> 1, HIGH -> 3 (epic).
			Settings->SetOverallScalabilityLevel(Level == 0 ? 0 : (Level == 1 ? 1 : 3));
			Settings->SetVSyncEnabled(false);
			Settings->ApplySettings(false);
		}
	}
	const bool bHigh = Level == 2;
	// Lumen GI/reflections and virtual shadow maps are the big costs: HIGH only.
	SetCVar(TEXT("r.DynamicGlobalIlluminationMethod"), bHigh ? 1 : 0);
	SetCVar(TEXT("r.ReflectionMethod"), bHigh ? 1 : (Level == 1 ? 2 : 0));
	SetCVar(TEXT("r.Shadow.Virtual.Enable"), bHigh ? 1 : 0);
	SetCVar(TEXT("r.DistanceFieldAO"), bHigh ? 1 : 0);
	SetCVar(TEXT("r.AntiAliasingMethod"), Level == 0 ? 1 : 4);
	SetCVarF(TEXT("r.ScreenPercentage"), Level == 0 ? 67.f : (Level == 1 ? 85.f : 100.f));
	SetCVar(TEXT("r.Shadow.CSM.MaxCascades"), Level == 0 ? 1 : (Level == 1 ? 2 : 4));
	SetCVarF(TEXT("r.Shadow.DistanceScale"), Level == 0 ? 0.5f : 1.f);
	SetCVar(TEXT("r.BloomQuality"), Level == 0 ? 2 : 5);
	SetCVar(TEXT("r.SceneColorFringeQuality"), Level == 0 ? 0 : 1);
	SetCVar(TEXT("r.Tonemapper.GrainQuantization"), Level == 0 ? 0 : 1);
	SetCVar(TEXT("r.VolumetricFog"), 0);
	UE_LOG(LogKinetic, Log, TEXT("Graphics quality: %s"), GraphicsQualityName(Level));
}

void UKineticGameInstance::ApplyUserSettings(UWorld* World)
{
	UKineticSaveGame* S = GetSave();
	if (!IsValid(S))
	{
		return;
	}
	S->SensitivityMultiplier = FMath::Clamp(S->SensitivityMultiplier, KineticTuning::SensitivityMin, KineticTuning::SensitivityMax);
	S->BaseFOV = FMath::Clamp(S->BaseFOV, KineticTuning::FOVMin, KineticTuning::FOVMax);
	S->ShakeIntensity = FMath::Clamp(S->ShakeIntensity, 0.f, 1.f);
	S->MasterVolume = FMath::Clamp(S->MasterVolume, 0.f, 1.f);
	S->SfxVolume = FMath::Clamp(S->SfxVolume, 0.f, 1.f);
	S->MusicVolume = FMath::Clamp(S->MusicVolume, 0.f, 1.f);
	if (!World)
	{
		return;
	}
	if (AKineticPlayerController* PC = Cast<AKineticPlayerController>(UGameplayStatics::GetPlayerController(World, 0)))
	{
		PC->MouseSensitivity = S->SensitivityMultiplier;
	}
	if (UKineticAudioSubsystem* Audio = GetSubsystem<UKineticAudioSubsystem>())
	{
		Audio->RefreshVolumes();
	}
	if (AKineticCharacter* Char = Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)))
	{
		Char->RefreshUserSettings();
	}
}
