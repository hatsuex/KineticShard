// Kinetic Shard - C++ Slate screens: main menu (+ best times), draft (medal + 3 upgrades), pause.
// Visibility and content are driven by attributes reading the game mode every frame.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Styling/SlateTypes.h"
#include "Brushes/SlateColorBrush.h"
#include "UObject/GCObject.h"

class AKineticGameMode;
class AKineticPlayerController;
class UTexture2D;
class UWorld;

FString KineticFormatTime(float Seconds);

class SKineticMenus : public SCompoundWidget, public FGCObject
{
public:
	SLATE_BEGIN_ARGS(SKineticMenus) {}
		SLATE_ARGUMENT(UWorld*, OwningWorld)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	// FGCObject: keep every UTexture2D referenced by Slate image brushes alive across GC cycles.
	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
	virtual FString GetReferencerName() const override { return TEXT("SKineticMenus"); }

private:
	AKineticGameMode* GetGM() const;
	AKineticPlayerController* GetPC() const;
	bool IsFlow(uint8 Flow) const;

	const FSlateBrush* GetImageBrush(const TCHAR* ObjectPath, const FVector2D& Size);
	const FSlateBrush* GetBoxBrush(const TCHAR* ObjectPath, const FVector2D& Size, const FMargin& Margin, const FLinearColor& Tint = FLinearColor::White);

	TSharedRef<SWidget> BuildMainMenu();
	TSharedRef<SWidget> BuildBestTimes();
	TSharedRef<SWidget> BuildDraft();
	TSharedRef<SWidget> BuildDraftCard(int32 Index);
	TSharedRef<SWidget> BuildPause();
	/** Pause-menu key -> action table, read at a glance. */
	TSharedRef<SWidget> BuildControlsTable();
	TSharedRef<SWidget> MenuButton(const TAttribute<FText>& Label, const FText& Key, TFunction<void()> OnClick);
	/** Labelled 0..1 slider row: Get/Set work in slider space; changes apply live, release persists the save. */
	TSharedRef<SWidget> SettingSlider(TFunction<FString()> Label, TFunction<float()> Get01, TFunction<void(float)> Set01, TFunction<void()> ResetDefault);
	TSharedRef<SWidget> BuildSettingsColumn();
	class UKineticSaveGame* GetSave() const;
	void ApplySettings(bool bPersist) const;

	FSlateFontInfo Font(int32 Size, const char* Style = "Bold") const;

	TWeakObjectPtr<UWorld> World;

	FButtonStyle MenuButtonStyle;
	FButtonStyle CardButtonStyle;
	FSlateColorBrush PanelBrush = FSlateColorBrush(FLinearColor(0.012f, 0.014f, 0.017f, 0.9f));
	FSlateColorBrush ScrimBrush = FSlateColorBrush(FLinearColor(0.f, 0.f, 0.f, 0.55f));
	FSlateColorBrush WhiteBrush = FSlateColorBrush(FLinearColor::White);

	const FSlateBrush* Panel9SliceBrush = nullptr;
	const FSlateBrush* LogoBrush = nullptr;
	const FSlateBrush* KeyArtBrush = nullptr;
	bool bShowKeyArtBackdrop = false;

	TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	TMap<FName, TSharedPtr<FSlateBrush>> CachedBrushes;
};
