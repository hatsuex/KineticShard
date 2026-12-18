#include "Core/KineticTimeSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"

UKineticTimeSubsystem* UKineticTimeSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* World = WorldContext->GetWorld();
	return World ? World->GetSubsystem<UKineticTimeSubsystem>() : nullptr;
}

TStatId UKineticTimeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UKineticTimeSubsystem, STATGROUP_Tickables);
}

void UKineticTimeSubsystem::Deinitialize()
{
	SlowRequests.Reset();
	HitstopRemaining = 0.f;
	Super::Deinitialize();
}

void UKineticTimeSubsystem::Hitstop(float Duration, float Scale)
{
	HitstopRemaining = FMath::Max(HitstopRemaining, Duration);
	HitstopScale = FMath::Min(HitstopRemaining > 0.f ? HitstopScale : 1.f, Scale);
	Apply(FMath::Min(CurrentDilation, Scale));
}

void UKineticTimeSubsystem::RequestSlowMo(FName Key, float Scale, float Duration)
{
	FSlowRequest& R = SlowRequests.FindOrAdd(Key);
	R.Scale = FMath::Clamp(Scale, 0.01f, 1.f);
	R.Remaining = Duration;
}

void UKineticTimeSubsystem::ClearSlowMo(FName Key)
{
	SlowRequests.Remove(Key);
}

void UKineticTimeSubsystem::ClearAll()
{
	SlowRequests.Reset();
	HitstopRemaining = 0.f;
	HitstopScale = 1.f;
	Apply(1.f);
}

void UKineticTimeSubsystem::Tick(float DeltaTime)
{
	const UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}
	// Real (undilated) delta so hitstop lasts exactly its real-time duration.
	const float Real = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);
	if (World->IsPaused())
	{
		return;
	}

	float Target = 1.f;
	if (HitstopRemaining > 0.f)
	{
		HitstopRemaining -= Real;
		Target = FMath::Min(Target, HitstopScale);
		if (HitstopRemaining <= 0.f)
		{
			HitstopScale = 1.f;
		}
	}

	for (auto It = SlowRequests.CreateIterator(); It; ++It)
	{
		FSlowRequest& R = It.Value();
		if (R.Remaining >= 0.f)
		{
			R.Remaining -= Real;
			if (R.Remaining <= 0.f)
			{
				It.RemoveCurrent();
				continue;
			}
		}
		Target = FMath::Min(Target, R.Scale);
	}
	Apply(Target);
}

void UKineticTimeSubsystem::Apply(float Dilation)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (!FMath::IsNearlyEqual(Dilation, CurrentDilation, 0.0005f))
	{
		CurrentDilation = Dilation;
		if (AWorldSettings* WS = World->GetWorldSettings())
		{
			WS->MinGlobalTimeDilation = 0.0001f;
			WS->SetTimeDilation(Dilation);
		}
	}
}
