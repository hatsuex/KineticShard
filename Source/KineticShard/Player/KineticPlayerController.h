// Kinetic Shard - player controller: runtime-built Enhanced Input (no assets), input routing, UI modes.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "KineticPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class AKineticCharacter;
struct FInputActionValue;

UCLASS()
class KINETICSHARD_API AKineticPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AKineticPlayerController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	/** Switches between game-only input (mouse captured) and UI input (cursor shown). */
	void SetUIMode(bool bUI);


	/** Mouse sensitivity multiplier (0.1..10, see KineticTuning). Raw input, no smoothing or acceleration. */
	float MouseSensitivity = 2.f;
	void SetMouseSensitivity(float Value);
	bool IsUIMode() const { return bUIMode; }

protected:
	void BuildInput();
	AKineticCharacter* GetKineticCharacter() const;

	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnJumpStarted(const FInputActionValue& Value);
	void OnJumpCompleted(const FInputActionValue& Value);
	void OnSlideStarted(const FInputActionValue& Value);
	void OnSlideCompleted(const FInputActionValue& Value);
	void OnSlash(const FInputActionValue& Value);
	void OnCardAttack(const FInputActionValue& Value);
	void OnThrow(const FInputActionValue& Value);
	void OnBlink(const FInputActionValue& Value);
	void OnSensoryStarted(const FInputActionValue& Value);
	void OnSensoryCompleted(const FInputActionValue& Value);
	void OnSacrificeStarted(const FInputActionValue& Value);
	void OnSacrificeCompleted(const FInputActionValue& Value);
	void OnCycleCard(const FInputActionValue& Value);
	void OnCycleCardWheel(const FInputActionValue& Value);
	void OnReset(const FInputActionValue& Value);
	void OnPause(const FInputActionValue& Value);

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> GameplayContext;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SlideAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SlashAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CardAttackAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ThrowAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BlinkAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SensoryAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SacrificeAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CycleCardAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CycleWheelAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ResetAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> PauseAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ChoiceActions[3];
	UPROPERTY(Transient) TObjectPtr<UInputAction> ConfirmAction;

	void OnChoice(int32 Index);
	void OnChoice0(const FInputActionValue&) { OnChoice(0); }
	void OnChoice1(const FInputActionValue&) { OnChoice(1); }
	void OnChoice2(const FInputActionValue&) { OnChoice(2); }
	void OnConfirm(const FInputActionValue&);


	bool bUIMode = false;
};
