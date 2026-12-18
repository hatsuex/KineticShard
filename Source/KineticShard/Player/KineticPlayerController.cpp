#include "Player/KineticPlayerController.h"
#include "Player/KineticCharacter.h"
#include "Core/KineticGameMode.h"
#include "Core/KineticGameInstance.h"
#include "Core/KineticSaveGame.h"
#include "Core/KineticTuning.h"
#include "KineticShard.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedInputComponent.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "InputModifiers.h"
#include "InputCoreTypes.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"

AKineticPlayerController::AKineticPlayerController()
{
	PrimaryActorTick.bTickEvenWhenPaused = true;
	bShouldPerformFullTickWhenPaused = true;
}

void AKineticPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsValid(PlayerCameraManager))
	{
		PlayerCameraManager->ViewPitchMin = -88.f;
		PlayerCameraManager->ViewPitchMax = 88.f;
	}
	if (UKineticGameInstance* GI = GetGameInstance<UKineticGameInstance>())
	{
		if (const UKineticSaveGame* Save = GI->GetSave())
		{
			MouseSensitivity = FMath::Clamp(Save->SensitivityMultiplier, KineticTuning::SensitivityMin, KineticTuning::SensitivityMax);
		}
	}
}

AKineticCharacter* AKineticPlayerController::GetKineticCharacter() const
{
	return Cast<AKineticCharacter>(GetPawn());
}

static UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
{
	UInputAction* Action = NewObject<UInputAction>(Outer, FName(Name));
	Action->ValueType = Type;
	return Action;
}

void AKineticPlayerController::BuildInput()
{
	if (GameplayContext)
	{
		return;
	}
	GameplayContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Kinetic"));

	MoveAction = MakeAction(this, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(this, TEXT("IA_Look"), EInputActionValueType::Axis2D);
	JumpAction = MakeAction(this, TEXT("IA_Jump"), EInputActionValueType::Boolean);
	SlideAction = MakeAction(this, TEXT("IA_Slide"), EInputActionValueType::Boolean);
	SlashAction = MakeAction(this, TEXT("IA_Slash"), EInputActionValueType::Boolean);
	CardAttackAction = MakeAction(this, TEXT("IA_CardAttack"), EInputActionValueType::Boolean);
	ThrowAction = MakeAction(this, TEXT("IA_ThrowKatana"), EInputActionValueType::Boolean);
	BlinkAction = MakeAction(this, TEXT("IA_BlinkStrike"), EInputActionValueType::Boolean);
	SensoryAction = MakeAction(this, TEXT("IA_SensoryBoost"), EInputActionValueType::Boolean);
	SacrificeAction = MakeAction(this, TEXT("IA_Sacrifice"), EInputActionValueType::Boolean);
	CycleCardAction = MakeAction(this, TEXT("IA_CycleCard"), EInputActionValueType::Boolean);
	CycleWheelAction = MakeAction(this, TEXT("IA_CycleWheel"), EInputActionValueType::Axis1D);
	ResetAction = MakeAction(this, TEXT("IA_Reset"), EInputActionValueType::Boolean);
	PauseAction = MakeAction(this, TEXT("IA_Pause"), EInputActionValueType::Boolean);
	ChoiceActions[0] = MakeAction(this, TEXT("IA_Choice1"), EInputActionValueType::Boolean);
	ChoiceActions[1] = MakeAction(this, TEXT("IA_Choice2"), EInputActionValueType::Boolean);
	ChoiceActions[2] = MakeAction(this, TEXT("IA_Choice3"), EInputActionValueType::Boolean);
	ConfirmAction = MakeAction(this, TEXT("IA_Confirm"), EInputActionValueType::Boolean);
	// Menu / draft / pause actions must fire while the world is paused.
	for (UInputAction* A : { ResetAction.Get(), PauseAction.Get(), ChoiceActions[0].Get(), ChoiceActions[1].Get(), ChoiceActions[2].Get(), ConfirmAction.Get() })
	{
		A->bTriggerWhenPaused = true;
	}

	UInputMappingContext* C = GameplayContext;

	// WASD -> 2D (X = right, Y = forward)
	{
		FEnhancedActionKeyMapping& W = C->MapKey(MoveAction, EKeys::W);
		W.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(C));
	}
	{
		FEnhancedActionKeyMapping& S = C->MapKey(MoveAction, EKeys::S);
		S.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(C));
		S.Modifiers.Add(NewObject<UInputModifierNegate>(C));
	}
	{
		FEnhancedActionKeyMapping& A = C->MapKey(MoveAction, EKeys::A);
		A.Modifiers.Add(NewObject<UInputModifierNegate>(C));
	}
	C->MapKey(MoveAction, EKeys::D);
	{
		FEnhancedActionKeyMapping& Up = C->MapKey(MoveAction, EKeys::Up);
		Up.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(C));
	}
	{
		FEnhancedActionKeyMapping& Down = C->MapKey(MoveAction, EKeys::Down);
		Down.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(C));
		Down.Modifiers.Add(NewObject<UInputModifierNegate>(C));
	}

	C->MapKey(LookAction, EKeys::Mouse2D);

	C->MapKey(JumpAction, EKeys::SpaceBar);
	C->MapKey(SlideAction, EKeys::LeftControl);
	C->MapKey(SlideAction, EKeys::C);
	C->MapKey(SlashAction, EKeys::LeftMouseButton);
	C->MapKey(SacrificeAction, EKeys::RightMouseButton);
	C->MapKey(CardAttackAction, EKeys::F);
	C->MapKey(ThrowAction, EKeys::V);
	C->MapKey(ThrowAction, EKeys::MiddleMouseButton);
	C->MapKey(BlinkAction, EKeys::E);
	C->MapKey(SensoryAction, EKeys::LeftShift);
	C->MapKey(CardAttackAction, EKeys::ThumbMouseButton);
	C->MapKey(CycleCardAction, EKeys::Q);
	C->MapKey(CycleWheelAction, EKeys::MouseWheelAxis);
	C->MapKey(ResetAction, EKeys::R);
	C->MapKey(PauseAction, EKeys::Escape);
	C->MapKey(PauseAction, EKeys::P);
	C->MapKey(ChoiceActions[0], EKeys::One);
	C->MapKey(ChoiceActions[0], EKeys::NumPadOne);
	C->MapKey(ChoiceActions[1], EKeys::Two);
	C->MapKey(ChoiceActions[1], EKeys::NumPadTwo);
	C->MapKey(ChoiceActions[2], EKeys::Three);
	C->MapKey(ChoiceActions[2], EKeys::NumPadThree);
	C->MapKey(ConfirmAction, EKeys::Enter);

	if (ULocalPlayer* LP = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Subsystem->ClearAllMappings();
			Subsystem->AddMappingContext(GameplayContext, 0);
		}
	}
}

void AKineticPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	BuildInput();

	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EIC)
	{
		UE_LOG(LogKinetic, Error, TEXT("EnhancedInputComponent missing - check DefaultInput.ini"));
		return;
	}
	EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AKineticPlayerController::OnMove);
	EIC->BindAction(MoveAction, ETriggerEvent::Completed, this, &AKineticPlayerController::OnMove);
	EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &AKineticPlayerController::OnLook);
	EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnJumpStarted);
	EIC->BindAction(JumpAction, ETriggerEvent::Completed, this, &AKineticPlayerController::OnJumpCompleted);
	EIC->BindAction(SlideAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnSlideStarted);
	EIC->BindAction(SlideAction, ETriggerEvent::Completed, this, &AKineticPlayerController::OnSlideCompleted);
	EIC->BindAction(ResetAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnReset);
	EIC->BindAction(PauseAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnPause);
	EIC->BindAction(SlashAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnSlash);
	EIC->BindAction(CardAttackAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnCardAttack);
	EIC->BindAction(ThrowAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnThrow);
	EIC->BindAction(BlinkAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnBlink);
	EIC->BindAction(SensoryAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnSensoryStarted);
	EIC->BindAction(SensoryAction, ETriggerEvent::Completed, this, &AKineticPlayerController::OnSensoryCompleted);
	EIC->BindAction(SacrificeAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnSacrificeStarted);
	EIC->BindAction(SacrificeAction, ETriggerEvent::Completed, this, &AKineticPlayerController::OnSacrificeCompleted);
	EIC->BindAction(CycleCardAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnCycleCard);
	EIC->BindAction(CycleWheelAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnCycleCardWheel);
	EIC->BindAction(ChoiceActions[0], ETriggerEvent::Started, this, &AKineticPlayerController::OnChoice0);
	EIC->BindAction(ChoiceActions[1], ETriggerEvent::Started, this, &AKineticPlayerController::OnChoice1);
	EIC->BindAction(ChoiceActions[2], ETriggerEvent::Started, this, &AKineticPlayerController::OnChoice2);
	EIC->BindAction(ConfirmAction, ETriggerEvent::Started, this, &AKineticPlayerController::OnConfirm);
}

void AKineticPlayerController::SetUIMode(bool bUI)
{
	bUIMode = bUI;
	if (bUI)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
		SetShowMouseCursor(true);
	}
	else
	{
		FInputModeGameOnly Mode;
		Mode.SetConsumeCaptureMouseDown(true);
		SetInputMode(Mode);
		SetShowMouseCursor(false);
	}
}

// ---------------------------------------------------------------------------------------------------------
void AKineticPlayerController::OnMove(const FInputActionValue& Value)
{
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputMove(bUIMode ? FVector2D::ZeroVector : Value.Get<FVector2D>());
	}
}

void AKineticPlayerController::OnLook(const FInputActionValue& Value)
{
	if (bUIMode || IsPaused())
	{
		return;
	}
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		const FVector2D Raw = Value.Get<FVector2D>();
		const float DegPerCount = MouseSensitivity * KineticTuning::SensitivityBaseDegPerCount;
		Char->InputLook(FVector2D(Raw.X * DegPerCount, Raw.Y * DegPerCount));
	}
}

void AKineticPlayerController::OnJumpStarted(const FInputActionValue&)
{
	if (bUIMode)
	{
		return;
	}
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputJumpPressed();
	}
}

void AKineticPlayerController::OnJumpCompleted(const FInputActionValue&)
{
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputJumpReleased();
	}
}

void AKineticPlayerController::OnSlideStarted(const FInputActionValue&)
{
	if (bUIMode)
	{
		return;
	}
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputSlidePressed();
	}
}

void AKineticPlayerController::OnSlideCompleted(const FInputActionValue&)
{
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputSlideReleased();
	}
}

void AKineticPlayerController::OnReset(const FInputActionValue&)
{
	if (AKineticGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKineticGameMode>() : nullptr)
	{
		GM->RequestReset();
	}
}

void AKineticPlayerController::OnPause(const FInputActionValue&)
{
	if (AKineticGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKineticGameMode>() : nullptr)
	{
		GM->TogglePause();
	}
}

void AKineticPlayerController::OnSlash(const FInputActionValue&)
{
	if (bUIMode)
	{
		return;
	}
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputSlash();
	}
}

void AKineticPlayerController::OnCardAttack(const FInputActionValue&)
{
	if (bUIMode)
	{
		return;
	}
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputCardAttack();
	}
}

void AKineticPlayerController::OnSacrificeStarted(const FInputActionValue&)
{
	if (bUIMode)
	{
		return;
	}
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputSacrificePressed();
	}
}

void AKineticPlayerController::OnSacrificeCompleted(const FInputActionValue&)
{
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputSacrificeReleased();
	}
}

void AKineticPlayerController::OnCycleCard(const FInputActionValue&)
{
	if (bUIMode)
	{
		return;
	}
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputCycleCard(1);
	}
}

void AKineticPlayerController::OnCycleCardWheel(const FInputActionValue& Value)
{
	if (bUIMode)
	{
		return;
	}
	const float V = Value.Get<float>();
	if (FMath::Abs(V) < 0.1f)
	{
		return;
	}
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputCycleCard(V > 0.f ? -1 : 1);
	}
}

void AKineticPlayerController::SetMouseSensitivity(float Value)
{
	MouseSensitivity = FMath::Clamp(Value, KineticTuning::SensitivityMin, KineticTuning::SensitivityMax);
	if (UKineticGameInstance* GI = GetGameInstance<UKineticGameInstance>())
	{
		if (UKineticSaveGame* Save = GI->GetSave())
		{
			Save->SensitivityMultiplier = MouseSensitivity;
			GI->Persist();
		}
	}
}

void AKineticPlayerController::OnChoice(int32 Index)
{
	AKineticGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKineticGameMode>() : nullptr;
	if (GM && GM->GetFlow() == EKineticFlow::Draft)
	{
		GM->SelectUpgrade(Index);
	}
}

void AKineticPlayerController::OnConfirm(const FInputActionValue&)
{
	AKineticGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKineticGameMode>() : nullptr;
	if (!GM)
	{
		return;
	}
	if (GM->GetFlow() == EKineticFlow::MainMenu)
	{
		GM->StartNewRun();
	}
	else if (GM->GetFlow() == EKineticFlow::Paused)
	{
		GM->TogglePause();
	}
}

void AKineticPlayerController::OnThrow(const FInputActionValue&)
{
	if (bUIMode)
	{
		return;
	}
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputThrowKatana();
	}
}

void AKineticPlayerController::OnBlink(const FInputActionValue&)
{
	if (bUIMode)
	{
		return;
	}
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputBlink();
	}
}

void AKineticPlayerController::OnSensoryStarted(const FInputActionValue&)
{
	if (bUIMode)
	{
		return;
	}
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputSensoryPressed();
	}
}

void AKineticPlayerController::OnSensoryCompleted(const FInputActionValue&)
{
	if (AKineticCharacter* Char = GetKineticCharacter())
	{
		Char->InputSensoryReleased();
	}
}
