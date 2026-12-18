// Kinetic Shard - game instance: owns the persistent save (best times, medals, best run).
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Core/ArenaTypes.h"
#include "KineticGameInstance.generated.h"

class UKineticSaveGame;

UCLASS()
class KINETICSHARD_API UKineticGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;

	UKineticSaveGame* GetSave();
	/** Records an arena result. Returns true if it is a new personal best time. */
	bool RecordArenaResult(int32 ArenaIndex, float Seconds, EMedal Medal);
	/** Records a finished run. Returns true if it is a new best score. */
	bool RecordRun(int32 Score, int32 ArenasCleared, float TotalTime);
	void Persist();

	/** Pushes sensitivity, FOV, shake and volumes from the save to the live player / audio. */
	void ApplyUserSettings(UWorld* World);

	float GetBestTime(int32 ArenaIndex) const;
	EMedal GetBestMedal(int32 ArenaIndex) const;

	/** Graphics preset: 0 LOW, 1 MEDIUM, 2 HIGH. Applied at startup and saved. */
	void ApplyGraphicsQuality(int32 Level);
	void CycleGraphicsQuality();
	int32 GetGraphicsQuality();
	/** Preset actually applied this session (may differ from the save with -KineticGfx=N). */
	int32 GetActiveGraphicsQuality() const { return ActiveQuality; }
	static const TCHAR* GraphicsQualityName(int32 Level);

	static const FString SlotName;

private:
	UPROPERTY(Transient)
	TObjectPtr<UKineticSaveGame> Save;
	int32 ActiveQuality = 0;
};
