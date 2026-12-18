#include "Audio/KineticAudioSubsystem.h"
#include "Core/KineticGameInstance.h"
#include "Core/KineticSaveGame.h"
#include "Core/KineticTuning.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundAttenuation.h"
#include "Misc/PackageName.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "HAL/PlatformTime.h"

namespace
{
	/**
	 * Complete audio table mapping all 45 imported SFX WAVs (with random multi-variant pools)
	 * and 3 seamless music loops. Missing entries are skipped silently.
	 */
	struct FSfxEntry
	{
		const TCHAR* Paths[4]; // 1..4 variants (nullptr terminates)
		float Volume;          // per-sound mix
		float PitchJitter;     // +/- random pitch
		float MinInterval;     // real seconds between two plays of the same sound (anti-stacking)
		bool bUISound;         // plays even while paused (menus / draft / medals)
	};

	const FSfxEntry GSfxTable[] =
	{
		/* Slash                 */ { { TEXT("/Game/Audio/SFX/SFX_Katana_Slash_01.SFX_Katana_Slash_01"), TEXT("/Game/Audio/SFX/SFX_Katana_Slash_02.SFX_Katana_Slash_02"), nullptr, nullptr }, 0.90f, 0.06f, 0.03f, false },
		/* Throw                 */ { { TEXT("/Game/Audio/SFX/SFX_Katana_Throw.SFX_Katana_Throw"), nullptr, nullptr, nullptr }, 0.90f, 0.04f, 0.05f, false },
		/* Recall                */ { { TEXT("/Game/Audio/SFX/SFX_Katana_Recall.SFX_Katana_Recall"), nullptr, nullptr, nullptr }, 0.90f, 0.04f, 0.05f, false },
		/* StickWall             */ { { TEXT("/Game/Audio/SFX/SFX_Katana_StickWall.SFX_Katana_StickWall"), nullptr, nullptr, nullptr }, 0.92f, 0.05f, 0.04f, false },
		/* Deflect               */ { { TEXT("/Game/Audio/SFX/SFX_Deflect.SFX_Deflect"), nullptr, nullptr, nullptr }, 1.00f, 0.05f, 0.03f, false },
		/* PerfectDeflect        */ { { TEXT("/Game/Audio/SFX/SFX_PerfectDeflect.SFX_PerfectDeflect"), nullptr, nullptr, nullptr }, 1.00f, 0.00f, 0.05f, false },
		/* EnemyShatter          */ { { TEXT("/Game/Audio/SFX/SFX_Enemy_Shatter_01.SFX_Enemy_Shatter_01"), TEXT("/Game/Audio/SFX/SFX_Enemy_Shatter_02.SFX_Enemy_Shatter_02"), nullptr, nullptr }, 1.00f, 0.08f, 0.02f, false },
		/* Blink                 */ { { TEXT("/Game/Audio/SFX/SFX_Blink_Strike.SFX_Blink_Strike"), nullptr, nullptr, nullptr }, 1.00f, 0.03f, 0.05f, false },
		/* SensoryBoostIn        */ { { TEXT("/Game/Audio/SFX/SFX_SensoryBoost_Enter.SFX_SensoryBoost_Enter"), nullptr, nullptr, nullptr }, 0.85f, 0.00f, 0.10f, false },
		/* SensoryBoostOut       */ { { TEXT("/Game/Audio/SFX/SFX_SensoryBoost_Exit.SFX_SensoryBoost_Exit"), nullptr, nullptr, nullptr }, 0.85f, 0.00f, 0.10f, false },
		/* WallrunLoop           */ { { TEXT("/Game/Audio/SFX/SFX_Wallrun_Loop.SFX_Wallrun_Loop"), nullptr, nullptr, nullptr }, 0.58f, 0.00f, 0.00f, false },
		/* SlideLoop             */ { { TEXT("/Game/Audio/SFX/SFX_Slide_Loop.SFX_Slide_Loop"), nullptr, nullptr, nullptr }, 0.58f, 0.00f, 0.00f, false },
		/* BarrelExplode         */ { { TEXT("/Game/Audio/SFX/SFX_Barrel_Explode.SFX_Barrel_Explode"), nullptr, nullptr, nullptr }, 1.00f, 0.07f, 0.04f, false },
		/* JumpPad               */ { { TEXT("/Game/Audio/SFX/SFX_JumpPad.SFX_JumpPad"), nullptr, nullptr, nullptr }, 0.92f, 0.04f, 0.08f, false },
		/* BossPhase             */ { { TEXT("/Game/Audio/SFX/SFX_Boss_PhaseShift.SFX_Boss_PhaseShift"), nullptr, nullptr, nullptr }, 1.00f, 0.00f, 0.40f, false },
		/* BossLaserSweepLoop    */ { { TEXT("/Game/Audio/SFX/SFX_Boss_LaserSweep_Loop.SFX_Boss_LaserSweep_Loop"), nullptr, nullptr, nullptr }, 0.72f, 0.00f, 0.00f, false },
		/* UIHover               */ { { TEXT("/Game/Audio/SFX/SFX_UI_Hover.SFX_UI_Hover"), nullptr, nullptr, nullptr }, 0.48f, 0.02f, 0.04f, true },
		/* UIClick               */ { { TEXT("/Game/Audio/SFX/SFX_UI_Click.SFX_UI_Click"), nullptr, nullptr, nullptr }, 0.72f, 0.00f, 0.04f, true },
		/* FootstepConcrete      */ { { TEXT("/Game/Audio/SFX/SFX_Footstep_Concrete_01.SFX_Footstep_Concrete_01"), TEXT("/Game/Audio/SFX/SFX_Footstep_Concrete_02.SFX_Footstep_Concrete_02"), TEXT("/Game/Audio/SFX/SFX_Footstep_Concrete_03.SFX_Footstep_Concrete_03"), TEXT("/Game/Audio/SFX/SFX_Footstep_Concrete_04.SFX_Footstep_Concrete_04") }, 0.42f, 0.06f, 0.14f, false },
		/* Jump                  */ { { TEXT("/Game/Audio/SFX/SFX_Jump.SFX_Jump"), nullptr, nullptr, nullptr }, 0.68f, 0.05f, 0.06f, false },
		/* DoubleJump            */ { { TEXT("/Game/Audio/SFX/SFX_DoubleJump.SFX_DoubleJump"), nullptr, nullptr, nullptr }, 0.78f, 0.04f, 0.06f, false },
		/* LandHard              */ { { TEXT("/Game/Audio/SFX/SFX_Land_Hard.SFX_Land_Hard"), nullptr, nullptr, nullptr }, 0.85f, 0.06f, 0.08f, false },
		/* MantleVault           */ { { TEXT("/Game/Audio/SFX/SFX_Mantle_Vault.SFX_Mantle_Vault"), nullptr, nullptr, nullptr }, 0.78f, 0.04f, 0.10f, false },
		/* SoulCardCast          */ { { TEXT("/Game/Audio/SFX/SFX_SoulCard_Cast.SFX_SoulCard_Cast"), nullptr, nullptr, nullptr }, 0.90f, 0.05f, 0.04f, false },
		/* SoulCardSacrifice     */ { { TEXT("/Game/Audio/SFX/SFX_SoulCard_Sacrifice.SFX_SoulCard_Sacrifice"), nullptr, nullptr, nullptr }, 0.95f, 0.04f, 0.05f, false },
		/* LaserGateHumLoop      */ { { TEXT("/Game/Audio/SFX/SFX_LaserGate_Hum_Loop.SFX_LaserGate_Hum_Loop"), nullptr, nullptr, nullptr }, 0.52f, 0.00f, 0.00f, false },
		/* SwitchHit             */ { { TEXT("/Game/Audio/SFX/SFX_Switch_Hit.SFX_Switch_Hit"), nullptr, nullptr, nullptr }, 0.95f, 0.03f, 0.05f, false },
		/* PlayerDeath           */ { { TEXT("/Game/Audio/SFX/SFX_Player_Death.SFX_Player_Death"), nullptr, nullptr, nullptr }, 0.95f, 0.02f, 0.10f, false },
		/* ArenaClear            */ { { TEXT("/Game/Audio/SFX/SFX_Arena_Clear_Stinger.SFX_Arena_Clear_Stinger"), nullptr, nullptr, nullptr }, 0.90f, 0.00f, 0.25f, true },
		/* PortalAmbientLoop     */ { { TEXT("/Game/Audio/SFX/SFX_Portal_Ambient_Loop.SFX_Portal_Ambient_Loop"), nullptr, nullptr, nullptr }, 0.60f, 0.00f, 0.00f, false },
		/* EnemySentinelCharge   */ { { TEXT("/Game/Audio/SFX/SFX_Enemy_Sentinel_Charge.SFX_Enemy_Sentinel_Charge"), nullptr, nullptr, nullptr }, 0.82f, 0.04f, 0.18f, false },
		/* EnemyRusherTelegraph  */ { { TEXT("/Game/Audio/SFX/SFX_Enemy_Rusher_Telegraph.SFX_Enemy_Rusher_Telegraph"), nullptr, nullptr, nullptr }, 0.88f, 0.05f, 0.18f, false },
		/* EnemyAegisShieldClang */ { { TEXT("/Game/Audio/SFX/SFX_Enemy_Aegis_ShieldClang.SFX_Enemy_Aegis_ShieldClang"), nullptr, nullptr, nullptr }, 0.95f, 0.06f, 0.05f, false },
		/* EnemyPhantasmTeleport */ { { TEXT("/Game/Audio/SFX/SFX_Enemy_Phantasm_Teleport.SFX_Enemy_Phantasm_Teleport"), nullptr, nullptr, nullptr }, 0.88f, 0.05f, 0.08f, false },
		/* EnemyShoot            */ { { TEXT("/Game/Audio/SFX/SFX_Enemy_Shoot.SFX_Enemy_Shoot"), nullptr, nullptr, nullptr }, 0.78f, 0.07f, 0.04f, false },
		/* FlowComboUp           */ { { TEXT("/Game/Audio/SFX/SFX_Flow_ComboUp.SFX_Flow_ComboUp"), nullptr, nullptr, nullptr }, 0.75f, 0.02f, 0.08f, false },
		/* DraftSelect           */ { { TEXT("/Game/Audio/SFX/SFX_Draft_Select.SFX_Draft_Select"), nullptr, nullptr, nullptr }, 0.85f, 0.00f, 0.08f, true },
		/* MedalUnlock           */ { { TEXT("/Game/Audio/SFX/SFX_Medal_Unlock.SFX_Medal_Unlock"), nullptr, nullptr, nullptr }, 0.88f, 0.00f, 0.12f, true },
		/* RunReset              */ { { TEXT("/Game/Audio/SFX/SFX_Run_Reset.SFX_Run_Reset"), nullptr, nullptr, nullptr }, 0.78f, 0.00f, 0.10f, true },
		/* CountdownGo           */ { { TEXT("/Game/Audio/SFX/SFX_Countdown_Go.SFX_Countdown_Go"), nullptr, nullptr, nullptr }, 0.72f, 0.00f, 0.15f, false },
	};
	static_assert(UE_ARRAY_COUNT(GSfxTable) == static_cast<int32>(EKineticSFX::Count), "Audio table must list every EKineticSFX");

	int32 CountEntryVariants(const FSfxEntry& E)
	{
		int32 N = 0;
		for (int32 i = 0; i < 4; ++i)
		{
			if (E.Paths[i] != nullptr)
			{
				++N;
			}
		}
		return N;
	}
}

const TCHAR* UKineticAudioSubsystem::GetSFXPath(EKineticSFX Sfx)
{
	const int32 Index = static_cast<int32>(Sfx);
	return Index >= 0 && Index < static_cast<int32>(EKineticSFX::Count) && GSfxTable[Index].Paths[0] ? GSfxTable[Index].Paths[0] : TEXT("");
}

FString UKineticAudioSubsystem::GetMusicPath(FName TrackName)
{
	if (TrackName == FName(TEXT("Menu")))
	{
		return TEXT("/Game/Audio/Music/MUS_Menu_Ambient_Loop.MUS_Menu_Ambient_Loop");
	}
	if (TrackName == FName(TEXT("Arena")))
	{
		return TEXT("/Game/Audio/Music/MUS_Arena_Darksynth_Loop.MUS_Arena_Darksynth_Loop");
	}
	if (TrackName == FName(TEXT("Boss")))
	{
		return TEXT("/Game/Audio/Music/MUS_Boss_Architect_Loop.MUS_Boss_Architect_Loop");
	}
	const FString Asset = FString::Printf(TEXT("MUS_%s"), *TrackName.ToString());
	return FString(TEXT("/Game/Audio/Music/")) + Asset + TEXT(".") + Asset;
}

void UKineticAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LastPlayTime.Init(-100.0, static_cast<int32>(EKineticSFX::Count));
	LastVariantIndex.Init(-1, static_cast<int32>(EKineticSFX::Count));
	WorldAttenuation = NewObject<USoundAttenuation>(this, TEXT("KineticWorldAttenuation"));
	WorldAttenuation->Attenuation.bAttenuate = true;
	WorldAttenuation->Attenuation.bSpatialize = true;
	WorldAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	WorldAttenuation->Attenuation.AttenuationShapeExtents = FVector(KineticTuning::AudioFalloffStart, 0.f, 0.f);
	WorldAttenuation->Attenuation.FalloffDistance = KineticTuning::AudioFalloffDistance;
	RefreshVolumes();
}

void UKineticAudioSubsystem::Deinitialize()
{
	StopAll();
	Super::Deinitialize();
}

UKineticAudioSubsystem* UKineticAudioSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine && WorldContext ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UKineticAudioSubsystem>() : nullptr;
}

void UKineticAudioSubsystem::Play(const UObject* WorldContext, EKineticSFX Sfx, const FVector& Location, float VolumeScale)
{
	if (UKineticAudioSubsystem* A = Get(WorldContext))
	{
		A->PlaySFX(Sfx, Location, VolumeScale);
	}
}

void UKineticAudioSubsystem::Play2D(const UObject* WorldContext, EKineticSFX Sfx, float VolumeScale)
{
	if (UKineticAudioSubsystem* A = Get(WorldContext))
	{
		A->PlaySFX2D(Sfx, VolumeScale);
	}
}

UAudioComponent* UKineticAudioSubsystem::StartWorldLoop(const UObject* WorldContext, EKineticSFX Sfx, USceneComponent* AttachTo, const FVector& RelLocation)
{
	if (UKineticAudioSubsystem* A = Get(WorldContext))
	{
		return A->SpawnWorldLoop(Sfx, AttachTo, RelLocation);
	}
	return nullptr;
}

UWorld* UKineticAudioSubsystem::GetPlayWorld() const
{
	const UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetWorld() : nullptr;
}

USoundBase* UKineticAudioSubsystem::Resolve(const FString& ObjectPath)
{
	if (ObjectPath.IsEmpty())
	{
		return nullptr;
	}
	if (const TObjectPtr<USoundBase>* Found = Cache.Find(ObjectPath))
	{
		return Found->Get();
	}
	USoundBase* Sound = nullptr;
	const FString PackageName = FPackageName::ObjectPathToPackageName(ObjectPath);
	if (FPackageName::DoesPackageExist(PackageName))
	{
		Sound = LoadObject<USoundBase>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	Cache.Add(ObjectPath, Sound); // nullptr cached too: we never look twice
	return Sound;
}

USoundBase* UKineticAudioSubsystem::ResolveVariant(EKineticSFX Sfx)
{
	const int32 Index = static_cast<int32>(Sfx);
	if (Index < 0 || Index >= static_cast<int32>(EKineticSFX::Count))
	{
		return nullptr;
	}
	const FSfxEntry& E = GSfxTable[Index];
	const int32 Count = CountEntryVariants(E);
	if (Count <= 0)
	{
		return nullptr;
	}
	int32 Pick = 0;
	if (Count > 1)
	{
		Pick = FMath::RandRange(0, Count - 1);
		if (LastVariantIndex.IsValidIndex(Index) && Pick == LastVariantIndex[Index])
		{
			Pick = (Pick + 1) % Count;
		}
		if (LastVariantIndex.IsValidIndex(Index))
		{
			LastVariantIndex[Index] = Pick;
		}
	}
	if (USoundBase* S = Resolve(E.Paths[Pick]))
	{
		return S;
	}
	return Resolve(E.Paths[0]);
}

void UKineticAudioSubsystem::PlaySFX(EKineticSFX Sfx, FVector Location, float VolumeScale)
{
	const int32 Index = static_cast<int32>(Sfx);
	UWorld* World = GetPlayWorld();
	if (!World || Index < 0 || Index >= static_cast<int32>(EKineticSFX::Count) || SfxGain() <= 0.f)
	{
		return;
	}
	const FSfxEntry& E = GSfxTable[Index];
	const double Now = FPlatformTime::Seconds();
	if (Now - LastPlayTime[Index] < E.MinInterval)
	{
		return;
	}
	USoundBase* Sound = ResolveVariant(Sfx);
	if (!Sound)
	{
		return;
	}
	LastPlayTime[Index] = Now;
	const float Pitch = 1.f + FMath::FRandRange(-E.PitchJitter, E.PitchJitter);
	UGameplayStatics::PlaySoundAtLocation(World, Sound, Location, FRotator::ZeroRotator, E.Volume * SfxGain() * VolumeScale, Pitch, 0.f, WorldAttenuation);
}

void UKineticAudioSubsystem::PlaySFX2D(EKineticSFX Sfx, float VolumeScale)
{
	const int32 Index = static_cast<int32>(Sfx);
	UWorld* World = GetPlayWorld();
	if (!World || Index < 0 || Index >= static_cast<int32>(EKineticSFX::Count) || SfxGain() <= 0.f)
	{
		return;
	}
	const FSfxEntry& E = GSfxTable[Index];
	const double Now = FPlatformTime::Seconds();
	if (Now - LastPlayTime[Index] < E.MinInterval)
	{
		return;
	}
	USoundBase* Sound = ResolveVariant(Sfx);
	if (!Sound)
	{
		return;
	}
	LastPlayTime[Index] = Now;
	const float Pitch = 1.f + FMath::FRandRange(-E.PitchJitter, E.PitchJitter);
	UGameplayStatics::PlaySound2D(World, Sound, E.Volume * SfxGain() * VolumeScale, Pitch, 0.f, nullptr, nullptr, E.bUISound);
}

void UKineticAudioSubsystem::SetLoop(EKineticSFX Sfx, bool bActive)
{
	const uint8 Key = static_cast<uint8>(Sfx);
	if (Key >= static_cast<uint8>(EKineticSFX::Count))
	{
		return;
	}
	TObjectPtr<UAudioComponent>* Existing = Loops.Find(Key);
	UAudioComponent* Comp = Existing ? Existing->Get() : nullptr;
	if (!bActive)
	{
		if (IsValid(Comp) && Comp->IsPlaying())
		{
			Comp->FadeOut(0.12f, 0.f);
		}
		return;
	}
	const float TargetVol = GSfxTable[Key].Volume * SfxGain();
	if (IsValid(Comp))
	{
		if (!Comp->IsPlaying())
		{
			Comp->FadeIn(0.08f, TargetVol);
		}
		else
		{
			Comp->SetVolumeMultiplier(TargetVol);
		}
		return;
	}
	UWorld* World = GetPlayWorld();
	USoundBase* Sound = World ? Resolve(GSfxTable[Key].Paths[0]) : nullptr;
	if (!Sound)
	{
		return;
	}
	if (USoundWave* Wave = Cast<USoundWave>(Sound))
	{
		Wave->bLooping = true;
	}
	Comp = UGameplayStatics::SpawnSound2D(World, Sound, TargetVol, 1.f, 0.f, nullptr, true, false);
	if (Comp)
	{
		Loops.Add(Key, Comp);
	}
}

UAudioComponent* UKineticAudioSubsystem::SpawnWorldLoop(EKineticSFX Sfx, USceneComponent* AttachTo, const FVector& RelLocation)
{
	const uint8 Key = static_cast<uint8>(Sfx);
	if (!IsValid(AttachTo) || Key >= static_cast<uint8>(EKineticSFX::Count))
	{
		return nullptr;
	}
	USoundBase* Sound = Resolve(GSfxTable[Key].Paths[0]);
	if (!Sound)
	{
		return nullptr;
	}
	if (USoundWave* Wave = Cast<USoundWave>(Sound))
	{
		Wave->bLooping = true;
	}
	const float Vol = GSfxTable[Key].Volume * SfxGain();
	UAudioComponent* Comp = UGameplayStatics::SpawnSoundAttached(
		Sound, AttachTo, NAME_None, RelLocation, EAttachLocation::KeepRelativeOffset,
		true, Vol, 1.f, 0.f, WorldAttenuation, nullptr, false);
	if (Comp)
	{
		WorldLoops.RemoveAll([](const TPair<uint8, TWeakObjectPtr<UAudioComponent>>& Entry) { return !Entry.Value.IsValid(); });
		WorldLoops.Add(TPair<uint8, TWeakObjectPtr<UAudioComponent>>(Key, Comp));
	}
	return Comp;
}

void UKineticAudioSubsystem::PlayMusic(FName TrackName)
{
	if (TrackName == CurrentTrack)
	{
		return;
	}
	CurrentTrack = TrackName;
	if (IsValid(FadingMusicComp))
	{
		FadingMusicComp->Stop();
	}
	FadingMusicComp = MusicComp;
	if (IsValid(FadingMusicComp))
	{
		FadingMusicComp->FadeOut(KineticTuning::MusicCrossfade, 0.f);
	}
	MusicComp = nullptr;
	UWorld* World = GetPlayWorld();
	if (TrackName.IsNone() || !World)
	{
		return;
	}
	USoundBase* Sound = Resolve(GetMusicPath(TrackName));
	if (!Sound)
	{
		return;
	}
	if (USoundWave* Wave = Cast<USoundWave>(Sound))
	{
		Wave->bLooping = true;
	}
	const float TargetVol = MasterVolume * MusicVolume;
	MusicComp = UGameplayStatics::SpawnSound2D(World, Sound, TargetVol, 1.f, 0.f, nullptr, true, false);
	if (MusicComp)
	{
		MusicComp->bIsUISound = true; // keeps playing in the pause menu
		MusicComp->FadeIn(KineticTuning::MusicCrossfade, TargetVol);
	}
}

void UKineticAudioSubsystem::StopAll()
{
	for (TPair<uint8, TObjectPtr<UAudioComponent>>& L : Loops)
	{
		if (IsValid(L.Value))
		{
			L.Value->Stop();
		}
	}
	Loops.Reset();
	for (const TPair<uint8, TWeakObjectPtr<UAudioComponent>>& WL : WorldLoops)
	{
		if (UAudioComponent* C = WL.Value.Get())
		{
			C->Stop();
		}
	}
	WorldLoops.Reset();
	if (IsValid(MusicComp))
	{
		MusicComp->Stop();
	}
	if (IsValid(FadingMusicComp))
	{
		FadingMusicComp->Stop();
	}
	MusicComp = nullptr;
	FadingMusicComp = nullptr;
	CurrentTrack = NAME_None;
}

void UKineticAudioSubsystem::RefreshVolumes()
{
	if (UKineticGameInstance* GI = Cast<UKineticGameInstance>(GetGameInstance()))
	{
		if (const UKineticSaveGame* S = GI->GetSave())
		{
			MasterVolume = FMath::Clamp(S->MasterVolume, 0.f, 1.f);
			SfxVolume = FMath::Clamp(S->SfxVolume, 0.f, 1.f);
			MusicVolume = FMath::Clamp(S->MusicVolume, 0.f, 1.f);
		}
	}
	if (IsValid(MusicComp))
	{
		MusicComp->SetVolumeMultiplier(MasterVolume * MusicVolume);
	}
	if (IsValid(FadingMusicComp))
	{
		FadingMusicComp->SetVolumeMultiplier(MasterVolume * MusicVolume);
	}
	for (TPair<uint8, TObjectPtr<UAudioComponent>>& L : Loops)
	{
		if (IsValid(L.Value) && L.Key < static_cast<uint8>(EKineticSFX::Count))
		{
			L.Value->SetVolumeMultiplier(GSfxTable[L.Key].Volume * SfxGain());
		}
	}
	WorldLoops.RemoveAll([](const TPair<uint8, TWeakObjectPtr<UAudioComponent>>& Entry) { return !Entry.Value.IsValid(); });
	for (const TPair<uint8, TWeakObjectPtr<UAudioComponent>>& WL : WorldLoops)
	{
		if (UAudioComponent* C = WL.Value.Get())
		{
			if (WL.Key < static_cast<uint8>(EKineticSFX::Count))
			{
				C->SetVolumeMultiplier(GSfxTable[WL.Key].Volume * SfxGain());
			}
		}
	}
}

void UKineticAudioSubsystem::PlayMusicTrack(const UObject* WorldContext, FName TrackName)
{
	if (UKineticAudioSubsystem* A = Get(WorldContext))
	{
		A->PlayMusic(TrackName);
	}
}

int32 UKineticAudioSubsystem::CountAvailable()
{
	int32 N = 0;
	for (int32 i = 0; i < static_cast<int32>(EKineticSFX::Count); ++i)
	{
		for (int32 v = 0; v < 4 && GSfxTable[i].Paths[v] != nullptr; ++v)
		{
			N += Resolve(GSfxTable[i].Paths[v]) ? 1 : 0;
		}
	}
	for (const TCHAR* Track : { TEXT("Menu"), TEXT("Arena"), TEXT("Boss") })
	{
		N += Resolve(GetMusicPath(FName(Track))) ? 1 : 0;
	}
	return N;
}

int32 UKineticAudioSubsystem::CountTotalAssets() const
{
	int32 N = 3; // Menu, Arena, Boss
	for (int32 i = 0; i < static_cast<int32>(EKineticSFX::Count); ++i)
	{
		N += CountEntryVariants(GSfxTable[i]);
	}
	return N;
}
