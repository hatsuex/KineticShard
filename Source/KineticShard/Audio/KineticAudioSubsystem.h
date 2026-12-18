// Kinetic Shard - audio manager. Every gameplay event plays through PlaySFX / PlayMusic.
// Asset paths live in one table (KineticAudioSubsystem.cpp). Assets that are not imported yet are skipped
// silently (checked once, cached), so the game runs mute-but-clean until the WAVs are imported.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "KineticAudioSubsystem.generated.h"

class USoundBase;
class UAudioComponent;
class USoundAttenuation;

UENUM()
enum class EKineticSFX : uint8
{
	Slash,
	Throw,
	Recall,
	StickWall,
	Deflect,
	PerfectDeflect,
	EnemyShatter,
	Blink,
	SensoryBoostIn,
	SensoryBoostOut,
	WallrunLoop,
	SlideLoop,
	BarrelExplode,
	JumpPad,
	BossPhase,
	BossLaserSweepLoop,
	UIHover,
	UIClick,
	FootstepConcrete,
	Jump,
	DoubleJump,
	LandHard,
	MantleVault,
	SoulCardCast,
	SoulCardSacrifice,
	LaserGateHumLoop,
	SwitchHit,
	PlayerDeath,
	ArenaClear,
	PortalAmbientLoop,
	EnemySentinelCharge,
	EnemyRusherTelegraph,
	EnemyAegisShieldClang,
	EnemyPhantasmTeleport,
	EnemyShoot,
	FlowComboUp,
	DraftSelect,
	MedalUnlock,
	RunReset,
	CountdownGo,
	Count UMETA(Hidden)
};

class USceneComponent;

UCLASS()
class KINETICSHARD_API UKineticAudioSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UKineticAudioSubsystem* Get(const UObject* WorldContext);
	/** Convenience: no-op when there is no subsystem. */
	static void Play(const UObject* WorldContext, EKineticSFX Sfx, const FVector& Location, float VolumeScale = 1.f);
	static void Play2D(const UObject* WorldContext, EKineticSFX Sfx, float VolumeScale = 1.f);
	static void PlayMusicTrack(const UObject* WorldContext, FName TrackName);
	static UAudioComponent* StartWorldLoop(const UObject* WorldContext, EKineticSFX Sfx, USceneComponent* AttachTo, const FVector& RelLocation = FVector::ZeroVector);

	/** One-shot at a world location (3D, distance attenuated). */
	void PlaySFX(EKineticSFX Sfx, FVector Location, float VolumeScale = 1.f);
	/** One-shot without position (UI, player-centred events). */
	void PlaySFX2D(EKineticSFX Sfx, float VolumeScale = 1.f);
	/** Starts / stops a 2D looping sound (wallrun, slide). Safe to call every frame. */
	void SetLoop(EKineticSFX Sfx, bool bActive);
	/** Spawns a 3D spatial looping sound attached to a component and tracks it for live volume slider updates. */
	UAudioComponent* SpawnWorldLoop(EKineticSFX Sfx, USceneComponent* AttachTo, const FVector& RelLocation = FVector::ZeroVector);
	/** Cross-fades to a music track by name (Menu, Arena, Boss). NAME_None stops the music. */
	void PlayMusic(FName TrackName);
	void StopAll();
	/** Debug: how many individual WAV assets (all SFX variants + 3 music tracks) resolved. */
	int32 CountAvailable();
	int32 CountTotalAssets() const;

	/** Re-reads Master / SFX / Music volume from the save and updates all active channels live. */
	void RefreshVolumes();

	static const TCHAR* GetSFXPath(EKineticSFX Sfx);
	static FString GetMusicPath(FName TrackName);

private:
	USoundBase* Resolve(const FString& ObjectPath);
	USoundBase* ResolveVariant(EKineticSFX Sfx);
	UWorld* GetPlayWorld() const;
	float SfxGain() const { return MasterVolume * SfxVolume; }

	/** ObjectPath -> loaded sound, or null when the asset does not exist (cached so we only look once). */
	UPROPERTY(Transient) TMap<FString, TObjectPtr<USoundBase>> Cache;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> MusicComp;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> FadingMusicComp;
	UPROPERTY(Transient) TMap<uint8, TObjectPtr<UAudioComponent>> Loops;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> WorldAttenuation;

	TArray<TPair<uint8, TWeakObjectPtr<UAudioComponent>>> WorldLoops;
	FName CurrentTrack = NAME_None;
	float MasterVolume = 0.75f;
	float SfxVolume = 0.80f;
	float MusicVolume = 0.55f;
	TArray<double> LastPlayTime;
	TArray<int32> LastVariantIndex;
};
