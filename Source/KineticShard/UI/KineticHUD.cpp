#include "UI/KineticHUD.h"
#include "Enemies/ArchitectBossEnemy.h"
#include "EngineUtils.h"
#include "UI/KineticMenus.h"
#include "Core/KineticGameMode.h"
#include "Core/KineticGameInstance.h"
#include "Core/KineticSaveGame.h"
#include "Core/KineticTimeSubsystem.h"
#include "Core/KineticVisuals.h"
#include "Core/KineticTuning.h"
#include "Arena/ArenaManager.h"
#include "Arena/GrappleAnchorActor.h"
#include "Arena/BlinkAnchorActor.h"
#include "Arena/TrainingDirector.h"
#include "Cards/ProjectileActor.h"
#include "Enemies/BaseEnemy.h"
#include "Player/KineticCharacter.h"
#include "Player/ThrownKatanaActor.h"
#include "Player/KineticMovementComponent.h"
#include "Player/FirstPersonKatanaComponent.h"
#include "Cards/CardInventoryComponent.h"
#include "Cards/ShardCardData.h"
#include "Roguelike/UpgradeManagerComponent.h"
#include "Roguelike/UpgradeData.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "CanvasItem.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SWeakWidget.h"
#include "EngineUtils.h"
#include "Misc/App.h"

namespace
{
	const FLinearColor HudWhite(0.92f, 0.95f, 0.97f, 1.f);
	const FLinearColor HudDim(0.55f, 0.6f, 0.64f, 1.f);
	const FLinearColor HudPanel(0.015f, 0.017f, 0.02f, 0.78f);
	const FLinearColor HudLine(0.3f, 0.34f, 0.38f, 0.6f);
	const FLinearColor HudCyan(0.2f, 0.95f, 1.f, 1.f);
	const FLinearColor HudRed(1.f, 0.16f, 0.12f, 1.f);
	const FLinearColor HudGold(1.f, 0.78f, 0.25f, 1.f);

	FString FormatTime(float Seconds)
	{
		Seconds = FMath::Max(0.f, Seconds);
		const int32 Min = FMath::FloorToInt(Seconds / 60.f);
		const float Sec = Seconds - Min * 60.f;
		const int32 S = FMath::FloorToInt(Sec);
		const int32 Cs = FMath::Clamp(FMath::FloorToInt((Sec - S) * 100.f), 0, 99);
		return FString::Printf(TEXT("%02d:%02d.%02d"), Min, S, Cs);
	}
}

FString KineticFormatTime(float Seconds)
{
	return FormatTime(Seconds);
}

void AKineticHUD::BeginPlay()
{
	Super::BeginPlay();
	// Pre-load HUD, reticle, card, medal, upgrade and screen overlay textures so frame 1 is always full-res.
	static const TCHAR* PreloadHUD[] = {
		TEXT("/Game/UI/Icons/Frames/T_UI_HUD_SlotFrame.T_UI_HUD_SlotFrame"),
		TEXT("/Game/UI/Icons/Frames/T_UI_SensoryBoost_Vignette.T_UI_SensoryBoost_Vignette"),
		TEXT("/Game/UI/Icons/Frames/T_UI_DamageFlash_Vignette.T_UI_DamageFlash_Vignette"),
		TEXT("/Game/VFX/Textures/T_VFX_Speedlines_Radial.T_VFX_Speedlines_Radial"),
		TEXT("/Game/UI/Icons/HUD/IC_Crosshair_Default.IC_Crosshair_Default"),
		TEXT("/Game/UI/Icons/HUD/IC_Crosshair_Unarmed.IC_Crosshair_Unarmed"),
		TEXT("/Game/UI/Icons/HUD/IC_Crosshair_BlinkTarget.IC_Crosshair_BlinkTarget"),
		TEXT("/Game/UI/Icons/HUD/IC_Crosshair_Hitmarker.IC_Crosshair_Hitmarker"),
		TEXT("/Game/UI/Icons/HUD/IC_Crosshair_Killmarker.IC_Crosshair_Killmarker"),
		TEXT("/Game/UI/Icons/HUD/IC_HUD_Unarmed.IC_HUD_Unarmed"),
		TEXT("/Game/UI/Icons/HUD/IC_HUD_BlinkReady.IC_HUD_BlinkReady"),
		TEXT("/Game/UI/Icons/HUD/IC_HUD_SensoryBoost.IC_HUD_SensoryBoost"),
		TEXT("/Game/UI/Icons/HUD/IC_HUD_PerfectDeflect.IC_HUD_PerfectDeflect"),
		TEXT("/Game/UI/Icons/HUD/IC_HUD_FlowBadge.IC_HUD_FlowBadge"),
	};
	for (const TCHAR* Path : PreloadHUD)
	{
		GetTex(Path);
	}
	for (ECardType C : { ECardType::Kunai, ECardType::Scatter, ECardType::Surge, ECardType::Tether, ECardType::Prism, ECardType::Vortex })
	{
		GetTex(KineticVisuals::CardIconPath(C));
	}
	for (EMedal M : { EMedal::Bronze, EMedal::Silver, EMedal::Gold, EMedal::Ace })
	{
		GetTex(KineticVisuals::MedalIconPath(M));
	}
	for (int32 u = 0; u < Upgrades::Num; ++u)
	{
		GetTex(KineticVisuals::UpgradeIconPath(static_cast<EUpgradeId>(u)));
	}
	if (GEngine && GEngine->GameViewport)
	{
		Menus = SNew(SKineticMenus).OwningWorld(GetWorld());
		MenusContainer = SNew(SWeakWidget).PossiblyNullContent(Menus);
		GEngine->GameViewport->AddViewportWidgetContent(MenusContainer.ToSharedRef(), 10);
	}
}

void AKineticHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GEngine && GEngine->GameViewport && MenusContainer.IsValid())
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(MenusContainer.ToSharedRef());
	}
	MenusContainer.Reset();
	Menus.Reset();
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------
// Primitive helpers
// ---------------------------------------------------------------------------------------------------------
FSlateFontInfo AKineticHUD::Font(int32 Size, bool bBold) const
{
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FMath::Max(6, FMath::RoundToInt(Size * UIScale)));
}

FVector2D AKineticHUD::Measure(const FString& Str, const FSlateFontInfo& InFont) const
{
	if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer())
	{
		return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Str, InFont);
	}
	return FVector2D(Str.Len() * InFont.Size * 0.6f, InFont.Size * 1.3f);
}

void AKineticHUD::Text(const FString& Str, float X, float Y, const FSlateFontInfo& InFont, const FLinearColor& Color, float AlignX, bool bShadow)
{
	if (!Canvas || Str.IsEmpty())
	{
		return;
	}
	float PX = X * UIScale;
	if (AlignX != 0.f)
	{
		PX -= Measure(Str, InFont).X * AlignX;
	}
	FCanvasTextItem Item(FVector2D(PX, Y * UIScale), FText::FromString(Str), InFont, Color);
	// The Slate-font path still requires a runtime-cache UFont to be set (engine Roboto is one).
	if (!Item.Font && GEngine)
	{
		Item.Font = GEngine->GetMediumFont();
	}
	if (bShadow)
	{
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.75f * Color.A), FVector2D(2.f, 2.f));
	}
	Canvas->DrawItem(Item);
}

void AKineticHUD::Rect(float X, float Y, float W, float H, const FLinearColor& Color)
{
	if (!Canvas || Color.A <= 0.001f)
	{
		return;
	}
	FCanvasTileItem Tile(FVector2D(X * UIScale, Y * UIScale), FVector2D(W * UIScale, H * UIScale), Color);
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tile);
}

void AKineticHUD::Frame(float X, float Y, float W, float H, float T, const FLinearColor& Color)
{
	Rect(X, Y, W, T, Color);
	Rect(X, Y + H - T, W, T, Color);
	Rect(X, Y + T, T, H - 2.f * T, Color);
	Rect(X + W - T, Y + T, T, H - 2.f * T, Color);
}

void AKineticHUD::Line(float X1, float Y1, float X2, float Y2, float T, const FLinearColor& Color)
{
	if (!Canvas || Color.A <= 0.001f)
	{
		return;
	}
	// Rotated tile instead of FCanvasLineItem: respects alpha (line items ignore it).
	const FVector2D A(X1 * UIScale, Y1 * UIScale);
	const FVector2D B(X2 * UIScale, Y2 * UIScale);
	const FVector2D D = B - A;
	const float Len = D.Size();
	if (Len < 0.5f)
	{
		return;
	}
	const float Thick = FMath::Max(1.f, T * UIScale);
	const float AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	FCanvasTileItem Tile(A - FVector2D(0.f, Thick * 0.5f), FVector2D(Len, Thick), Color);
	Tile.Rotation = FRotator(0.f, AngleDeg, 0.f);
	Tile.PivotPoint = FVector2D(0.f, 0.5f);
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tile);
}

UTexture2D* AKineticHUD::GetTex(const TCHAR* ObjectPath)
{
	if (!ObjectPath || !*ObjectPath)
	{
		return nullptr;
	}
	const FName Key(ObjectPath);
	if (TObjectPtr<UTexture2D>* Found = HudTextures.Find(Key))
	{
		return Found->Get();
	}
	UTexture2D* Tex = KineticVisuals::GetTexture(ObjectPath);
	HudTextures.Add(Key, Tex);
	return Tex;
}

bool AKineticHUD::DrawTex(UTexture2D* Tex, float X, float Y, float W, float H, const FLinearColor& Tint,
	ESimpleElementBlendMode BlendMode, float RotDeg)
{
	if (!Canvas || !IsValid(Tex) || !Tex->GetResource() || Tint.A <= 0.001f)
	{
		return false;
	}
	FCanvasTileItem Tile(FVector2D(X * UIScale, Y * UIScale), Tex->GetResource(), FVector2D(W * UIScale, H * UIScale), Tint);
	Tile.BlendMode = BlendMode;
	if (!FMath::IsNearlyZero(RotDeg))
	{
		Tile.Rotation = FRotator(0.f, RotDeg, 0.f);
		Tile.PivotPoint = FVector2D(0.5f, 0.5f);
	}
	Canvas->DrawItem(Tile);
	return true;
}

bool AKineticHUD::DrawTexUV(UTexture2D* Tex, float X, float Y, float W, float H, const FVector2D& UV0, const FVector2D& UV1,
	const FLinearColor& Tint, ESimpleElementBlendMode BlendMode)
{
	if (!Canvas || !IsValid(Tex) || !Tex->GetResource() || Tint.A <= 0.001f || W <= 0.f || H <= 0.f)
	{
		return false;
	}
	FCanvasTileItem Tile(FVector2D(X * UIScale, Y * UIScale), Tex->GetResource(), FVector2D(W * UIScale, H * UIScale), UV0, UV1, Tint);
	Tile.BlendMode = BlendMode;
	Canvas->DrawItem(Tile);
	return true;
}

void AKineticHUD::DrawEdgeSpeedlines(UTexture2D* Tex, const FLinearColor& Tint)
{
	// A frame of four trapezoids sampling the full-screen radial texture: full strength at the screen edge,
	// fading to nothing at the inner edge of the band (additive: black = invisible), so the centre stays clear.
	if (!Canvas || !IsValid(Tex) || !Tex->GetResource())
	{
		return;
	}
	const float B = KineticTuning::SpeedlineEdgeBand;
	const FVector2D Sz(ScreenW * UIScale, ScreenH * UIScale);
	const FVector2D O[4] = { FVector2D(0.f, 0.f), FVector2D(1.f, 0.f), FVector2D(1.f, 1.f), FVector2D(0.f, 1.f) };
	const FVector2D I[4] = { FVector2D(B, B), FVector2D(1.f - B, B), FVector2D(1.f - B, 1.f - B), FVector2D(B, 1.f - B) };
	const FLinearColor Inner(0.f, 0.f, 0.f, 0.f);
	TArray<FCanvasUVTri> Tris;
	Tris.Reserve(8);
	auto Tri = [&](const FVector2D& A, const FLinearColor& CA, const FVector2D& Bv, const FLinearColor& CB, const FVector2D& C, const FLinearColor& CC)
	{
		FCanvasUVTri T;
		T.V0_Pos = A * Sz; T.V0_UV = A; T.V0_Color = CA;
		T.V1_Pos = Bv * Sz; T.V1_UV = Bv; T.V1_Color = CB;
		T.V2_Pos = C * Sz; T.V2_UV = C; T.V2_Color = CC;
		Tris.Add(T);
	};
	for (int32 i = 0; i < 4; ++i)
	{
		const int32 j = (i + 1) % 4;
		Tri(O[i], Tint, O[j], Tint, I[j], Inner);
		Tri(O[i], Tint, I[j], Inner, I[i], Inner);
	}
	FCanvasTriangleItem Item(Tris, Tex->GetResource());
	Item.BlendMode = SE_BLEND_Additive;
	Canvas->DrawItem(Item);
}

// ---------------------------------------------------------------------------------------------------------
void AKineticHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	UIScale = Canvas->ClipY / 1080.f;
	bBossGuideWasVisible = bBossGuideVisible; // last frame (the announcement is drawn before the boss bar)
	bBossGuideVisible = false;
	ScreenW = Canvas->ClipX / UIScale;
	ScreenH = 1080.f;

	AKineticGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AKineticGameMode>() : nullptr;
	AKineticCharacter* Char = Cast<AKineticCharacter>(GetOwningPawn());
	if (!GM || !IsValid(Char))
	{
		return;
	}
	const EKineticFlow Flow = GM->GetFlow();
	if (Flow == EKineticFlow::Playing || Flow == EKineticFlow::Dying || Flow == EKineticFlow::Paused)
	{
		DrawGameplay(GM, Char);
	}
	DrawFPS();
}

void AKineticHUD::DrawGameplay(AKineticGameMode* GM, AKineticCharacter* Char)
{
	DrawVignette(Char, GM);
	if (GM->GetFlow() != EKineticFlow::Paused)
	{
		DrawTimer(GM);
	}
	if (!GM->GetTraining())
	{
		DrawEnemyCounter(GM);
	}
	DrawCards(Char);
	DrawSpeedAndUpgrades(Char);
	DrawKatanaAndSensory(Char);
	DrawBlinkRing(Char);
	DrawFlowAndStyle(Char);
	DrawBossBar(GM);
	DrawTraining(GM);
	if (GM->GetFlow() != EKineticFlow::Paused)
	{
		DrawCrosshair(Char);
		if (Char->IsAlive())
		{
			DrawThreatArrows(Char);
		}
		if (Char->IsAlive())
		{
			DrawCenterMessages(GM, Char);
		}
	}
	if (GM->GetFlow() == EKineticFlow::Dying || !Char->IsAlive())
	{
		UTexture2D* DamageVig = GetTex(TEXT("/Game/UI/Icons/Frames/T_UI_DamageFlash_Vignette.T_UI_DamageFlash_Vignette"));
		if (!DrawTex(DamageVig, 0.f, 0.f, ScreenW, ScreenH, FLinearColor(1.f, 1.f, 1.f, 0.85f)))
		{
			Rect(0.f, 0.f, ScreenW, ScreenH, FLinearColor(0.55f, 0.02f, 0.02f, 0.35f));
		}
		DrawDeathBanner(GM, Char);
	}
}

void AKineticHUD::DrawTimer(AKineticGameMode* GM)
{
	AArenaManager* Arena = GM->GetArena();
	if (!IsValid(Arena))
	{
		return;
	}
	const FArenaLayout* Layout = Arena->GetLayout();
	const float CX = ScreenW * 0.5f;
	const float T = Arena->GetArenaTime();

	Rect(CX - 170.f, 26.f, 340.f, 2.f, HudLine);
	const FLinearColor TimerColor = Arena->IsTimerRunning() ? HudWhite : HudDim;
	Text(FormatTime(T), CX, 34.f, Font(40), TimerColor, 0.5f);
	Text(FString::Printf(TEXT("ARENA %02d   //   %s"), GM->GetRunArenaNumber(), Layout ? *Layout->Name : TEXT("")), CX, 98.f, Font(13), HudDim, 0.5f);

	if (Layout)
	{
		// Next medal still within reach.
		struct FTarget { EMedal Medal; float Time; };
		const FTarget Targets[3] = { { EMedal::Ace, Layout->AceTime }, { EMedal::Gold, Layout->GoldTime }, { EMedal::Silver, Layout->SilverTime } };
		const FTarget* Next = nullptr;
		for (const FTarget& Tg : Targets)
		{
			if (T <= Tg.Time)
			{
				Next = &Tg;
				break;
			}
		}
		if (Next)
		{
			const FLinearColor MC = KineticMedals::Color(Next->Medal);
			const FString MedalStr = FString::Printf(TEXT("%s  %s"), KineticMedals::Name(Next->Medal), *FormatTime(Next->Time));
			const float MedalTextW = Measure(MedalStr, Font(12)).X / UIScale;
			UTexture2D* MedalIcon = GetTex(KineticVisuals::MedalIconPath(Next->Medal));
			if (MedalIcon)
			{
				DrawTex(MedalIcon, CX - MedalTextW * 0.5f - 26.f, 118.f, 22.f, 22.f);
				Text(MedalStr, CX + 10.f, 122.f, Font(12), MC, 0.5f);
			}
			else
			{
				Text(MedalStr, CX, 122.f, Font(12), MC, 0.5f);
			}
			const float Frac = FMath::Clamp(1.f - T / FMath::Max(Next->Time, 0.01f), 0.f, 1.f);
			Rect(CX - 80.f, 146.f, 160.f, 3.f, FLinearColor(1.f, 1.f, 1.f, 0.12f));
			Rect(CX - 80.f, 146.f, 160.f * Frac, 3.f, MC);
		}
		else
		{
			if (UTexture2D* BronzeIcon = GetTex(KineticVisuals::MedalIconPath(EMedal::Bronze)))
			{
				DrawTex(BronzeIcon, CX - 56.f, 118.f, 22.f, 22.f);
				Text(TEXT("BRONZE"), CX + 8.f, 122.f, Font(12), KineticMedals::Color(EMedal::Bronze), 0.5f);
			}
			else
			{
				Text(TEXT("BRONZE"), CX, 122.f, Font(12), KineticMedals::Color(EMedal::Bronze), 0.5f);
			}
		}
	}
	if (Arena->GetLoop() > 0)
	{
		Text(FString::Printf(TEXT("LOOP %d   THREAT x%.2f"), Arena->GetLoop(), Arena->GetDifficulty()), CX, 156.f, Font(11), HudRed, 0.5f);
	}
}

void AKineticHUD::DrawEnemyCounter(AKineticGameMode* GM)
{
	AArenaManager* Arena = GM->GetArena();
	if (!IsValid(Arena))
	{
		return;
	}
	const float Real = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);
	const int32 Alive = Arena->GetAliveEnemies();
	if (PrevEnemies >= 0.f && Alive < PrevEnemies)
	{
		EnemyPulse = 1.f;
	}
	PrevEnemies = Alive;
	EnemyPulse = FMath::Max(0.f, EnemyPulse - Real * 3.f);

	const float X = ScreenW - 60.f;
	const bool bOpen = Arena->IsPortalOpen();
	Text(TEXT("HOSTILES"), X, 36.f, Font(12), HudDim, 1.f);
	const FLinearColor NumColor = FMath::Lerp(bOpen ? HudGold : HudWhite, HudRed, EnemyPulse);
	Text(FString::Printf(TEXT("%d / %d"), Alive, Arena->GetTotalEnemies()), X, 54.f, Font(30 + FMath::RoundToInt(EnemyPulse * 6.f)), NumColor, 1.f);

	// Pips
	const int32 Total = FMath::Min(Arena->GetTotalEnemies(), 24);
	for (int32 i = 0; i < Total; ++i)
	{
		const bool bDead = i >= Alive;
		Rect(X - (i + 1) * 13.f, 102.f, 9.f, 9.f, bDead ? FLinearColor(1.f, 1.f, 1.f, 0.12f) : HudRed);
	}
	Text(bOpen ? TEXT("PORTAL OPEN") : TEXT("PORTAL SEALED"), X, 120.f, Font(12), bOpen ? KineticPalette::PortalOpen : KineticPalette::PortalLocked, 1.f);
}

void AKineticHUD::DrawCrosshair(AKineticCharacter* Char)
{
	const UWorld* World = GetWorld();
	const float RealNow = World ? World->GetRealTimeSeconds() : 0.f;
	const float Real = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);
	const float CX = ScreenW * 0.5f;
	const float CY = ScreenH * 0.5f;
	UFirstPersonKatanaComponent* Katana = Char->GetKatana();
	const bool bArmed = Char->IsKatanaInHand();
	const AThrownKatanaActor* Thrown = Char->GetThrownKatana();
	const bool bBlinkTarget = !bArmed && Thrown && Thrown->IsStuck() && Char->GetBlinkCharges() > 0;
	const bool bInRange = IsValid(Katana) && Katana->IsEnemyInRange();
	const bool bDeflect = IsValid(Katana) && Katana->IsDeflectableShotNear();
	CrossTighten = FMath::FInterpTo(CrossTighten, bInRange ? 1.f : 0.f, Real, 18.f);

	const TCHAR* CrossPath = bBlinkTarget
		? TEXT("/Game/UI/Icons/HUD/IC_Crosshair_BlinkTarget.IC_Crosshair_BlinkTarget")
		: (bArmed
			? TEXT("/Game/UI/Icons/HUD/IC_Crosshair_Default.IC_Crosshair_Default")
			: TEXT("/Game/UI/Icons/HUD/IC_Crosshair_Unarmed.IC_Crosshair_Unarmed"));
	UTexture2D* CrossTex = GetTex(CrossPath);
	if (CrossTex)
	{
		const float Sz = bBlinkTarget
			? (50.f + 4.f * FMath::Sin(RealNow * 10.f))
			: (bArmed ? FMath::Lerp(44.f, 36.f, CrossTighten) : 46.f);
		const FLinearColor Tint = bBlinkTarget
			? FLinearColor(0.35f, 1.f, 1.f, 0.95f)
			: (bInRange ? HudCyan : FLinearColor(1.f, 1.f, 1.f, 0.92f));
		DrawTex(CrossTex, CX - Sz * 0.5f, CY - Sz * 0.5f, Sz, Sz, Tint);
	}
	else
	{
		const float Gap = FMath::Lerp(16.f, 9.f, CrossTighten);
		const float Len = FMath::Lerp(9.f, 12.f, CrossTighten);
		const FLinearColor C = bInRange ? HudCyan : FLinearColor(1.f, 1.f, 1.f, 0.85f);
		Rect(CX - 1.5f, CY - 1.5f, 3.f, 3.f, C);
		Rect(CX - Gap - Len, CY - 1.f, Len, 2.f, C);
		Rect(CX + Gap, CY - 1.f, Len, 2.f, C);
		Rect(CX - 1.f, CY + Gap, 2.f, Len, C);
	}

	// Hitmarker / Killmarker reticle feedback overlays
	const float SinceKill = RealNow - Char->GetLastKillRealTime();
	const float SinceHit = RealNow - Char->GetLastHitRealTime();
	if (SinceKill >= 0.f && SinceKill < 0.24f)
	{
		const float A = 1.f - SinceKill / 0.24f;
		const float Sz = FMath::Lerp(58.f, 44.f, SinceKill / 0.24f);
		DrawTex(GetTex(TEXT("/Game/UI/Icons/HUD/IC_Crosshair_Killmarker.IC_Crosshair_Killmarker")),
			CX - Sz * 0.5f, CY - Sz * 0.5f, Sz, Sz, FLinearColor(1.f, 1.f, 1.f, A));
	}
	else if (SinceHit >= 0.f && SinceHit < 0.16f)
	{
		const float A = 1.f - SinceHit / 0.16f;
		const float Sz = FMath::Lerp(48.f, 38.f, SinceHit / 0.16f);
		DrawTex(GetTex(TEXT("/Game/UI/Icons/HUD/IC_Crosshair_Hitmarker.IC_Crosshair_Hitmarker")),
			CX - Sz * 0.5f, CY - Sz * 0.5f, Sz, Sz, FLinearColor(1.f, 1.f, 1.f, A));
	}
	if (bInRange)
	{
		// Bracket = "slash will connect"
		const float B = 30.f;
		Line(CX - B, CY - B + 10.f, CX - B, CY - B, 2.f, HudCyan);
		Line(CX - B, CY - B, CX - B + 10.f, CY - B, 2.f, HudCyan);
		Line(CX + B, CY - B + 10.f, CX + B, CY - B, 2.f, HudCyan);
		Line(CX + B, CY - B, CX + B - 10.f, CY - B, 2.f, HudCyan);
		Line(CX - B, CY + B - 10.f, CX - B, CY + B, 2.f, HudCyan);
		Line(CX - B, CY + B, CX - B + 10.f, CY + B, 2.f, HudCyan);
		Line(CX + B, CY + B - 10.f, CX + B, CY + B, 2.f, HudCyan);
		Line(CX + B, CY + B, CX + B - 10.f, CY + B, 2.f, HudCyan);
	}
	if (bDeflect)
	{
		const float Pulse = 0.6f + 0.4f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 30.f);
		const float R = 44.f;
		const int32 Seg = 16;
		for (int32 i = 0; i < Seg; i += 2)
		{
			const float A0 = i * 2.f * PI / Seg;
			const float A1 = (i + 1) * 2.f * PI / Seg;
			Line(CX + FMath::Cos(A0) * R, CY + FMath::Sin(A0) * R, CX + FMath::Cos(A1) * R, CY + FMath::Sin(A1) * R, 3.f, FLinearColor(1.f, 0.3f, 0.15f, Pulse));
		}
		Text(TEXT("DEFLECT  [LMB]"), CX, CY + 54.f, Font(12), FLinearColor(1.f, 0.4f, 0.2f, Pulse), 0.5f);
	}

	// Grapple target marker (Tether active)
	if (UCardInventoryComponent* Cards = Char->GetCards())
	{
		if (Cards->GetActiveCard() == ECardType::Tether)
		{
			for (TActorIterator<AGrappleAnchorActor> It(GetWorld()); It; ++It)
			{
				if (It->IsTargeted())
				{
					FVector2D S;
					if (GetOwningPlayerController() && GetOwningPlayerController()->ProjectWorldLocationToScreen(It->GetActorLocation(), S))
					{
						const float SX = S.X / UIScale;
						const float SY = S.Y / UIScale;
						const float D = 26.f;
						Line(SX, SY - D, SX + D, SY, 2.5f, KineticPalette::Grapple);
						Line(SX + D, SY, SX, SY + D, 2.5f, KineticPalette::Grapple);
						Line(SX, SY + D, SX - D, SY, 2.5f, KineticPalette::Grapple);
						Line(SX - D, SY, SX, SY - D, 2.5f, KineticPalette::Grapple);
						Text(TEXT("ZIP [RMB]"), SX, SY + D + 6.f, Font(11), KineticPalette::Grapple, 0.5f);
					}
					break;
				}
			}
		}
	}
}

void AKineticHUD::DrawCards(AKineticCharacter* Char)
{
	UCardInventoryComponent* Cards = Char->GetCards();
	if (!IsValid(Cards))
	{
		return;
	}
	const TArray<ECardType>& Slots = Cards->GetSlots();
	const int32 MaxSlots = Cards->GetMaxSlots();
	const int32 Active = Cards->GetActiveIndex();
	const float Now = GetWorld()->GetTimeSeconds();
	const float UseFlash = FMath::Clamp(1.f - (Now - Cards->GetLastUseTime()) / 0.25f, 0.f, 1.f);

	const float W = 112.f;
	const float H = 150.f;
	const float Gap = 14.f;
	const float Right = ScreenW - 50.f;
	const float Bottom = ScreenH - 46.f;

	UTexture2D* SlotFrameTex = GetTex(TEXT("/Game/UI/Icons/Frames/T_UI_HUD_SlotFrame.T_UI_HUD_SlotFrame"));
	for (int32 i = MaxSlots - 1; i >= 0; --i)
	{
		const int32 FromRight = MaxSlots - 1 - i;
		const bool bIsActive = (i == Active) && Slots.IsValidIndex(i);
		const float SW = bIsActive ? W * 1.18f : W;
		const float SH = bIsActive ? H * 1.18f : H;
		float X = Right - SW;
		for (int32 k = MaxSlots - 1; k > i; --k)
		{
			const bool bKActive = (k == Active) && Slots.IsValidIndex(k);
			X -= (bKActive ? W * 1.18f : W) + Gap;
		}
		const float Y = Bottom - SH;
		(void)FromRight;

		if (!Slots.IsValidIndex(i))
		{
			if (!DrawTex(SlotFrameTex, X, Y, SW, SH, FLinearColor(0.65f, 0.72f, 0.8f, 0.4f)))
			{
				Rect(X, Y, SW, SH, FLinearColor(0.f, 0.f, 0.f, 0.35f));
				Frame(X, Y, SW, SH, 1.5f, FLinearColor(1.f, 1.f, 1.f, 0.14f));
			}
			Text(TEXT("EMPTY"), X + SW * 0.5f, Y + SH * 0.5f - 9.f, Font(11), FLinearColor(1.f, 1.f, 1.f, 0.25f), 0.5f, false);
			continue;
		}
		const FShardCardInfo Info = ShardCards::Get(Slots[i]);
		const FLinearColor CC = Info.Color;
		if (SlotFrameTex)
		{
			const FLinearColor FrameTint = bIsActive
				? FLinearColor(FMath::Lerp(1.f, CC.R, 0.45f), FMath::Lerp(1.f, CC.G, 0.45f), FMath::Lerp(1.f, CC.B, 0.45f), 0.96f)
				: FLinearColor(0.75f, 0.8f, 0.85f, 0.72f);
			DrawTex(SlotFrameTex, X, Y, SW, SH, FrameTint);
			Rect(X + 10.f, Y + 3.f, SW - 20.f, 4.f, CC);
		}
		else
		{
			Rect(X, Y, SW, SH, HudPanel);
			Rect(X, Y, SW, 6.f, CC);
			Frame(X, Y, SW, SH, bIsActive ? 2.5f : 1.f, bIsActive ? CC : FLinearColor(CC.R, CC.G, CC.B, 0.35f));
		}
		if (bIsActive && UseFlash > 0.f)
		{
			Rect(X, Y, SW, SH, FLinearColor(CC.R, CC.G, CC.B, 0.35f * UseFlash));
		}
		UTexture2D* CardIcon = GetTex(KineticVisuals::CardIconPath(Slots[i]));
		const float IconSz = bIsActive ? 74.f : 58.f;
		if (!DrawTex(CardIcon, X + (SW - IconSz) * 0.5f, Y + SH * 0.17f, IconSz, IconSz, FLinearColor(1.f, 1.f, 1.f, bIsActive ? 1.f : 0.75f)))
		{
			Text(Info.Glyph, X + SW * 0.5f, Y + SH * 0.24f, Font(bIsActive ? 38 : 30), CC, 0.5f);
		}
		Text(Info.Name, X + SW * 0.5f, Y + SH - 36.f, Font(bIsActive ? 14 : 12), bIsActive ? HudWhite : HudDim, 0.5f);
		Text(FString::Printf(TEXT("%d"), i + 1), X + 10.f, Y + 12.f, Font(10), HudDim, 0.f, false);
	}

	// Active card verbs + key hints above the slots
	const float HintY = Bottom - H * 1.18f - 64.f;
	if (Slots.IsValidIndex(Active))
	{
		const FShardCardInfo Info = ShardCards::Get(Slots[Active]);
		Text(FString::Printf(TEXT("[F]  %s"), Info.AttackName), Right, HintY, Font(13), HudWhite, 1.f);
		Text(FString::Printf(TEXT("[RMB]  %s"), Info.SacrificeName), Right, HintY + 22.f, Font(13), Info.Color, 1.f);
		if (Slots.Num() > 1)
		{
			Text(TEXT("[Q / WHEEL]  SWITCH"), Right, HintY - 22.f, Font(11), HudDim, 1.f);
		}
	}
	else
	{
		Text(TEXT("NO SOUL CARD  //  KATANA ONLY"), Right, HintY + 22.f, Font(12), HudDim, 1.f);
	}

	// Feedback text (SLOTS FULL, VAMPIRE SHARD...)
	const float FbAge = Cards->GetFeedbackAge();
	if (FbAge < 1.4f && !Cards->GetFeedback().IsEmpty())
	{
		const float A = FMath::Clamp(1.4f - FbAge, 0.f, 1.f);
		Text(Cards->GetFeedback(), ScreenW * 0.5f, ScreenH * 0.5f + 90.f, Font(16), FLinearColor(1.f, 0.85f, 0.4f, A), 0.5f);
	}
}

void AKineticHUD::DrawSpeedAndUpgrades(AKineticCharacter* Char)
{
	const float Real = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);
	SmoothSpeed = FMath::FInterpTo(SmoothSpeed, Char->GetHorizontalSpeed(), Real, 10.f);
	const float Kmh = SmoothSpeed * 0.036f;
	const float X = 50.f;
	const float Bottom = ScreenH - 46.f;

	const float Frac = FMath::Clamp(SmoothSpeed / 2800.f, 0.f, 1.f);
	const FLinearColor SpeedColor = FMath::Lerp(HudWhite, HudCyan, FMath::Clamp((SmoothSpeed - 1100.f) / 900.f, 0.f, 1.f));
	Text(FString::Printf(TEXT("%03d"), FMath::RoundToInt(Kmh)), X, Bottom - 66.f, Font(36), SpeedColor);
	Text(TEXT("KM/H"), X + 92.f, Bottom - 44.f, Font(11), HudDim);
	// Segmented bar
	const int32 Segs = 24;
	for (int32 i = 0; i < Segs; ++i)
	{
		const bool bOn = (i + 0.5f) / Segs <= Frac;
		Rect(X + i * 11.f, Bottom - 12.f, 8.f, 12.f, bOn ? SpeedColor : FLinearColor(1.f, 1.f, 1.f, 0.1f));
	}

	UKineticMovementComponent* Move = Char->GetKineticMovement();
	FString State;
	if (Char->IsZipping()) { State = TEXT("ZIP"); }
	else if (Char->IsSlamming()) { State = TEXT("SLAM"); }
	else if (IsValid(Move) && Move->IsWallRunning()) { State = TEXT("WALLRUN"); }
	else if (IsValid(Move) && Move->IsSliding()) { State = TEXT("SLIDE"); }
	else if (IsValid(Move) && Move->IsFalling()) { State = TEXT("AIR"); }
	if (!State.IsEmpty())
	{
		Text(State, X + 150.f, Bottom - 44.f, Font(11), HudCyan);
	}

	// Upgrades row
	UUpgradeManagerComponent* Up = Char->GetUpgrades();
	if (!IsValid(Up))
	{
		return;
	}
	const TArray<uint8>& Owned = Up->GetOwned();
	const float IY = Bottom - 128.f;
	UTexture2D* UpgFrame = GetTex(TEXT("/Game/UI/Icons/Frames/T_UI_HUD_SlotFrame.T_UI_HUD_SlotFrame"));
	for (int32 i = 0; i < Owned.Num(); ++i)
	{
		const EUpgradeId UpgId = static_cast<EUpgradeId>(FMath::Min<int32>(Owned[i], Upgrades::Num - 1));
		const FUpgradeDef& Def = Upgrades::Get(UpgId);
		const float IX = X + (i % 8) * 44.f;
		const float RY = IY - (i / 8) * 44.f;
		FLinearColor C = Def.Color;
		bool bDim = false;
		if (UpgId == EUpgradeId::SecondWind)
		{
			bDim = !Up->IsSecondWindArmed();
		}
		const float IconAlpha = bDim ? 0.3f : 1.f;
		if (bDim)
		{
			C.A = 0.3f;
		}
		if (!DrawTex(UpgFrame, IX, RY, 38.f, 38.f, FLinearColor(C.R, C.G, C.B, bDim ? 0.35f : 0.9f)))
		{
			Rect(IX, RY, 38.f, 38.f, HudPanel);
			Frame(IX, RY, 38.f, 38.f, 1.5f, C);
		}
		UTexture2D* UpgIcon = GetTex(KineticVisuals::UpgradeIconPath(UpgId));
		if (!DrawTex(UpgIcon, IX + 4.f, RY + 4.f, 30.f, 30.f, FLinearColor(1.f, 1.f, 1.f, IconAlpha)))
		{
			Text(Def.Glyph, IX + 19.f, RY + 8.f, Font(13), C, 0.5f, false);
		}
	}
	if (Up->GetOverdriveStacks() > 0)
	{
		const float A = FMath::Clamp(Up->GetOverdriveRemaining() / 0.5f, 0.3f, 1.f);
		Text(FString::Printf(TEXT("OVERDRIVE x%d"), Up->GetOverdriveStacks()), X, IY - 30.f - ((Owned.Num() - 1) / 8) * 44.f, Font(13), FLinearColor(1.f, 0.7f, 0.2f, A));
	}
}

void AKineticHUD::DrawVignette(AKineticCharacter* Char, AKineticGameMode* GM)
{
	const UWorld* World = GetWorld();
	const float RealNow = World ? World->GetRealTimeSeconds() : 0.f;
	const float Speed = SmoothSpeed;
	float S = FMath::Clamp((Speed - 1150.f) / 1400.f, 0.f, 1.f);
	bool bSensoryOverlay = Char->IsSensoryActive();
	if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
	{
		const float Dil = Time->GetCurrentDilation();
		if (Dil < 0.9f && Dil > 0.12f && GM->GetFlow() == EKineticFlow::Playing)
		{
			bSensoryOverlay = true;
			S = FMath::Max(S, 0.8f);
		}
	}

	// Sensory Boost full-screen holographic vignette overlay
	if (bSensoryOverlay)
	{
		UTexture2D* SensoryVig = GetTex(TEXT("/Game/UI/Icons/Frames/T_UI_SensoryBoost_Vignette.T_UI_SensoryBoost_Vignette"));
		if (!DrawTex(SensoryVig, 0.f, 0.f, ScreenW, ScreenH, FLinearColor(1.f, 1.f, 1.f, 0.88f)))
		{
			for (int32 i = 0; i < 6; ++i)
			{
				const float T = (i + 1) * 20.f;
				const FLinearColor C(0.05f, 0.08f, 0.25f, 0.06f);
				Rect(0.f, 0.f, ScreenW, T, C);
				Rect(0.f, ScreenH - T, ScreenW, T, C);
				Rect(0.f, T, T * 1.3f, ScreenH - 2.f * T, C);
				Rect(ScreenW - T * 1.3f, T, T * 1.3f, ScreenH - 2.f * T, C);
			}
		}
	}

	// Radial speedlines overlay (T_VFX_Speedlines_Radial, additive) during Flow, high speed, or Blink-Strike burst
	const float SinceBlink = RealNow - Char->GetLastBlinkRealTime();
	const float BlinkBurst = (SinceBlink >= 0.f && SinceBlink < 0.36f) ? (1.f - SinceBlink / 0.36f) : 0.f;
	const float FlowFactor = Char->GetFlowLevel() / static_cast<float>(KineticTuning::FlowMaxLevel);
	const float RadialIntensity = FMath::Clamp(FMath::Max(S * 0.55f + FlowFactor * 0.45f * (0.25f + 0.75f * S), BlinkBurst * 0.95f), 0.f, 1.f);
	if (RadialIntensity > 0.02f)
	{
		UTexture2D* RadialTex = GetTex(TEXT("/Game/VFX/Textures/T_VFX_Speedlines_Radial.T_VFX_Speedlines_Radial"));
		const FLinearColor RadialCol = FMath::Lerp(HudCyan, HudGold, FlowFactor * 0.65f);
		const float K = RadialIntensity * 0.55f * KineticTuning::SpeedlineOpacity;
		if (IsValid(RadialTex) && RadialTex->GetResource())
		{
			DrawEdgeSpeedlines(RadialTex, FLinearColor(RadialCol.R * K, RadialCol.G * K, RadialCol.B * K, 1.f));
		}
		else
		{
			const int32 Lines = FMath::RoundToInt(10 * RadialIntensity);
			for (int32 i = 0; i < Lines; ++i)
			{
				const float Seed = i * 12.9898f;
				const float Phase = FMath::Frac(RealNow * 2.2f + FMath::Frac(FMath::Sin(Seed) * 43758.5453f));
				const bool bLeft = (i % 2) == 0;
				const float Y = ScreenH * FMath::Frac(FMath::Sin(Seed * 1.7f) * 15731.743f);
				const float Len = 120.f + 160.f * RadialIntensity;
				const float XStart = bLeft ? (ScreenW * 0.12f * (1.f - Phase)) : ScreenW - ScreenW * 0.12f * (1.f - Phase);
				const float XEnd = bLeft ? XStart - Len : XStart + Len;
				Line(XStart, Y, XEnd, Y + (Y - ScreenH * 0.5f) * 0.08f, 1.5f, FLinearColor(0.7f, 0.95f, 1.f, 0.18f * RadialIntensity * (1.f - Phase)));
			}
		}
	}
}

void AKineticHUD::DrawCenterMessages(AKineticGameMode* GM, AKineticCharacter* Char)
{
	AArenaManager* Arena = GM->GetArena();
	if (!IsValid(Arena))
	{
		return;
	}
	float Age = 100.f;
	const FString Ann = Arena->GetAnnouncement(Age);
	if (!Ann.IsEmpty() && Age < 2.2f)
	{
		const float A = FMath::Clamp(2.2f - Age, 0.f, 1.f);
		const float Pop = 1.f + 0.25f * FMath::Clamp(1.f - Age / 0.15f, 0.f, 1.f);
		const FLinearColor C = Ann.StartsWith(TEXT("PORTAL")) ? FLinearColor(1.f, 0.9f, 0.6f, A) : FLinearColor(1.f, 1.f, 1.f, A);
		const float AnnY = ScreenH * (bBossGuideWasVisible ? 0.335f : 0.27f); // below the boss guide band while it shows
		Text(Ann, ScreenW * 0.5f, AnnY, Font(FMath::RoundToInt(26 * Pop)), C, 0.5f);
		Rect(ScreenW * 0.5f - 120.f, AnnY + 46.f, 240.f, 2.f, FLinearColor(C.R, C.G, C.B, A * 0.6f));
	}
	const FArenaLayout* Layout = Arena->GetLayout();
	const float Since = Arena->GetTimeSinceLoad();
	if (Layout && !Layout->bBoss && Arena->GetLoop() == 0 && !Layout->Hint.IsEmpty() && Since < 9.f) // boss: the centre stays clear (guide band sits under the boss bar)
	{
		const float A = FMath::Clamp(9.f - Since, 0.f, 1.f) * FMath::Clamp(Since / 0.4f, 0.f, 1.f);
		const FVector2D Sz = Measure(Layout->Hint, Font(15, false)) / UIScale;
		const float Y = ScreenH * 0.70f;
		Rect(ScreenW * 0.5f - Sz.X * 0.5f - 22.f, Y - 10.f, Sz.X + 44.f, Sz.Y + 20.f, FLinearColor(0.f, 0.f, 0.f, 0.55f * A));
		Rect(ScreenW * 0.5f - Sz.X * 0.5f - 22.f, Y - 10.f, 4.f, Sz.Y + 20.f, FLinearColor(HudCyan.R, HudCyan.G, HudCyan.B, A));
		Text(Layout->Hint, ScreenW * 0.5f, Y, Font(15, false), FLinearColor(0.9f, 0.95f, 1.f, A), 0.5f);
	}
	if (Layout && Arena->GetLayoutIndex() == 0 && Arena->GetLoop() == 0)
	{
		Text(TEXT("WASD MOVE   SPACE JUMP x2   CTRL SLIDE   LMB SLASH / DEFLECT   V THROW   E BLINK   SHIFT SENSORY   F CARD   RMB SACRIFICE   Q SWITCH   R RESET   ESC PAUSE"),
			ScreenW * 0.5f, ScreenH - 34.f, Font(11), FLinearColor(1.f, 1.f, 1.f, 0.55f), 0.5f);
	}
	const ATrainingDirector* Train = GM->GetTraining();
	if (!Arena->IsTimerRunning() && Char->IsAlive() && !Char->HasMovedThisAttempt() && !(Train && Train->IsComplete()))
	{
		const float Blink = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 4.f);
		Text(TEXT("MOVE TO START"), ScreenW * 0.5f, ScreenH * 0.5f + 120.f, Font(13), FLinearColor(1.f, 1.f, 1.f, 0.35f + 0.4f * Blink), 0.5f);
	}
}

void AKineticHUD::DrawKatanaAndSensory(AKineticCharacter* Char)
{
	const UWorld* World = GetWorld();
	const float RealNow = World ? World->GetRealTimeSeconds() : 0.f;
	const float CX = ScreenW * 0.5f;

	// Perfect deflect: brief gold flash + emblem + tag.
	const float SincePerfect = RealNow - Char->GetLastPerfectDeflectTime();
	if (SincePerfect >= 0.f && SincePerfect < 0.45f)
	{
		const float A = 1.f - SincePerfect / 0.45f;
		Rect(0.f, 0.f, ScreenW, ScreenH, FLinearColor(1.f, 0.9f, 0.6f, 0.22f * A * A));
		DrawTex(GetTex(TEXT("/Game/UI/Icons/HUD/IC_HUD_PerfectDeflect.IC_HUD_PerfectDeflect")),
			CX - 34.f, ScreenH * 0.5f - 190.f, 68.f, 68.f, FLinearColor(1.f, 1.f, 1.f, A));
		Text(TEXT("PERFECT DEFLECT"), CX, ScreenH * 0.5f - 120.f, Font(20), FLinearColor(1.f, 0.9f, 0.55f, A), 0.5f);
	}

	// Katana state icon (bottom centre): T_UI_HUD_SlotFrame + blade / IC_HUD_Unarmed warning emblem.
	const float IW = 58.f;
	const float IH = 58.f;
	const float IX = CX - IW * 0.5f;
	const float IY = ScreenH - 142.f;
	const bool bArmed = Char->IsKatanaInHand();
	const AThrownKatanaActor* Thrown = Char->GetThrownKatana();
	const bool bStuck = Thrown && Thrown->IsStuck();
	(void)bStuck;
	const float Blink = 0.6f + 0.4f * FMath::Sin(RealNow * 10.f);
	const FLinearColor IconColor = bArmed ? HudCyan : FLinearColor(HudRed.R, HudRed.G, HudRed.B, Blink);
	UTexture2D* SlotFrame = GetTex(TEXT("/Game/UI/Icons/Frames/T_UI_HUD_SlotFrame.T_UI_HUD_SlotFrame"));
	if (!DrawTex(SlotFrame, IX, IY, IW, IH, IconColor))
	{
		Rect(IX, IY, IW, IH, HudPanel);
		Frame(IX, IY, IW, IH, bArmed ? 1.5f : 2.5f, IconColor);
	}
	if (bArmed)
	{
		Line(IX + 13.f, IY + IH - 13.f, IX + IW - 11.f, IY + 11.f, 3.f, HudWhite);
		Line(IX + 10.f, IY + IH - 22.f, IX + 22.f, IY + IH - 10.f, 3.f, HudCyan);
		// Throw cooldown: dark fill draining from the top + seconds left.
		const float CD = Char->GetThrowCooldown01();
		if (CD > 0.f)
		{
			Rect(IX + 2.f, IY + 2.f, IW - 4.f, (IH - 4.f) * CD, FLinearColor(0.f, 0.f, 0.f, 0.65f));
			Rect(IX + 2.f, IY + 2.f + (IH - 4.f) * CD - 2.f, IW - 4.f, 2.f, HudCyan);
			Text(FString::Printf(TEXT("THROW %.1fs"), CD * KineticTuning::ThrowCooldownTime), CX, IY + IH + 6.f, Font(10), HudDim, 0.5f);
		}
	}
	else
	{
		UTexture2D* UnarmedTex = GetTex(TEXT("/Game/UI/Icons/HUD/IC_HUD_Unarmed.IC_HUD_Unarmed"));
		if (!DrawTex(UnarmedTex, IX + 7.f, IY + 7.f, IW - 14.f, IH - 14.f, FLinearColor(1.f, 1.f, 1.f, Blink)))
		{
			for (int32 i = 0; i < 4; ++i)
			{
				const float T0 = i / 4.f;
				const float T1 = T0 + 0.14f;
				Line(FMath::Lerp(IX + 12.f, IX + IW - 10.f, T0), FMath::Lerp(IY + IH - 12.f, IY + 10.f, T0),
					FMath::Lerp(IX + 12.f, IX + IW - 10.f, T1), FMath::Lerp(IY + IH - 12.f, IY + 10.f, T1), 2.f, HudDim);
			}
			Line(IX + 8.f, IY + 8.f, IX + IW - 8.f, IY + IH - 8.f, 2.f, IconColor);
		}
		Text(TEXT("UNARMED  +18% SPD"), CX, IY - 22.f, Font(11), IconColor, 0.5f);
		Text(TEXT("[V] RECALL"), CX, IY + IH + 6.f, Font(10), HudDim, 0.5f);
	}

	// Sensory boost energy: thin bar under the crosshair + IC_HUD_SensoryBoost icon, only while used / refilling.
	const float E = Char->GetSensoryEnergy01();
	const bool bActive = Char->IsSensoryActive();
	if (bActive || E < 0.999f)
	{
		const float BW = 150.f;
		const float BX = CX - BW * 0.5f;
		const float BY = ScreenH * 0.5f + 58.f;
		const FLinearColor BarColor = bActive ? FLinearColor(0.55f, 0.85f, 1.f, 1.f) : (E < 0.1f ? HudRed : HudWhite);
		DrawTex(GetTex(TEXT("/Game/UI/Icons/HUD/IC_HUD_SensoryBoost.IC_HUD_SensoryBoost")),
			BX - 30.f, BY - 10.f, 24.f, 24.f, FLinearColor(BarColor.R, BarColor.G, BarColor.B, 0.95f));
		Rect(BX - 1.f, BY - 1.f, BW + 2.f, 6.f, FLinearColor(0.f, 0.f, 0.f, 0.55f));
		Rect(BX, BY, BW * E, 4.f, BarColor);
		// Ticks every 0.5s of energy.
		Rect(BX + BW / 3.f, BY - 2.f, 1.f, 8.f, HudLine);
		Rect(BX + BW * 2.f / 3.f, BY - 2.f, 1.f, 8.f, HudLine);
		if (bActive)
		{
			Text(TEXT("SENSORY"), CX, BY + 8.f, Font(9), BarColor, 0.5f);
		}
	}
}

void AKineticHUD::DrawBlinkRing(AKineticCharacter* Char)
{
	// Circular recharge gauge + IC_HUD_BlinkReady emblem to the right of the katana icon.
	const UWorld* World = GetWorld();
	const float RealNow = World ? World->GetRealTimeSeconds() : 0.f;
	const float CX = ScreenW * 0.5f + 64.f;
	const float CY = ScreenH - 113.f;
	const float R = 18.f;
	const float Fill = Char->GetBlinkRecharge01();
	const bool bReady = Char->GetBlinkCharges() > 0;
	const AThrownKatanaActor* Thrown = Char->GetThrownKatana();
	const bool bUsable = bReady && Thrown && Thrown->IsStuck();
	const FLinearColor Ready = bUsable ? FLinearColor(0.35f, 1.f, 1.f, 0.75f + 0.25f * FMath::Sin(RealNow * 9.f)) : HudCyan;
	const int32 Segs = 28;
	for (int32 i = 0; i < Segs; ++i)
	{
		const float A0 = -HALF_PI + TWO_PI * i / Segs;
		const float A1 = -HALF_PI + TWO_PI * (i + 1) / Segs;
		const bool bOn = bReady || (i + 0.5f) / Segs <= Fill;
		const FLinearColor C = bOn ? (bReady ? Ready : FLinearColor(0.7f, 0.75f, 0.8f, 0.85f)) : FLinearColor(1.f, 1.f, 1.f, 0.12f);
		Line(CX + FMath::Cos(A0) * R, CY + FMath::Sin(A0) * R, CX + FMath::Cos(A1) * R, CY + FMath::Sin(A1) * R, 2.5f, C);
	}
	UTexture2D* BlinkTex = GetTex(TEXT("/Game/UI/Icons/HUD/IC_HUD_BlinkReady.IC_HUD_BlinkReady"));
	if (!DrawTex(BlinkTex, CX - 12.f, CY - 12.f, 24.f, 24.f, bReady ? Ready : FLinearColor(0.6f, 0.65f, 0.7f, 0.45f)))
	{
		const float D = 7.f;
		const FLinearColor Core = bReady ? Ready : HudDim;
		Line(CX, CY - D, CX + D, CY, 2.f, Core);
		Line(CX + D, CY, CX, CY + D, 2.f, Core);
		Line(CX, CY + D, CX - D, CY, 2.f, Core);
		Line(CX - D, CY, CX, CY - D, 2.f, Core);
	}
	Text(TEXT("E"), CX, CY + R + 3.f, Font(9), bReady ? HudWhite : HudDim, 0.5f);
	if (Char->MaxBlinkCharges > 1)
	{
		Text(FString::Printf(TEXT("x%d"), Char->GetBlinkCharges()), CX + R + 4.f, CY - 8.f, Font(10), bReady ? HudCyan : HudDim, 0.f);
	}
}

void AKineticHUD::DrawFlowAndStyle(AKineticCharacter* Char)
{
	const UWorld* World = GetWorld();
	const float RealNow = World ? World->GetRealTimeSeconds() : 0.f;
	const int32 Level = Char->GetFlowLevel();

	// Flow meter (left, mid height): IC_HUD_FlowBadge + FLOW x3 + 4 pips + decay bar.
	if (Level > 0)
	{
		const float X = 50.f;
		const float Y = ScreenH * 0.5f - 30.f;
		const float Pulse = 0.85f + 0.15f * FMath::Sin(RealNow * 8.f);
		const FLinearColor FlowColor = FMath::Lerp(HudCyan, HudGold, (Level - 1) / 3.f) * FLinearColor(1.f, 1.f, 1.f, Pulse);
		UTexture2D* FlowBadge = GetTex(TEXT("/Game/UI/Icons/HUD/IC_HUD_FlowBadge.IC_HUD_FlowBadge"));
		const float TextX = DrawTex(FlowBadge, X, Y - 2.f, 36.f, 36.f, FLinearColor(1.f, 1.f, 1.f, Pulse)) ? (X + 44.f) : X;
		Text(FString::Printf(TEXT("FLOW x%d"), Level), TextX, Y, Font(20), FlowColor);
		Text(FString::Printf(TEXT("+%d%% SPD"), FMath::RoundToInt(Level * KineticTuning::FlowSpeedPerLevel * 100.f)), TextX + 118.f, Y + 7.f, Font(10), HudDim);
		for (int32 i = 0; i < KineticTuning::FlowMaxLevel; ++i)
		{
			Rect(TextX + i * 26.f, Y + 32.f, 22.f, 6.f, i < Level ? FlowColor : FLinearColor(1.f, 1.f, 1.f, 0.12f));
		}
		Rect(TextX, Y + 42.f, 100.f, 2.f, FLinearColor(1.f, 1.f, 1.f, 0.1f));
		Rect(TextX, Y + 42.f, 100.f * Char->GetFlow01(), 2.f, FlowColor);
	}

	// Style feed (right edge): newest on top, slides in and fades.
	const TArray<AKineticCharacter::FStyleTag>& StyleFeed = Char->GetStyleTags();
	for (int32 i = 0; i < StyleFeed.Num(); ++i)
	{
		const AKineticCharacter::FStyleTag& T = StyleFeed[i];
		const float Age = RealNow - T.RealTime;
		const float In = FMath::Clamp(Age / 0.12f, 0.f, 1.f);
		const float Out = FMath::Clamp((KineticTuning::StyleTagLifetime - Age) / 0.35f, 0.f, 1.f);
		const float A = In * Out;
		const float Slide = (1.f - In) * 60.f;
		const float RX = ScreenW - 50.f + Slide;
		const float Y = ScreenH * 0.3f + i * 34.f + (i > 0 ? 12.f : 0.f);
		FLinearColor C = T.Color;
		C.A = A;
		Rect(RX - 6.f, Y + 2.f, 4.f, 22.f, C);
		Text(T.Text, RX - 16.f, Y, Font(i == 0 ? 18 : 14), C, 1.f);
		Text(FString::Printf(TEXT("+%d"), T.Points), RX - 16.f, Y + (i == 0 ? 24.f : 18.f), Font(9), FLinearColor(HudDim.R, HudDim.G, HudDim.B, A), 1.f);
	}
}

// ---------------------------------------------------------------------------------------------------------
// Boss: 3-segment health bar, armour pips, phase hint
// ---------------------------------------------------------------------------------------------------------
void AKineticHUD::DrawBossBar(AKineticGameMode* GM)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	AArchitectBossEnemy* Boss = nullptr;
	for (TActorIterator<AArchitectBossEnemy> It(World); It; ++It)
	{
		if (!It->IsDead())
		{
			Boss = *It;
			break;
		}
	}
	if (!Boss)
	{
		return;
	}
	const float CX = ScreenW * 0.5f;
	const float W = 720.f;
	const float Gap = 8.f;
	const float SegW = (W - Gap * 2.f) / 3.f;
	const float Y = 182.f;
	const FLinearColor Orange = KineticPalette::Architect;
	const float Flash = Boss->GetDamageFlash();
	const float T = World->GetRealTimeSeconds();

	Text(TEXT("THE ARCHITECT"), CX, Y - 26.f, Font(16), FLinearColor(1.f, 0.85f, 0.75f, 1.f), 0.5f);
	for (int32 i = 0; i < 3; ++i)
	{
		const float X = CX - W * 0.5f + i * (SegW + Gap);
		const float Fill = Boss->GetSegmentHealth(i);
		const bool bActive = (i == Boss->GetPhase() - 1);
		Rect(X, Y, SegW, 12.f, FLinearColor(0.f, 0.f, 0.f, 0.55f));
		FLinearColor C = Orange;
		if (bActive)
		{
			C = FMath::Lerp(Orange, FLinearColor::White, FMath::Clamp(Flash, 0.f, 1.f));
		}
		else if (Fill <= 0.f)
		{
			C = FLinearColor(0.3f, 0.3f, 0.3f, 1.f);
		}
		C.A = bActive ? 1.f : 0.6f;
		Rect(X, Y, SegW * Fill, 12.f, C);
		Frame(X - 1.f, Y - 1.f, SegW + 2.f, 14.f, 1.f, FLinearColor(1.f, 1.f, 1.f, bActive ? 0.55f : 0.2f));
		// Tick marks per core hit.
		for (int32 k = 1; k < KineticTuning::BossHitsPerPhase; ++k)
		{
			Rect(X + SegW * k / KineticTuning::BossHitsPerPhase - 1.f, Y, 2.f, 12.f, FLinearColor(0.f, 0.f, 0.f, 0.6f));
		}
	}
	// Phase label + armour pips + hint.
	FString Label = FString::Printf(TEXT("PHASE %d / 3"), Boss->GetPhase());
	if (Boss->IsTransitioning())
	{
		Label = TEXT("PHASE SHIFT");
	}
	Text(Label, CX - W * 0.5f, Y + 18.f, Font(12), HudDim, 0.f);
	if (Boss->GetPhase() == 1)
	{
		for (int32 i = 0; i < KineticTuning::BossArmorPlates; ++i)
		{
			const bool bAlive = i < Boss->GetPlatesAlive();
			const float PX = CX + W * 0.5f - (KineticTuning::BossArmorPlates - i) * 22.f;
			Rect(PX, Y + 20.f, 16.f, 10.f, bAlive ? FLinearColor(Orange.R, Orange.G, Orange.B, 0.9f) : FLinearColor(1.f, 1.f, 1.f, 0.15f));
		}
		Text(TEXT("ARMOUR"), CX + W * 0.5f - KineticTuning::BossArmorPlates * 22.f - 8.f, Y + 18.f, Font(12), HudDim, 1.f);
	}
	const bool bExposed = Boss->IsCoreExposed();
	const float Pulse = bExposed ? 0.7f + 0.3f * FMath::Sin(T * 10.f) : 0.85f;
	Text(Boss->GetPhaseHint(), CX, Y + 40.f, Font(13), bExposed ? FLinearColor(1.f, 0.95f, 0.8f, Pulse) : FLinearColor(1.f, 0.6f, 0.45f, Pulse), 0.5f);
	const AKineticCharacter* GuideChar = Cast<AKineticCharacter>(GetOwningPawn());
	if (!GuideChar || GuideChar->IsAlive())
	{
		DrawBossGuide(Boss); // the death banner owns the centre of the screen while dead
	}
}

void AKineticHUD::Circle(float CX, float CY, float R, float T, const FLinearColor& Color, int32 Segments)
{
	for (int32 i = 0; i < Segments; ++i)
	{
		const float A0 = 2.f * PI * i / Segments;
		const float A1 = 2.f * PI * (i + 1) / Segments;
		Line(CX + FMath::Cos(A0) * R, CY + FMath::Sin(A0) * R, CX + FMath::Cos(A1) * R, CY + FMath::Sin(A1) * R, T, Color);
	}
}

void AKineticHUD::DrawBossGuide(AArchitectBossEnemy* Boss)
{
	UWorld* World = GetWorld();
	if (!World || !Boss)
	{
		return;
	}
	const float Now = World->GetRealTimeSeconds();
	const int32 Phase = Boss->GetPhase();
	const bool bExposed = Boss->IsCoreExposed();
	const bool bTransition = Boss->IsTransitioning();

	// A phase transition wipes the previous instruction at once (it must never sit over the next phase).
	if (bTransition)
	{
		GuideText.Reset();
	}
	// Re-trigger the big instruction whenever the phase or the exposed state changes.
	if (!bTransition && (Phase != GuideBossPhase || (Phase == 1 && bExposed != bGuideBossExposed)))
	{
		GuideBossPhase = Phase;
		bGuideBossExposed = bExposed;
		GuideStartTime = Now;
		switch (Phase)
		{
		case 1:
			GuideText = bExposed ? TEXT("2.  STRIKE THE CORE   [LMB]  or  [V / MMB]") : TEXT("1.  DEFLECT THE SHOTS   [LMB]");
			break;
		case 2:
			GuideText = TEXT("THROW AT A CRYSTAL [V / MMB]   >   BLINK [E]   >   SLASH THE CORE [LMB]");
			break;
		default:
			GuideText = TEXT("HIT THE CORE ANY WAY   //   AVOID THE RED FLOOR");
			break;
		}
	}
	const float Age = Now - GuideStartTime;
	bBossGuideVisible = !GuideText.IsEmpty() && Age < KineticTuning::BossInstructionTime;
	if (bBossGuideVisible)
	{
		const float A = FMath::Clamp(Age / 0.2f, 0.f, 1.f) * FMath::Clamp((KineticTuning::BossInstructionTime - Age) / 0.6f, 0.f, 1.f);
		const float Pop = 1.f + 0.18f * FMath::Clamp(1.f - Age / 0.2f, 0.f, 1.f);
		const FSlateFontInfo F = Font(FMath::RoundToInt(KineticTuning::BossGuideFontSize * Pop));
		const FVector2D Sz = Measure(GuideText, F) / UIScale;
		const float CX = ScreenW * 0.5f;
		const float CY = ScreenH * KineticTuning::BossGuideBandY; // just under the boss health bar, off the crosshair
		Rect(CX - Sz.X * 0.5f - 28.f, CY - 12.f, Sz.X + 56.f, Sz.Y + 24.f, FLinearColor(0.f, 0.f, 0.f, 0.62f * A));
		Rect(CX - Sz.X * 0.5f - 28.f, CY - 12.f, 5.f, Sz.Y + 24.f, FLinearColor(1.f, 0.55f, 0.25f, A));
		Text(GuideText, CX, CY, F, FLinearColor(1.f, 0.96f, 0.88f, A), 0.5f);
	}

	// Phase 3: label the SAFE cover tops while the floor is hot.
	if (Phase == 3 && Boss->GetSafeMarkerAlpha() > 0.05f && GetOwningPlayerController())
	{
		const float SA = Boss->GetSafeMarkerAlpha();
		for (int32 c = 0; c < 4; ++c)
		{
			FVector2D S;
			if (GetOwningPlayerController()->ProjectWorldLocationToScreen(Boss->GetSafeSpot(c), S))
			{
				Text(TEXT("SAFE"), S.X / UIScale, S.Y / UIScale - 10.f, Font(16), FLinearColor(0.3f, 1.f, 0.75f, SA), 0.5f);
			}
		}
	}

	// Phase 2: mark every blink-anchor crystal as a throw target.
	if (Phase == 2 && !bTransition && GetOwningPlayerController())
	{
		const FLinearColor Cyan(0.3f, 0.95f, 1.f, 1.f);
		for (TActorIterator<ABlinkAnchorActor> It(World); It; ++It)
		{
			FVector2D S;
			if (!GetOwningPlayerController()->ProjectWorldLocationToScreen(It->GetActorLocation(), S))
			{
				continue;
			}
			const float SX = S.X / UIScale;
			const float SY = S.Y / UIScale;
			if (SX < 24.f || SX > ScreenW - 24.f || SY < 155.f || SY > ScreenH - 40.f)
			{
				continue;
			}
			const bool bStuck = It->HasKatana();
			const float Pulse = 0.65f + 0.35f * FMath::Sin(Now * 7.f);
			const float R = 34.f + 6.f * Pulse;
			const FLinearColor C = bStuck ? FLinearColor(1.f, 0.9f, 0.4f, 1.f) : FLinearColor(Cyan.R, Cyan.G, Cyan.B, 0.6f + 0.4f * Pulse);
			Circle(SX, SY, R, 3.f, C);
			const float D = R + 14.f;
			const float Rot = Now * 1.5f;
			for (int32 k = 0; k < 4; ++k)
			{
				const float Ang = Rot + k * PI * 0.5f;
				const FVector2D Dir(FMath::Cos(Ang), FMath::Sin(Ang));
				Line(SX + Dir.X * D, SY + Dir.Y * D, SX + Dir.X * (D - 14.f), SY + Dir.Y * (D - 14.f), 3.f, C);
			}
			const float LabelY = FMath::Max(SY + D + 6.f, 172.f);
			Text(bStuck ? TEXT("BLINK  [E]") : TEXT("THROW  [V]"), SX, LabelY, Font(13), C, 0.5f);
		}
	}
}

float AKineticHUD::DrawKeyChips(const FString& Keys, float X, float Y, float Alpha)
{
	if (Keys.IsEmpty())
	{
		return 0.f;
	}
	const FSlateFontInfo KeyFont = Font(19);
	const FSlateFontInfo SepFont = Font(16, false);
	const float ChipH = 42.f;
	float Cursor = X;
	FString Token;
	auto Flush = [&]()
	{
		Token.TrimStartAndEndInline();
		if (Token.IsEmpty())
		{
			return;
		}
		const FVector2D Sz = Measure(Token, KeyFont) / UIScale;
		const float W = FMath::Max(46.f, Sz.X + 26.f);
		Rect(Cursor, Y, W, ChipH, FLinearColor(0.85f, 0.95f, 1.f, 0.14f * Alpha));
		Frame(Cursor, Y, W, ChipH, 2.f, FLinearColor(0.35f, 0.95f, 1.f, 0.9f * Alpha));
		Rect(Cursor, Y + ChipH - 5.f, W, 5.f, FLinearColor(0.35f, 0.95f, 1.f, 0.45f * Alpha));
		Text(Token, Cursor + W * 0.5f, Y + (ChipH - 5.f - Sz.Y) * 0.5f, KeyFont, FLinearColor(1.f, 1.f, 1.f, Alpha), 0.5f);
		Cursor += W + 8.f;
		Token.Reset();
	};
	for (const TCHAR C : Keys)
	{
		if (C == TEXT('+') || C == TEXT('/'))
		{
			Flush();
			const FString Sep(1, &C);
			Text(Sep, Cursor + 4.f, Y + 9.f, SepFont, FLinearColor(0.75f, 0.85f, 0.9f, Alpha), 0.f);
			Cursor += 22.f;
		}
		else
		{
			Token.AppendChar(C);
		}
	}
	Flush();
	return Cursor - X;
}

void AKineticHUD::DrawTraining(AKineticGameMode* GM)
{
	ATrainingDirector* T = GM ? GM->GetTraining() : nullptr;
	UWorld* World = GetWorld();
	if (!T || !World)
	{
		return;
	}
	const float Now = World->GetRealTimeSeconds();
	const float StageAge = Now - T->GetStageStartRealTime();
	const float In = FMath::Clamp(StageAge / 0.35f, 0.f, 1.f);
	const float Slide = (1.f - In) * -60.f;

	if (!T->IsComplete())
	{
		TArray<FTrainingStep> Steps;
		T->GetSteps(Steps);
		const float X = 46.f + Slide;
		const float Y = ScreenH * 0.555f; // lower-left: clear of the flow meter, announcements and flash line
		const float W = 700.f;
		const float RowH = 56.f;
		const float H = 64.f + Steps.Num() * RowH + 12.f;
		Rect(X, Y, W, H, FLinearColor(0.01f, 0.012f, 0.016f, 0.62f * In));
		Rect(X, Y, 5.f, H, FLinearColor(0.2f, 0.95f, 1.f, In));
		Text(TEXT("TRAINING"), X + 22.f, Y + 12.f, Font(13), FLinearColor(0.55f, 0.85f, 0.95f, In), 0.f);
		Text(T->GetStageTitle(), X + 22.f, Y + 28.f, Font(22), FLinearColor(1.f, 1.f, 1.f, In), 0.f);
		// Stage pips
		for (int32 i = 0; i < 5; ++i)
		{
			const bool bDoneStage = i < T->GetStage();
			const bool bCur = i == T->GetStage();
			Rect(X + W - 22.f - (5 - i) * 26.f, Y + 22.f, 20.f, 8.f,
				bDoneStage ? FLinearColor(0.2f, 1.f, 0.55f, In) : (bCur ? FLinearColor(0.2f, 0.95f, 1.f, In) : FLinearColor(1.f, 1.f, 1.f, 0.18f * In)));
		}
		float RY = Y + 70.f;
		for (const FTrainingStep& S : Steps)
		{
			const float A = (S.bDone ? 0.55f : 1.f) * In;
			// Check box
			const float BX = X + 22.f;
			const float BY = RY + 11.f;
			Frame(BX, BY, 20.f, 20.f, 2.f, S.bDone ? FLinearColor(0.2f, 1.f, 0.55f, In) : FLinearColor(1.f, 1.f, 1.f, 0.5f * In));
			if (S.bDone)
			{
				Line(BX + 4.f, BY + 10.f, BX + 9.f, BY + 15.f, 3.f, FLinearColor(0.2f, 1.f, 0.55f, In));
				Line(BX + 9.f, BY + 15.f, BX + 17.f, BY + 4.f, 3.f, FLinearColor(0.2f, 1.f, 0.55f, In));
			}
			const float KW = DrawKeyChips(S.Keys, BX + 36.f, RY, A);
			const float LX = BX + 36.f + (KW > 0.f ? KW + 8.f : 0.f);
			Text(S.Label, LX, RY + 10.f, Font(16, !S.bDone), S.bDone ? FLinearColor(0.6f, 1.f, 0.75f, A) : FLinearColor(1.f, 1.f, 1.f, A), 0.f);
			RY += RowH;
		}
	}

	// Flash line (checkpoint, blink recharged, wrong kill...)
	float FlashAge = 100.f;
	const FString Flash = T->GetFlash(FlashAge);
	if (!Flash.IsEmpty() && FlashAge < 2.6f)
	{
		const float A = FMath::Clamp(FlashAge / 0.12f, 0.f, 1.f) * FMath::Clamp((2.6f - FlashAge) / 0.5f, 0.f, 1.f);
		const float Pop = 1.f + 0.2f * FMath::Clamp(1.f - FlashAge / 0.15f, 0.f, 1.f);
		const FSlateFontInfo F = Font(FMath::RoundToInt(28 * Pop));
		const FVector2D Sz = Measure(Flash, F) / UIScale;
		const float CX = ScreenW * 0.5f;
		const float CY = ScreenH * 0.36f;
		Rect(CX - Sz.X * 0.5f - 24.f, CY - 10.f, Sz.X + 48.f, Sz.Y + 20.f, FLinearColor(0.f, 0.f, 0.f, 0.55f * A));
		Text(Flash, CX, CY, F, FLinearColor(0.55f, 1.f, 0.95f, A), 0.5f);
	}
}

void AKineticHUD::DrawDeathBanner(AKineticGameMode* GM, AKineticCharacter* Char)
{
	if (!GM || !Char)
	{
		return;
	}
	FString Cause = Char->GetDeathCause();
	if (Cause.IsEmpty())
	{
		return;
	}
	// "SENTINEL SHOT  (DEFLECT WITH LMB)" -> headline + tip line.
	FString Tip;
	int32 Open = INDEX_NONE;
	if (Cause.FindChar(TEXT('('), Open))
	{
		Tip = Cause.Mid(Open + 1).Replace(TEXT(")"), TEXT(""));
		Cause = Cause.Left(Open).TrimEnd();
	}
	const float Age = GM->GetFlow() == EKineticFlow::Dying ? GM->GetFlowTime() : 0.f;
	const float In = FMath::Clamp(0.6f + Age / 0.08f, 0.f, 1.f);
	const float Pop = 1.f + 0.15f * (1.f - FMath::Clamp(Age / 0.12f, 0.f, 1.f));
	const float CY = ScreenH * 0.42f;
	const float BandH = Tip.IsEmpty() ? 96.f : 130.f;
	Rect(0.f, CY - 18.f, ScreenW, BandH, FLinearColor(0.f, 0.f, 0.f, 0.72f * In));
	Rect(0.f, CY - 18.f, ScreenW, 3.f, FLinearColor(1.f, 0.15f, 0.1f, In));
	Rect(0.f, CY - 18.f + BandH - 3.f, ScreenW, 3.f, FLinearColor(1.f, 0.15f, 0.1f, In));
	const FString Head = FString::Printf(TEXT("KILLED BY:  %s"), *Cause);
	Text(Head, ScreenW * 0.5f, CY, Font(FMath::RoundToInt(36 * Pop)), FLinearColor(1.f, 0.32f, 0.25f, In), 0.5f);
	if (!Tip.IsEmpty())
	{
		Text(Tip, ScreenW * 0.5f, CY + 52.f, Font(20), FLinearColor(1.f, 0.92f, 0.55f, In), 0.5f);
	}
	Text(TEXT("R  -  RETRY NOW"), ScreenW * 0.5f, CY + BandH + 2.f, Font(12, false), FLinearColor(0.85f, 0.85f, 0.85f, 0.8f * In), 0.5f);
}

void AKineticHUD::DrawThreatArrows(AKineticCharacter* Char)
{
	APlayerController* PC = GetOwningPlayerController();
	UWorld* World = GetWorld();
	if (!PC || !World || !Canvas || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator CamRot = PC->PlayerCameraManager->GetCameraRotation();
	const FVector Me = Char->GetActorLocation();
	const float Now = World->GetRealTimeSeconds();

	struct FThreat { FVector Loc; float Urgency; };
	TArray<FThreat> Threats;
	// Incoming hostile shots (heading at the player, not yet past).
	for (TActorIterator<AKineticProjectile> It(World); It; ++It)
	{
		if (!It->IsHostile() || It->WasDeflected())
		{
			continue;
		}
		const FVector P = It->GetActorLocation();
		const FVector ToMe = Me - P;
		const float Dist = ToMe.Size();
		const FVector V = It->GetShotVelocity();
		if (Dist > KineticTuning::ThreatArrowShotRange || V.IsNearlyZero() || FVector::DotProduct(V.GetSafeNormal(), ToMe / FMath::Max(Dist, 1.f)) < 0.8f)
		{
			continue;
		}
		Threats.Add({ P, 1.f - Dist / KineticTuning::ThreatArrowShotRange });
	}
	// Enemies winding up an attack.
	for (TActorIterator<ABaseEnemy> It(World); It; ++It)
	{
		if (It->IsDead() || !It->IsTelegraphing())
		{
			continue;
		}
		const float Dist = FVector::Dist(It->GetAimPoint(), Me);
		if (Dist < KineticTuning::ThreatArrowEnemyRange)
		{
			Threats.Add({ It->GetAimPoint(), 0.5f * (1.f - Dist / KineticTuning::ThreatArrowEnemyRange) });
		}
	}

	const float CX = ScreenW * 0.5f;
	const float CY = ScreenH * 0.5f;
	const float RX = ScreenW * 0.44f;
	const float RY = ScreenH * 0.30f; // stays above the bottom HUD row
	int32 Drawn = 0;
	for (const FThreat& T : Threats)
	{
		// Visible on screen (in front and inside the frame): no arrow needed.
		FVector2D S;
		const FVector Local = CamRot.UnrotateVector(T.Loc - CamLoc);
		if (Local.X > 0.f && PC->ProjectWorldLocationToScreen(T.Loc, S))
		{
			const float SX = S.X / UIScale;
			const float SY = S.Y / UIScale;
			if (SX > ScreenW * 0.04f && SX < ScreenW * 0.96f && SY > ScreenH * 0.05f && SY < ScreenH * 0.95f)
			{
				continue;
			}
		}
		FVector2D Dir(Local.Y, -Local.Z);
		if (Local.X < 0.f && Dir.SizeSquared() < 1.f)
		{
			Dir = FVector2D(0.f, 1.f); // straight behind: point down
		}
		Dir.Normalize();
		const float AX = CX + Dir.X * RX;
		const float AY = CY + Dir.Y * RY;
		const float Pulse = 0.65f + 0.35f * FMath::Sin(Now * 16.f);
		const float Size = 30.f + 14.f * FMath::Clamp(T.Urgency, 0.f, 1.f);
		// Soft glow behind the arrow.
		{
			const FVector2D P(-Dir.Y, Dir.X);
			const float G = Size * 1.6f;
			FCanvasTriangleItem Glow(FVector2D(AX + Dir.X * G, AY + Dir.Y * G) * UIScale, FVector2D(AX - Dir.X * 6.f + P.X * G * 0.75f, AY - Dir.Y * 6.f + P.Y * G * 0.75f) * UIScale,
				FVector2D(AX - Dir.X * 6.f - P.X * G * 0.75f, AY - Dir.Y * 6.f - P.Y * G * 0.75f) * UIScale, GWhiteTexture);
			Glow.SetColor(FLinearColor(1.f, 0.1f, 0.05f, 0.3f * Pulse));
			Glow.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Glow);
		}
		const FVector2D Perp(-Dir.Y, Dir.X);
		const FVector2D Tip(AX + Dir.X * Size, AY + Dir.Y * Size);
		const FVector2D B1(AX + Perp.X * Size * 0.7f, AY + Perp.Y * Size * 0.7f);
		const FVector2D B2(AX - Perp.X * Size * 0.7f, AY - Perp.Y * Size * 0.7f);
		FCanvasTriangleItem Tri(Tip * UIScale, B1 * UIScale, B2 * UIScale, GWhiteTexture);
		Tri.SetColor(FLinearColor(1.f, 0.12f, 0.08f, 0.95f * Pulse));
		Tri.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tri);
		Line(Tip.X, Tip.Y, B1.X, B1.Y, 2.f, FLinearColor(1.f, 0.85f, 0.75f, Pulse));
		Line(Tip.X, Tip.Y, B2.X, B2.Y, 2.f, FLinearColor(1.f, 0.85f, 0.75f, Pulse));
		if (++Drawn >= KineticTuning::ThreatArrowMax)
		{
			break;
		}
	}
}

void AKineticHUD::DrawFPS()
{
	UKineticGameInstance* GI = GetGameInstance<UKineticGameInstance>();
	const UKineticSaveGame* Save = GI ? GI->GetSave() : nullptr;
	if (!Save || !Save->bShowFPS)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const double Dt = LastFPSSample > 0.0 ? Now - LastFPSSample : 0.0;
	LastFPSSample = Now;
	if (Dt > 0.0)
	{
		const float Inst = static_cast<float>(1.0 / Dt);
		SmoothedFPS = SmoothedFPS <= 0.f ? Inst : FMath::Lerp(SmoothedFPS, Inst, 0.08f);
	}
	const int32 Fps = FMath::RoundToInt(SmoothedFPS);
	const FLinearColor Col = Fps >= 55 ? FLinearColor(0.4f, 1.f, 0.6f) : (Fps >= 30 ? FLinearColor(1.f, 0.85f, 0.3f) : FLinearColor(1.f, 0.35f, 0.3f));
	const FString S = FString::Printf(TEXT("%d FPS  %.1f ms"), Fps, Fps > 0 ? 1000.f / SmoothedFPS : 0.f);
	Rect(14.f, 12.f, 150.f, 28.f, FLinearColor(0.f, 0.f, 0.f, 0.55f));
	Text(S, 24.f, 17.f, Font(14), Col, 0.f);
}
