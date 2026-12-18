#include "UI/KineticMenus.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Core/KineticGameMode.h"
#include "Core/KineticGameInstance.h"
#include "Core/KineticSaveGame.h"
#include "Core/KineticAchievements.h"
#include "Core/KineticVisuals.h"
#include "Arena/ArenaManager.h"
#include "Player/KineticCharacter.h"
#include "Player/KineticPlayerController.h"
#include "Roguelike/UpgradeData.h"
#include "Roguelike/UpgradeManagerComponent.h"
#include "Brushes/SlateImageBrush.h"
#include "Engine/Texture2D.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Core/KineticTuning.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "KineticMenus"

namespace
{
	const FLinearColor MWhite(0.93f, 0.95f, 0.97f, 1.f);
	const FLinearColor MDim(0.5f, 0.55f, 0.6f, 1.f);
	const FLinearColor MCyan(0.2f, 0.95f, 1.f, 1.f);
	const FLinearColor MRed(1.f, 0.18f, 0.12f, 1.f);
	const FLinearColor MGold(1.f, 0.78f, 0.25f, 1.f);

	FString WithThousands(int32 Value)
	{
		return FText::AsNumber(Value).ToString();
	}
}

void SKineticMenus::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObjects(LoadedTextures);
}

const FSlateBrush* SKineticMenus::GetImageBrush(const TCHAR* ObjectPath, const FVector2D& Size)
{
	if (!ObjectPath || !*ObjectPath)
	{
		return nullptr;
	}
	const FName Key(*FString::Printf(TEXT("IMG:%s:%dx%d"), ObjectPath, FMath::RoundToInt32(Size.X), FMath::RoundToInt32(Size.Y)));
	if (TSharedPtr<FSlateBrush>* Found = CachedBrushes.Find(Key))
	{
		return Found->Get();
	}
	UTexture2D* Tex = KineticVisuals::GetTexture(ObjectPath);
	if (!Tex)
	{
		return nullptr;
	}
	LoadedTextures.AddUnique(Tex);
	TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateImageBrush>(Tex, Size);
	CachedBrushes.Add(Key, Brush);
	return Brush.Get();
}

const FSlateBrush* SKineticMenus::GetBoxBrush(const TCHAR* ObjectPath, const FVector2D& Size, const FMargin& Margin, const FLinearColor& Tint)
{
	if (!ObjectPath || !*ObjectPath)
	{
		return nullptr;
	}
	const FName Key(*FString::Printf(TEXT("BOX:%s:%.2f:%.2f:%.2f"), ObjectPath, Tint.R, Tint.G, Tint.B));
	if (TSharedPtr<FSlateBrush>* Found = CachedBrushes.Find(Key))
	{
		return Found->Get();
	}
	UTexture2D* Tex = KineticVisuals::GetTexture(ObjectPath);
	if (!Tex)
	{
		return nullptr;
	}
	LoadedTextures.AddUnique(Tex);
	TSharedPtr<FSlateImageBrush> Brush = MakeShared<FSlateImageBrush>(Tex, Size, Tint);
	Brush->DrawAs = ESlateBrushDrawType::Box;
	Brush->Margin = Margin;
	CachedBrushes.Add(Key, Brush);
	return Brush.Get();
}

void SKineticMenus::Construct(const FArguments& InArgs)
{
	World = InArgs._OwningWorld;

	Panel9SliceBrush = GetBoxBrush(TEXT("/Game/UI/Icons/Frames/T_UI_Panel_9Slice.T_UI_Panel_9Slice"), FVector2D(512.f, 512.f), FMargin(0.14f, 0.19f, 0.14f, 0.14f), FLinearColor(0.92f, 0.96f, 1.f, 0.96f));
	LogoBrush = GetImageBrush(TEXT("/Game/UI/Icons/Branding/T_Logo_KineticShard.T_Logo_KineticShard"), FVector2D(460.f, 115.f));
	KeyArtBrush = GetImageBrush(TEXT("/Game/UI/Icons/Branding/T_Splash_KeyArt_1080p.T_Splash_KeyArt_1080p"), FVector2D(1920.f, 1080.f));

	// Pre-warm medal & upgrade brushes so GPU textures are resident on the very first frame a screen opens.
	for (EMedal M : { EMedal::Bronze, EMedal::Silver, EMedal::Gold, EMedal::Ace })
	{
		GetImageBrush(KineticVisuals::MedalIconPath(M), FVector2D(22.f, 22.f));
		GetImageBrush(KineticVisuals::MedalIconPath(M), FVector2D(50.f, 50.f));
	}
	for (int32 u = 0; u < Upgrades::Num; ++u)
	{
		GetImageBrush(KineticVisuals::UpgradeIconPath(static_cast<EUpgradeId>(u)), FVector2D(82.f, 82.f));
	}

	MenuButtonStyle = FButtonStyle()
		.SetNormal(FSlateColorBrush(FLinearColor(0.03f, 0.035f, 0.04f, 0.85f)))
		.SetHovered(FSlateColorBrush(FLinearColor(0.02f, 0.3f, 0.34f, 0.95f)))
		.SetPressed(FSlateColorBrush(FLinearColor(0.1f, 0.75f, 0.85f, 1.f)))
		.SetNormalPadding(FMargin(0.f))
		.SetPressedPadding(FMargin(0.f));

	const FSlateBrush* DraftNormal = GetBoxBrush(TEXT("/Game/UI/Icons/Frames/T_UI_DraftCard_Frame.T_UI_DraftCard_Frame"), FVector2D(512.f, 768.f), FMargin(0.14f), FLinearColor(0.88f, 0.94f, 1.f, 0.96f));
	const FSlateBrush* DraftHover = GetBoxBrush(TEXT("/Game/UI/Icons/Frames/T_UI_DraftCard_Frame.T_UI_DraftCard_Frame"), FVector2D(512.f, 768.f), FMargin(0.14f), FLinearColor(1.f, 1.f, 1.f, 1.f));
	const FSlateBrush* DraftPress = GetBoxBrush(TEXT("/Game/UI/Icons/Frames/T_UI_DraftCard_Frame.T_UI_DraftCard_Frame"), FVector2D(512.f, 768.f), FMargin(0.14f), FLinearColor(0.6f, 0.95f, 1.f, 1.f));
	CardButtonStyle = FButtonStyle()
		.SetNormal(DraftNormal ? *DraftNormal : FSlateBrush(FSlateColorBrush(FLinearColor(0.018f, 0.02f, 0.024f, 0.96f))))
		.SetHovered(DraftHover ? *DraftHover : FSlateBrush(FSlateColorBrush(FLinearColor(0.04f, 0.05f, 0.06f, 0.98f))))
		.SetPressed(DraftPress ? *DraftPress : FSlateBrush(FSlateColorBrush(FLinearColor(0.1f, 0.12f, 0.14f, 1.f))))
		.SetNormalPadding(FMargin(0.f))
		.SetPressedPadding(FMargin(0.f));

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return IsFlow(static_cast<uint8>(EKineticFlow::MainMenu)) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				BuildMainMenu()
			]
		]
		+ SOverlay::Slot()
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return IsFlow(static_cast<uint8>(EKineticFlow::Draft)) ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				BuildDraft()
			]
		]
		+ SOverlay::Slot()
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { return IsFlow(static_cast<uint8>(EKineticFlow::Paused)) ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				BuildPause()
			]
		]
	];
}

AKineticGameMode* SKineticMenus::GetGM() const
{
	return World.IsValid() ? World->GetAuthGameMode<AKineticGameMode>() : nullptr;
}

AKineticPlayerController* SKineticMenus::GetPC() const
{
	return World.IsValid() ? Cast<AKineticPlayerController>(UGameplayStatics::GetPlayerController(World.Get(), 0)) : nullptr;
}

bool SKineticMenus::IsFlow(uint8 Flow) const
{
	const AKineticGameMode* GM = GetGM();
	return GM && static_cast<uint8>(GM->GetFlow()) == Flow;
}

FSlateFontInfo SKineticMenus::Font(int32 Size, const char* Style) const
{
	return FCoreStyle::GetDefaultFontStyle(Style, Size);
}

TSharedRef<SWidget> SKineticMenus::MenuButton(const TAttribute<FText>& Label, const FText& Key, TFunction<void()> OnClick)
{
	return SNew(SBox)
		.WidthOverride(380.f)
		.HeightOverride(56.f)
		.Padding(FMargin(0.f, 0.f, 0.f, 10.f))
		[
			SNew(SButton)
			.ButtonStyle(&MenuButtonStyle)
			.IsFocusable(false)
			.OnClicked_Lambda([this, OnClick]() { UKineticAudioSubsystem::Play2D(World.Get(), EKineticSFX::UIClick); if (OnClick) { OnClick(); } return FReply::Handled(); })
			.OnHovered_Lambda([this]() { UKineticAudioSubsystem::Play2D(World.Get(), EKineticSFX::UIHover); })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBox).WidthOverride(4.f)
					[
						SNew(SImage).Image(&WhiteBrush).ColorAndOpacity(MCyan)
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(FMargin(18.f, 0.f))
				[
					SNew(STextBlock).Text(Label).Font(Font(18)).ColorAndOpacity(MWhite)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 16.f, 0.f))
				[
					SNew(STextBlock).Text(Key).Font(Font(11, "Regular")).ColorAndOpacity(MDim)
				]
			]
		];
}

// ---------------------------------------------------------------------------------------------------------
// Main menu
// ---------------------------------------------------------------------------------------------------------
TSharedRef<SWidget> SKineticMenus::BuildMainMenu()
{
	TSharedRef<SVerticalBox> LeftCol = SNew(SVerticalBox);
	LeftCol->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 14.f))
	[
		SNew(SBox).WidthOverride(64.f).HeightOverride(5.f).HAlign(HAlign_Left)
		[
			SNew(SImage).Image(&WhiteBrush).ColorAndOpacity(MRed)
		]
	];

	// Brand logo (T_Logo_KineticShard) with crisp typography fallback when absent.
	if (LogoBrush)
	{
		LeftCol->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(FMargin(-12.f, 0.f, 0.f, 8.f))
		[
			SNew(SBox).WidthOverride(470.f).HeightOverride(118.f)
			[
				SNew(SImage).Image(LogoBrush)
			]
		];
	}
	else
	{
		LeftCol->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("Title1", "KINETIC")).Font(Font(64)).ColorAndOpacity(MWhite)
		];
		LeftCol->AddSlot().AutoHeight().Padding(FMargin(0.f, -18.f, 0.f, 0.f))
		[
			SNew(STextBlock).Text(LOCTEXT("Title2", "SHARD")).Font(Font(64)).ColorAndOpacity(MCyan)
		];
	}

	LeftCol->AddSlot().AutoHeight().Padding(FMargin(2.f, 2.f, 0.f, 34.f))
	[
		SNew(STextBlock).Text(LOCTEXT("Tagline", "SACRIFICE  //  ACCELERATE  //  ONE HIT")).Font(Font(13, "Regular")).ColorAndOpacity(MDim)
	];
	LeftCol->AddSlot().AutoHeight()
	[
		MenuButton(FText::FromString(TEXT("TRAINING  /  E\u011E\u0130T\u0130M")), LOCTEXT("TrainingKey", "START HERE"), [this]() { if (AKineticGameMode* GM = GetGM()) { GM->bArenaSelectOpen = false; GM->StartTraining(); } })
	];
	LeftCol->AddSlot().AutoHeight()
	[
		MenuButton(LOCTEXT("Play", "PLAY"), LOCTEXT("PlayKey", "ENTER"), [this]() { if (AKineticGameMode* GM = GetGM()) { GM->bArenaSelectOpen = false; GM->StartNewRun(); } })
	];
	LeftCol->AddSlot().AutoHeight()
	[
		MenuButton(LOCTEXT("Best", "ARENA SELECT / STATS"), FText::GetEmpty(), [this]() { if (AKineticGameMode* G = GetGM()) { G->bArenaSelectOpen = !G->bArenaSelectOpen; } })
	];
	LeftCol->AddSlot().AutoHeight()
	[
		MenuButton(TAttribute<FText>::CreateLambda([this]()
		{
			UKineticGameInstance* GI = World.IsValid() ? World->GetGameInstance<UKineticGameInstance>() : nullptr;
			return FText::FromString(FString::Printf(TEXT("GRAPHICS: %s"), UKineticGameInstance::GraphicsQualityName(GI ? GI->GetGraphicsQuality() : 0)));
		}), FText::GetEmpty(), [this]()
		{
			if (UKineticGameInstance* GI = World.IsValid() ? World->GetGameInstance<UKineticGameInstance>() : nullptr)
			{
				GI->CycleGraphicsQuality();
			}
		})
	];
	if (KeyArtBrush)
	{
		LeftCol->AddSlot().AutoHeight()
		[
			MenuButton(TAttribute<FText>::CreateLambda([this]()
			{
				return FText::FromString(bShowKeyArtBackdrop ? TEXT("BACKDROP: KEY ART") : TEXT("BACKDROP: LIVE ARENA"));
			}), FText::GetEmpty(), [this]()
			{
				bShowKeyArtBackdrop = !bShowKeyArtBackdrop;
			})
		];
	}
	LeftCol->AddSlot().AutoHeight()
	[
		MenuButton(LOCTEXT("Quit", "QUIT"), FText::GetEmpty(), [this]() { if (AKineticGameMode* GM = GetGM()) { GM->QuitGame(); } })
	];
	LeftCol->AddSlot().AutoHeight().Padding(FMargin(0.f, 24.f, 0.f, 0.f))
	[
		SNew(STextBlock)
		.Font(Font(12, "Regular"))
		.ColorAndOpacity(MDim)
		.Text_Lambda([this]()
		{
			AKineticGameMode* GM = GetGM();
			UKineticGameInstance* GI = GM ? GM->GetGameInstance<UKineticGameInstance>() : nullptr;
			const UKineticSaveGame* Save = GI ? GI->GetSave() : nullptr;
			if (!Save || Save->BestRunScore <= 0)
			{
				return LOCTEXT("NoRun", "BEST RUN  --  NO RECORD YET");
			}
			return FText::FromString(FString::Printf(TEXT("BEST RUN  %s PTS  //  %d ARENAS  //  %s"),
				*WithThousands(Save->BestRunScore), Save->BestRunArenas, *KineticFormatTime(Save->BestRunTime)));
		})
	];
	// Framed 16:9 Key Art showcase plate at the bottom of the left panel (click to toggle full-screen Key Art splash).
	if (KeyArtBrush)
	{
		LeftCol->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(FMargin(0.f, 22.f, 0.f, 0.f))
		[
			SNew(SBox).WidthOverride(380.f).HeightOverride(196.f)
			[
				SNew(SBorder)
				.BorderImage(Panel9SliceBrush ? Panel9SliceBrush : static_cast<const FSlateBrush*>(&PanelBrush))
				.Padding(FMargin(6.f))
				[
					SNew(SImage).Image(KeyArtBrush)
				]
			]
		];
	}

	return SNew(SOverlay)
		// Optional full-screen 1080p Key Art splash backdrop (toggled from Main Menu; live orbiting arena stays default).
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			SNew(SImage)
			.Image(KeyArtBrush ? KeyArtBrush : static_cast<const FSlateBrush*>(&PanelBrush))
			.Visibility_Lambda([this]() { return (KeyArtBrush && bShowKeyArtBackdrop) ? EVisibility::Visible : EVisibility::Collapsed; })
		]
		// Left gradient-free dark slab so the orbiting arena stays visible on the right.
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill)
		[
			SNew(SBox).WidthOverride(620.f)
			[
				SNew(SBorder).BorderImage(&PanelBrush).Padding(FMargin(82.f, 0.f, 40.f, 0.f)).VAlign(VAlign_Center)
				[
					LeftCol
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 90.f, 0.f))
		[
			SNew(SBox)
			.Visibility_Lambda([this]() { AKineticGameMode* G = GetGM(); return (G && G->bArenaSelectOpen) ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				BuildBestTimes()
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(FMargin(0.f, 0.f, 50.f, 40.f))
		[
			SNew(STextBlock)
			.Justification(ETextJustify::Right)
			.Font(Font(11, "Regular"))
			.ColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.55f))
			.Text(LOCTEXT("Controls", "WASD MOVE  //  SPACE JUMP (x2)  //  CTRL SLIDE  //  SHIFT SENSORY BOOST\nLMB KATANA + DEFLECT  //  F / MOUSE4 CARD ATTACK  //  RMB SACRIFICE\nV / MMB THROW  //  E BLINK-STRIKE  //  Q / WHEEL SWITCH CARD\nR RESET  //  ESC / P PAUSE"))
		];
}

TSharedRef<SWidget> SKineticMenus::BuildBestTimes()
{
	// ARENA SELECT (click a row to start a run there) + lifetime stats + achievements.
	auto GIOf = [this]() -> UKineticGameInstance*
	{
		AKineticGameMode* GM = GetGM();
		return GM ? GM->GetGameInstance<UKineticGameInstance>() : nullptr;
	};
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 6.f))
	[
		SNew(STextBlock).Text(LOCTEXT("SelectTitle", "ARENA SELECT")).Font(Font(20)).ColorAndOpacity(MWhite)
	];
	Rows->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 12.f))
	[
		SNew(STextBlock).Text(LOCTEXT("SelectHint", "CLICK AN ARENA TO START A RUN THERE")).Font(Font(10, "Regular")).ColorAndOpacity(MDim)
	];
	for (int32 i = 0; i < 8; ++i)
	{
		Rows->AddSlot().AutoHeight().Padding(FMargin(0.f, 2.f))
		[
			SNew(SBox).HeightOverride(40.f)
			[
				SNew(SButton)
				.ButtonStyle(&MenuButtonStyle)
				.IsFocusable(false)
				.OnHovered_Lambda([this]() { UKineticAudioSubsystem::Play2D(World.Get(), EKineticSFX::UIHover); })
				.OnClicked_Lambda([this, i]()
				{
					UKineticAudioSubsystem::Play2D(World.Get(), EKineticSFX::UIClick);
					if (AKineticGameMode* GM = GetGM())
					{
						GM->bArenaSelectOpen = false;
						GM->StartNewRun(i);
					}
					return FReply::Handled();
				})
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(FMargin(14.f, 0.f, 0.f, 0.f))
					[
						SNew(STextBlock).Font(Font(13)).ColorAndOpacity(MWhite)
						.Text_Lambda([this, i]()
						{
							AKineticGameMode* GM = GetGM();
							const AArenaManager* Arena = GM ? GM->GetArena() : nullptr;
							const FArenaLayout* L = Arena ? Arena->GetLayoutAt(i) : nullptr;
							return FText::FromString(FString::Printf(TEXT("%02d  %s%s"), i + 1, L ? *L->Name : TEXT("---"), (L && L->bBoss) ? TEXT("  [BOSS]") : TEXT("")));
						})
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(20.f, 0.f, 16.f, 0.f))
					[
						SNew(STextBlock).Font(Font(13, "Regular")).ColorAndOpacity(MDim)
						.Text_Lambda([GIOf, i]()
						{
							const UKineticGameInstance* GI = GIOf();
							const float T = GI ? GI->GetBestTime(i) : -1.f;
							return FText::FromString(T > 0.f ? KineticFormatTime(T) : FString(TEXT("--:--.--")));
						})
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 6.f, 0.f))
					[
						SNew(SBox).WidthOverride(22.f).HeightOverride(22.f)
						[
							SNew(SImage)
							.Visibility_Lambda([this, GIOf, i]()
							{
								const UKineticGameInstance* GI = GIOf();
								const EMedal M = GI ? GI->GetBestMedal(i) : EMedal::None;
								return (M != EMedal::None && GetImageBrush(KineticVisuals::MedalIconPath(M), FVector2D(22.f, 22.f)))
									? EVisibility::Visible : EVisibility::Collapsed;
							})
							.Image_Lambda([this, GIOf, i]() -> const FSlateBrush*
							{
								const UKineticGameInstance* GI = GIOf();
								const EMedal M = GI ? GI->GetBestMedal(i) : EMedal::None;
								const FSlateBrush* B = GetImageBrush(KineticVisuals::MedalIconPath(M), FVector2D(22.f, 22.f));
								return B ? B : &WhiteBrush;
							})
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 12.f, 0.f))
					[
						SNew(SBox).WidthOverride(68.f)
						[
							SNew(STextBlock).Font(Font(12))
							.Text_Lambda([GIOf, i]()
							{
								const UKineticGameInstance* GI = GIOf();
								const EMedal M = GI ? GI->GetBestMedal(i) : EMedal::None;
								return FText::FromString(M == EMedal::None ? FString(TEXT("-")) : FString(KineticMedals::Name(M)));
							})
							.ColorAndOpacity_Lambda([GIOf, i]()
							{
								const UKineticGameInstance* GI = GIOf();
								const EMedal M = GI ? GI->GetBestMedal(i) : EMedal::None;
								return FSlateColor(M == EMedal::None ? MDim : KineticMedals::Color(M));
							})
						]
					]
				]
			]
		];
	}

	// Lifetime stats.
	TSharedRef<SVerticalBox> Side = SNew(SVerticalBox);
	Side->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 10.f))
	[
		SNew(STextBlock).Text(LOCTEXT("StatsTitle", "STATS")).Font(Font(20)).ColorAndOpacity(MWhite)
	];
	Side->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 22.f))
	[
		SNew(STextBlock).Font(Font(12, "Regular")).ColorAndOpacity(MWhite).LineHeightPercentage(1.25f)
		.Text_Lambda([this]()
		{
			AKineticGameMode* GM = GetGM();
			const UKineticSaveGame* S = GM ? GM->GetStatsSave() : nullptr;
			if (!S)
			{
				return FText::GetEmpty();
			}
			const int32 Mins = FMath::FloorToInt(S->TotalPlayTime / 60.f);
			return FText::FromString(FString::Printf(
				TEXT("KILLS  %s\nDEATHS  %s\nPERFECT DEFLECTS  %s\nARENAS CLEARED  %s\nRUNS  %d\nBOSS BEST  %s\nPLAY TIME  %dh %02dm"),
				*WithThousands(S->TotalKills), *WithThousands(S->TotalDeaths), *WithThousands(S->TotalPerfectDeflects),
				*WithThousands(S->TotalArenasCleared), S->TotalRuns,
				S->BossBestTime > 0.f ? *KineticFormatTime(S->BossBestTime) : TEXT("--:--.--"), Mins / 60, Mins % 60));
		})
	];
	Side->AddSlot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 8.f))
	[
		SNew(STextBlock).Font(Font(16)).ColorAndOpacity(MWhite)
		.Text_Lambda([this]()
		{
			return FText::FromString(FString::Printf(TEXT("ACHIEVEMENTS  %d / %d"), KineticAchievements::CountUnlocked(World.Get()), KineticAchievements::Num));
		})
	];
	for (int32 a = 0; a < KineticAchievements::Num; ++a)
	{
		const FKineticAchievementDef& Def = KineticAchievements::Get(a);
		const FString NameStr = Def.Name;
		const FString DescStr = Def.Description;
		const FSlateBrush* AchBrush = GetImageBrush(KineticVisuals::AchievementIconPath(static_cast<EKineticAchievement>(a)), FVector2D(22.f, 22.f));
		auto Unlocked = [this, a]() { return KineticAchievements::IsUnlocked(World.Get(), static_cast<EKineticAchievement>(a)); };
		Side->AddSlot().AutoHeight().Padding(FMargin(0.f, 2.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 10.f, 0.f))
			[
				SNew(SBox).WidthOverride(AchBrush ? 22.f : 8.f).HeightOverride(AchBrush ? 22.f : 8.f)
				[
					SNew(SImage)
					.Image(AchBrush ? AchBrush : static_cast<const FSlateBrush*>(&WhiteBrush))
					.ColorAndOpacity_Lambda([Unlocked, AchBrush]()
					{
						if (AchBrush)
						{
							return FSlateColor(Unlocked() ? FLinearColor::White : FLinearColor(0.5f, 0.55f, 0.6f, 0.28f));
						}
						return FSlateColor(Unlocked() ? MGold : FLinearColor(1.f, 1.f, 1.f, 0.12f));
					})
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(150.f)
				[
					SNew(STextBlock).Text(FText::FromString(NameStr)).Font(Font(11))
					.ColorAndOpacity_Lambda([Unlocked]() { return FSlateColor(Unlocked() ? MGold : MDim); })
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FText::FromString(DescStr)).Font(Font(10, "Regular"))
				.ColorAndOpacity_Lambda([Unlocked]() { return FSlateColor(Unlocked() ? MWhite : MDim); })
			]
		];
	}

	return SNew(SBox).WidthOverride(1120.f)
		[
			SNew(SBorder).BorderImage(Panel9SliceBrush ? Panel9SliceBrush : static_cast<const FSlateBrush*>(&PanelBrush)).Padding(FMargin(44.f, 40.f, 44.f, 38.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(0.52f).Padding(FMargin(0.f, 0.f, 30.f, 0.f))
				[
					Rows
				]
				+ SHorizontalBox::Slot().FillWidth(0.48f)
				[
					Side
				]
			]
		];
}

// ---------------------------------------------------------------------------------------------------------
// Draft
// ---------------------------------------------------------------------------------------------------------
TSharedRef<SWidget> SKineticMenus::BuildDraftCard(int32 Index)
{
	auto GetDef = [this, Index]() -> const FUpgradeDef*
	{
		const AKineticGameMode* GM = GetGM();
		if (!GM || !GM->GetDraftChoices().IsValidIndex(Index))
		{
			return nullptr;
		}
		return &Upgrades::Get(GM->GetDraftChoices()[Index]);
	};

	auto GetId = [this, Index]() -> EUpgradeId
	{
		const AKineticGameMode* GM = GetGM();
		if (!GM || !GM->GetDraftChoices().IsValidIndex(Index))
		{
			return EUpgradeId::Count;
		}
		return static_cast<EUpgradeId>(GM->GetDraftChoices()[Index]);
	};

	return SNew(SBox)
		.WidthOverride(330.f)
		.HeightOverride(330.f)
		.Padding(FMargin(12.f, 0.f))
		.Visibility_Lambda([GetDef]() { return GetDef() ? EVisibility::Visible : EVisibility::Collapsed; })
		[
			SNew(SButton)
			.ButtonStyle(&CardButtonStyle)
			.IsFocusable(false)
			.OnClicked_Lambda([this, Index]() { if (AKineticGameMode* GM = GetGM()) { GM->SelectUpgrade(Index); } return FReply::Handled(); })
			.OnHovered_Lambda([this]() { UKineticAudioSubsystem::Play2D(World.Get(), EKineticSFX::UIHover); })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(28.f, 10.f, 28.f, 0.f))
				[
					SNew(SBox).HeightOverride(4.f)
					[
						SNew(SImage).Image(&WhiteBrush).ColorAndOpacity_Lambda([GetDef]() { const FUpgradeDef* D = GetDef(); return FSlateColor(D ? D->Color : MDim); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(26.f, 16.f, 26.f, 0.f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(STextBlock).Font(Font(11, "Regular")).ColorAndOpacity(MDim)
						.Text_Lambda([GetDef]() { const FUpgradeDef* D = GetDef(); return FText::FromString(D ? D->Category : TEXT("")); })
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(STextBlock).Font(Font(13)).ColorAndOpacity(MWhite)
						.Text(FText::FromString(FString::Printf(TEXT("[%d]"), Index + 1)))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 14.f, 0.f, 8.f))
				[
					SNew(SOverlay)
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(82.f).HeightOverride(82.f)
						[
							SNew(SImage)
							.Visibility_Lambda([this, GetId]()
							{
								const EUpgradeId Id = GetId();
								return (Id != EUpgradeId::Count && GetImageBrush(KineticVisuals::UpgradeIconPath(Id), FVector2D(82.f, 82.f)))
									? EVisibility::Visible : EVisibility::Collapsed;
							})
							.Image_Lambda([this, GetId]() -> const FSlateBrush*
							{
								const EUpgradeId Id = GetId();
								const FSlateBrush* B = (Id != EUpgradeId::Count) ? GetImageBrush(KineticVisuals::UpgradeIconPath(Id), FVector2D(82.f, 82.f)) : nullptr;
								return B ? B : &WhiteBrush;
							})
						]
					]
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
					[
						SNew(STextBlock).Font(Font(44))
						.Visibility_Lambda([this, GetId]()
						{
							const EUpgradeId Id = GetId();
							return (Id != EUpgradeId::Count && GetImageBrush(KineticVisuals::UpgradeIconPath(Id), FVector2D(82.f, 82.f)))
								? EVisibility::Collapsed : EVisibility::Visible;
						})
						.Text_Lambda([GetDef]() { const FUpgradeDef* D = GetDef(); return FText::FromString(D ? D->Glyph : TEXT("")); })
						.ColorAndOpacity_Lambda([GetDef]() { const FUpgradeDef* D = GetDef(); return FSlateColor(D ? D->Color : MDim); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(16.f, 6.f))
				[
					SNew(STextBlock).Font(Font(18)).ColorAndOpacity(MWhite)
					.Text_Lambda([GetDef]() { const FUpgradeDef* D = GetDef(); return FText::FromString(D ? D->Name : TEXT("")); })
				]
				+ SVerticalBox::Slot().FillHeight(1.f).Padding(FMargin(26.f, 8.f, 26.f, 20.f))
				[
					SNew(STextBlock).Font(Font(13, "Regular")).ColorAndOpacity(FLinearColor(0.75f, 0.8f, 0.84f, 1.f))
					.AutoWrapText(true).Justification(ETextJustify::Center)
					.Text_Lambda([GetDef]() { const FUpgradeDef* D = GetDef(); return FText::FromString(D ? D->Description : TEXT("")); })
				]
			]
		];
}

TSharedRef<SWidget> SKineticMenus::BuildDraft()
{
	auto Result = [this]() -> const FArenaResult*
	{
		const AKineticGameMode* GM = GetGM();
		return GM ? &GM->GetLastResult() : nullptr;
	};

	return SNew(SBorder).BorderImage(&ScrimBrush).HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Font(Font(14)).ColorAndOpacity(MDim)
				.Text_Lambda([Result]()
				{
					const FArenaResult* R = Result();
					return FText::FromString(R ? FString::Printf(TEXT("ARENA %02d  //  %s  //  CLEARED"), R->RunArenaNumber, *R->Name) : FString());
				})
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 4.f))
			[
				SNew(STextBlock).Font(Font(64)).ColorAndOpacity(MWhite)
				.Text_Lambda([Result]() { const FArenaResult* R = Result(); return FText::FromString(R ? KineticFormatTime(R->Time) : FString()); })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 14.f, 0.f))
				[
					SNew(SBox).WidthOverride(50.f).HeightOverride(50.f)
					[
						SNew(SImage)
						.Visibility_Lambda([this, Result]()
						{
							const FArenaResult* R = Result();
							return (R && GetImageBrush(KineticVisuals::MedalIconPath(R->Medal), FVector2D(50.f, 50.f)))
								? EVisibility::Visible : EVisibility::Collapsed;
						})
						.Image_Lambda([this, Result]() -> const FSlateBrush*
						{
							const FArenaResult* R = Result();
							const FSlateBrush* B = R ? GetImageBrush(KineticVisuals::MedalIconPath(R->Medal), FVector2D(50.f, 50.f)) : nullptr;
							return B ? B : &WhiteBrush;
						})
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(Font(30))
					.Text_Lambda([Result]()
					{
						const FArenaResult* R = Result();
						return FText::FromString(R ? FString::Printf(TEXT("%s MEDAL"), KineticMedals::Name(R->Medal)) : FString());
					})
					.ColorAndOpacity_Lambda([Result]() { const FArenaResult* R = Result(); return FSlateColor(R ? KineticMedals::Color(R->Medal) : MDim); })
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 8.f))
			[
				SNew(STextBlock).Font(Font(12, "Regular")).ColorAndOpacity(MDim)
				.Text_Lambda([Result]()
				{
					const FArenaResult* R = Result();
					if (!R)
					{
						return FText::GetEmpty();
					}
					return FText::FromString(FString::Printf(TEXT("CYBER %s   //   GOLD %s   //   SILVER %s   //   BEST %s"),
						*KineticFormatTime(R->AceTime), *KineticFormatTime(R->GoldTime), *KineticFormatTime(R->SilverTime),
						R->BestTime > 0.f ? *KineticFormatTime(R->BestTime) : TEXT("--")));
				})
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Font(Font(16)).ColorAndOpacity(MGold).Text(LOCTEXT("NewBest", "NEW PERSONAL BEST"))
				.Visibility_Lambda([Result]() { const FArenaResult* R = Result(); return (R && R->bNewBest) ? EVisibility::Visible : EVisibility::Collapsed; })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 6.f, 0.f, 34.f))
			[
				SNew(STextBlock).Font(Font(14)).ColorAndOpacity(MCyan)
				.Text_Lambda([this, Result]()
				{
					const FArenaResult* R = Result();
					const AKineticGameMode* GM = GetGM();
					return FText::FromString((R && GM) ? FString::Printf(TEXT("+%s PTS   //   RUN %s PTS"), *WithThousands(R->ScoreGained), *WithThousands(GM->GetRunScore())) : FString());
				})
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0.f, 0.f, 0.f, 16.f))
			[
				SNew(STextBlock).Font(Font(16)).ColorAndOpacity(MWhite).Text(LOCTEXT("Choose", "CHOOSE AN UPGRADE   [1] [2] [3]"))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth() [ BuildDraftCard(0) ]
				+ SHorizontalBox::Slot().AutoWidth() [ BuildDraftCard(1) ]
				+ SHorizontalBox::Slot().AutoWidth() [ BuildDraftCard(2) ]
			]
		];
}

// ---------------------------------------------------------------------------------------------------------
// Pause
// ---------------------------------------------------------------------------------------------------------
UKineticSaveGame* SKineticMenus::GetSave() const
{
	UKineticGameInstance* GI = World.IsValid() ? World->GetGameInstance<UKineticGameInstance>() : nullptr;
	return GI ? GI->GetSave() : nullptr;
}

void SKineticMenus::ApplySettings(bool bPersist) const
{
	if (UKineticGameInstance* GI = World.IsValid() ? World->GetGameInstance<UKineticGameInstance>() : nullptr)
	{
		GI->ApplyUserSettings(World.Get());
		if (bPersist)
		{
			GI->Persist();
		}
	}
}

TSharedRef<SWidget> SKineticMenus::SettingSlider(TFunction<FString()> Label, TFunction<float()> Get01, TFunction<void(float)> Set01, TFunction<void()> ResetDefault)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 10.f, 0.f, 2.f))
		[
			SNew(STextBlock).Font(Font(12)).ColorAndOpacity(MDim)
			.Text_Lambda([Label]() { return FText::FromString(Label ? Label() : FString()); })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SSlider)
				.IsFocusable(false)
				.SliderBarColor(FLinearColor(1.f, 1.f, 1.f, 0.18f))
				.SliderHandleColor(MCyan)
				.Value_Lambda([Get01]() { return Get01 ? Get01() : 0.f; })
				.OnValueChanged_Lambda([this, Set01](float V) { if (Set01) { Set01(V); ApplySettings(false); } })
				.OnMouseCaptureEnd_Lambda([this]() { ApplySettings(true); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(10.f, 0.f, 0.f, 0.f))
			[
				SNew(SBox).WidthOverride(70.f).HeightOverride(26.f)
				[
					SNew(SButton).ButtonStyle(&MenuButtonStyle).IsFocusable(false).HAlign(HAlign_Center).VAlign(VAlign_Center)
					.OnClicked_Lambda([this, ResetDefault]() { if (ResetDefault) { ResetDefault(); ApplySettings(true); } return FReply::Handled(); })
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("RESET"))).Font(Font(10)).ColorAndOpacity(MWhite)
					]
				]
			]
		];
}

TSharedRef<SWidget> SKineticMenus::BuildSettingsColumn()
{
	auto Pct = [](float V) { return FMath::RoundToInt(V * 100.f); };
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 4.f))
		[
			SNew(STextBlock).Text(LOCTEXT("Settings", "SETTINGS")).Font(Font(16)).ColorAndOpacity(MWhite)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SettingSlider(
				[this]() { const UKineticSaveGame* S = GetSave(); return FString::Printf(TEXT("MOUSE SENSITIVITY   x%.2f"), S ? S->SensitivityMultiplier : 0.f); },
				[this]() { const UKineticSaveGame* S = GetSave(); return KineticTuning::SensitivityToSlider(S ? S->SensitivityMultiplier : KineticTuning::SensitivityDefault); },
				[this](float V) { if (UKineticSaveGame* S = GetSave()) { S->SensitivityMultiplier = KineticTuning::SliderToSensitivity(V); } },
				[this]() { if (UKineticSaveGame* S = GetSave()) { S->SensitivityMultiplier = KineticTuning::SensitivityDefault; } })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SettingSlider(
				[this]() { const UKineticSaveGame* S = GetSave(); return FString::Printf(TEXT("BASE FOV   %d"), FMath::RoundToInt(S ? S->BaseFOV : KineticTuning::FOVDefault)); },
				[this]() { const UKineticSaveGame* S = GetSave(); return FMath::GetRangePct(KineticTuning::FOVMin, KineticTuning::FOVMax, S ? S->BaseFOV : KineticTuning::FOVDefault); },
				[this](float V) { if (UKineticSaveGame* S = GetSave()) { S->BaseFOV = FMath::RoundToFloat(FMath::Lerp(KineticTuning::FOVMin, KineticTuning::FOVMax, V)); } },
				[this]() { if (UKineticSaveGame* S = GetSave()) { S->BaseFOV = KineticTuning::FOVDefault; } })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SettingSlider(
				[this, Pct]() { const UKineticSaveGame* S = GetSave(); return FString::Printf(TEXT("SCREEN SHAKE   %d%%"), Pct(S ? S->ShakeIntensity : 1.f)); },
				[this]() { const UKineticSaveGame* S = GetSave(); return S ? S->ShakeIntensity : 1.f; },
				[this](float V) { if (UKineticSaveGame* S = GetSave()) { S->ShakeIntensity = V; } },
				[this]() { if (UKineticSaveGame* S = GetSave()) { S->ShakeIntensity = 1.f; } })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SettingSlider(
				[this, Pct]() { const UKineticSaveGame* S = GetSave(); return FString::Printf(TEXT("MASTER VOLUME   %d%%"), Pct(S ? S->MasterVolume : 1.f)); },
				[this]() { const UKineticSaveGame* S = GetSave(); return S ? S->MasterVolume : 1.f; },
				[this](float V) { if (UKineticSaveGame* S = GetSave()) { S->MasterVolume = V; } },
				[this]() { if (UKineticSaveGame* S = GetSave()) { S->MasterVolume = 1.f; } })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SettingSlider(
				[this, Pct]() { const UKineticSaveGame* S = GetSave(); return FString::Printf(TEXT("SFX VOLUME   %d%%"), Pct(S ? S->SfxVolume : 1.f)); },
				[this]() { const UKineticSaveGame* S = GetSave(); return S ? S->SfxVolume : 1.f; },
				[this](float V) { if (UKineticSaveGame* S = GetSave()) { S->SfxVolume = V; } },
				[this]() { if (UKineticSaveGame* S = GetSave()) { S->SfxVolume = 1.f; } })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SettingSlider(
				[this, Pct]() { const UKineticSaveGame* S = GetSave(); return FString::Printf(TEXT("MUSIC VOLUME   %d%%"), Pct(S ? S->MusicVolume : 0.7f)); },
				[this]() { const UKineticSaveGame* S = GetSave(); return S ? S->MusicVolume : 0.7f; },
				[this](float V) { if (UKineticSaveGame* S = GetSave()) { S->MusicVolume = V; } },
				[this]() { if (UKineticSaveGame* S = GetSave()) { S->MusicVolume = 0.7f; } })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 16.f, 0.f, 0.f))
		[
			MenuButton(TAttribute<FText>::CreateLambda([this]()
			{
				const UKineticSaveGame* S = GetSave();
				return FText::FromString(FString::Printf(TEXT("SPEEDRUN GHOST: %s"), (!S || S->bGhostEnabled) ? TEXT("ON") : TEXT("OFF")));
			}), FText::GetEmpty(), [this]()
			{
				if (UKineticSaveGame* S = GetSave())
				{
					S->bGhostEnabled = !S->bGhostEnabled;
					ApplySettings(true);
				}
			})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 8.f, 0.f, 0.f))
		[
			MenuButton(TAttribute<FText>::CreateLambda([this]()
			{
				const UKineticSaveGame* S = GetSave();
				return FText::FromString(FString::Printf(TEXT("SHOW FPS: %s"), (S && S->bShowFPS) ? TEXT("ON") : TEXT("OFF")));
			}), FText::GetEmpty(), [this]()
			{
				if (UKineticSaveGame* S = GetSave())
				{
					S->bShowFPS = !S->bShowFPS;
					ApplySettings(true);
				}
			})
		];
}

TSharedRef<SWidget> SKineticMenus::BuildPause()
{
	return SNew(SBorder).BorderImage(&ScrimBrush).HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(1000.f)
			[
				SNew(SBorder).BorderImage(Panel9SliceBrush ? Panel9SliceBrush : static_cast<const FSlateBrush*>(&PanelBrush)).Padding(FMargin(48.f, 34.f, 48.f, 40.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 12.f))
					[
						SNew(STextBlock).Text(LOCTEXT("Paused", "PAUSED")).Font(Font(38)).ColorAndOpacity(MWhite)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 10.f, 0.f, 20.f))
					[
						SNew(STextBlock).Font(Font(12, "Regular")).ColorAndOpacity(MDim)
						.Text_Lambda([this]()
						{
							const AKineticGameMode* GM = GetGM();
							if (!GM)
							{
								return FText::GetEmpty();
							}
							return FText::FromString(FString::Printf(TEXT("ARENA %02d   //   RUN %s PTS   //   %s TOTAL   //   %d DEATHS"),
								GM->GetRunArenaNumber(), *WithThousands(GM->GetRunScore()), *KineticFormatTime(GM->GetRunTime()), GM->GetDeaths()));
						})
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						// Left: actions
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								MenuButton(LOCTEXT("Resume", "RESUME"), LOCTEXT("ResumeKey", "ESC / P"), [this]() { if (AKineticGameMode* GM = GetGM()) { GM->TogglePause(); } })
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								MenuButton(LOCTEXT("Reset", "RESET ARENA"), LOCTEXT("ResetKey", "R"), [this]() { if (AKineticGameMode* GM = GetGM()) { GM->RequestReset(); } })
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								MenuButton(LOCTEXT("NewRun", "NEW RUN"), FText::GetEmpty(), [this]() { if (AKineticGameMode* GM = GetGM()) { GM->StartNewRun(); } })
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								MenuButton(TAttribute<FText>::CreateLambda([this]()
								{
									UKineticGameInstance* GI = World.IsValid() ? World->GetGameInstance<UKineticGameInstance>() : nullptr;
									return FText::FromString(FString::Printf(TEXT("GRAPHICS: %s"), UKineticGameInstance::GraphicsQualityName(GI ? GI->GetGraphicsQuality() : 0)));
								}), FText::GetEmpty(), [this]()
								{
									if (UKineticGameInstance* GI = World.IsValid() ? World->GetGameInstance<UKineticGameInstance>() : nullptr)
									{
										GI->CycleGraphicsQuality();
									}
								})
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								MenuButton(LOCTEXT("MainMenu", "MAIN MENU"), FText::GetEmpty(), [this]() { if (AKineticGameMode* GM = GetGM()) { GM->ReturnToMainMenu(); } })
							]
							// Owned upgrades
							+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 14.f, 0.f, 0.f))
							[
								SNew(SBox).WidthOverride(380.f)
								[
									SNew(STextBlock).Font(Font(11, "Regular")).ColorAndOpacity(FLinearColor(0.7f, 0.75f, 0.8f, 1.f)).AutoWrapText(true)
									.Text_Lambda([this]()
									{
										const AKineticGameMode* GM = GetGM();
										const AKineticCharacter* Char = (GM && World.IsValid()) ? Cast<AKineticCharacter>(UGameplayStatics::GetPlayerPawn(World.Get(), 0)) : nullptr;
										const UUpgradeManagerComponent* Up = Char ? Char->GetUpgrades() : nullptr;
										if (!Up || Up->GetOwned().Num() == 0)
										{
											return LOCTEXT("NoUpgrades", "UPGRADES: NONE YET. CLEAR AN ARENA TO DRAFT ONE.");
										}
										FString S = TEXT("UPGRADES: ");
										for (int32 i = 0; i < Up->GetOwned().Num(); ++i)
										{
											S += Upgrades::Get(Up->GetOwned()[i]).Name;
											if (i + 1 < Up->GetOwned().Num())
											{
												S += TEXT("  //  ");
											}
										}
										return FText::FromString(S);
									})
								]
							]
						]
						// Right: settings
						+ SHorizontalBox::Slot().FillWidth(1.f).Padding(FMargin(44.f, 0.f, 0.f, 0.f))
						[
							BuildSettingsColumn()
						]
					]
					// Controls table
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 22.f, 0.f, 0.f))
					[
						BuildControlsTable()
					]
				]
			]
		];
}

TSharedRef<SWidget> SKineticMenus::BuildControlsTable()
{
	struct FRow { const TCHAR* Key; const TCHAR* Action; };
	static const FRow Rows[] = {
		{ TEXT("W A S D"), TEXT("MOVE") },
		{ TEXT("SPACE"), TEXT("JUMP  (x2 IN AIR)") },
		{ TEXT("CTRL"), TEXT("SLIDE  (+SPACE = SLIDE-JUMP)") },
		{ TEXT("SHIFT  (HOLD)"), TEXT("SENSORY BOOST  -  SLOW TIME") },
		{ TEXT("LMB"), TEXT("KATANA SLASH  /  DEFLECT") },
		{ TEXT("V  /  MMB"), TEXT("THROW KATANA") },
		{ TEXT("E"), TEXT("BLINK-STRIKE TO KATANA") },
		{ TEXT("F  /  MOUSE 4"), TEXT("SOUL CARD ATTACK") },
		{ TEXT("RMB"), TEXT("SACRIFICE CARD  (SPECIAL MOVE)") },
		{ TEXT("Q  /  WHEEL"), TEXT("SWITCH CARD") },
		{ TEXT("R"), TEXT("RESET ARENA") },
		{ TEXT("ESC  /  P"), TEXT("PAUSE") },
	};
	constexpr int32 NumRows = UE_ARRAY_COUNT(Rows);
	constexpr int32 PerCol = (NumRows + 1) / 2;

	TSharedRef<SHorizontalBox> Columns = SNew(SHorizontalBox);
	for (int32 Col = 0; Col < 2; ++Col)
	{
		TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
		for (int32 i = Col * PerCol; i < FMath::Min(NumRows, (Col + 1) * PerCol); ++i)
		{
			Box->AddSlot().AutoHeight().Padding(FMargin(0.f, 3.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(150.f)
					[
						SNew(SBorder).BorderImage(&WhiteBrush).BorderBackgroundColor(FLinearColor(0.2f, 0.85f, 1.f, 0.16f))
						.Padding(FMargin(10.f, 3.f)).HAlign(HAlign_Center)
						[
							SNew(STextBlock).Text(FText::FromString(Rows[i].Key)).Font(Font(13)).ColorAndOpacity(MCyan)
						]
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(FMargin(14.f, 0.f, 0.f, 0.f))
				[
					SNew(STextBlock).Text(FText::FromString(Rows[i].Action)).Font(Font(13, "Regular")).ColorAndOpacity(MWhite)
				]
			];
		}
		Columns->AddSlot().FillWidth(1.f).Padding(FMargin(Col == 0 ? 0.f : 24.f, 0.f, 0.f, 0.f))
		[
			Box
		];
	}

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0.f, 0.f, 0.f, 8.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(4.f).HeightOverride(18.f)
				[
					SNew(SImage).Image(&WhiteBrush).ColorAndOpacity(MCyan)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(10.f, 0.f, 0.f, 0.f))
			[
				SNew(STextBlock).Text(LOCTEXT("ControlsHeader", "CONTROLS")).Font(Font(16)).ColorAndOpacity(MWhite)
			]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Columns
		];
}

#undef LOCTEXT_NAMESPACE
