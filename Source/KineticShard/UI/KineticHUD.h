// Kinetic Shard - HUD. In-game readouts are drawn with Canvas using Slate fonts (crisp at any size);
// main menu / draft / pause screens are a C++ Slate widget tree (SKineticMenus) added to the viewport.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Fonts/SlateFontInfo.h"
#include "KineticHUD.generated.h"

class AKineticGameMode;
class AKineticCharacter;
class SKineticMenus;
class SWidget;
class UTexture2D;

UCLASS()
class KINETICSHARD_API AKineticHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void DrawHUD() override;

protected:
	void DrawGameplay(AKineticGameMode* GM, AKineticCharacter* Char);
	void DrawTimer(AKineticGameMode* GM);
	void DrawEnemyCounter(AKineticGameMode* GM);
	void DrawCrosshair(AKineticCharacter* Char);
	void DrawCards(AKineticCharacter* Char);
	void DrawSpeedAndUpgrades(AKineticCharacter* Char);
	void DrawKatanaAndSensory(AKineticCharacter* Char);
	void DrawBlinkRing(AKineticCharacter* Char);
	void DrawFlowAndStyle(AKineticCharacter* Char);
	void DrawBossBar(AKineticGameMode* GM);
	void DrawVignette(AKineticCharacter* Char, AKineticGameMode* GM);
	void DrawCenterMessages(AKineticGameMode* GM, AKineticCharacter* Char);

	// Helpers (all coordinates in 1080p-reference units, scaled by UIScale)
	FSlateFontInfo Font(int32 Size, bool bBold = true) const;
	FVector2D Measure(const FString& Text, const FSlateFontInfo& InFont) const;
	void Text(const FString& Str, float X, float Y, const FSlateFontInfo& InFont, const FLinearColor& Color, float AlignX = 0.f, bool bShadow = true);
	void Rect(float X, float Y, float W, float H, const FLinearColor& Color);
	void Frame(float X, float Y, float W, float H, float T, const FLinearColor& Color);
	void Line(float X1, float Y1, float X2, float Y2, float T, const FLinearColor& Color);
	UTexture2D* GetTex(const TCHAR* ObjectPath);
	bool DrawTex(UTexture2D* Tex, float X, float Y, float W, float H, const FLinearColor& Tint = FLinearColor::White,
		ESimpleElementBlendMode BlendMode = SE_BLEND_Translucent, float RotDeg = 0.f);
	/** Draws a sub-rectangle of a texture (UV0..UV1) into a screen rect. */
	bool DrawTexUV(UTexture2D* Tex, float X, float Y, float W, float H, const FVector2D& UV0, const FVector2D& UV1,
		const FLinearColor& Tint, ESimpleElementBlendMode BlendMode);
	/** Radial speedlines, drawn only in the outer edge band so the centre of the view stays clear. */
	void DrawEdgeSpeedlines(UTexture2D* Tex, const FLinearColor& Tint);

	/** Big centre instruction shown after every boss phase change / core exposure. */
	void DrawBossGuide(class AArchitectBossEnemy* Boss);
	/** "KILLED BY: ..." banner during the death freeze. */
	void DrawDeathBanner(AKineticGameMode* GM, AKineticCharacter* Char);
	/** Red edge arrows toward off-screen shooters and incoming hostile shots. */
	void DrawThreatArrows(AKineticCharacter* Char);
	/** Optional FPS counter (Settings > SHOW FPS). */
	void DrawFPS();
	float SmoothedFPS = 0.f;
	bool bBossGuideVisible = false;
	bool bBossGuideWasVisible = false;
	double LastFPSSample = 0.0;
	/** ARENA 00 // TRAINING stage card: big key chips + step checklist + flash line. */
	void DrawTraining(AKineticGameMode* GM);
	/** Draws "CTRL + SPACE" style key chips; returns the width used. */
	float DrawKeyChips(const FString& Keys, float X, float Y, float Alpha);
	void Circle(float CX, float CY, float R, float T, const FLinearColor& Color, int32 Segments = 32);
	int32 GuideBossPhase = 0;
	bool bGuideBossExposed = false;
	float GuideStartTime = -100.f;
	FString GuideText;
	float UIScale = 1.f;
	float ScreenW = 1920.f;
	float ScreenH = 1080.f;
	float SmoothSpeed = 0.f;
	float CrossTighten = 0.f;
	float PrevEnemies = -1.f;
	float EnemyPulse = 0.f;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UTexture2D>> HudTextures;

	TSharedPtr<SKineticMenus> Menus;
	TSharedPtr<SWidget> MenusContainer;
};
