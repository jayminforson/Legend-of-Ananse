// Legend of Ananse

#include "AnansePauseMenuWidget.h"
#include "AnanseCharacter.h"
#include "AnanseGameMode.h"
#include "AnansePlayerController.h"
#include "AnanseSettings.h"
#include "AnanseUIArt.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/ButtonSlot.h"
#include "Ananse.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "Input/Reply.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
	const FLinearColor Gold = AnanseUIArt::Gold;
	const FLinearColor Soft(0.80f, 0.74f, 0.64f);
	const TCHAR* const FirstMap = TEXT("Lvl_Prologue");

	FText OnOff(bool b) { return b ? NSLOCTEXT("Ananse", "On", "On") : NSLOCTEXT("Ananse", "Off", "Off"); }
	FText Fmt(const TCHAR* Pattern, const FText& Value) { return FText::Format(FText::FromString(Pattern), Value); }

	template<typename T> void Cycle(T& Value, int32 Count, int32 Dir)
	{
		Value = (T)(((int32)Value + Dir + Count) % Count);
	}
}

// ---------------------------------------------------------------- button

UAnanseMenuButton::UAnanseMenuButton()
{
	OnClicked.AddDynamic(this, &UAnanseMenuButton::HandleClicked);
}

void UAnanseMenuButton::HandleClicked()
{
	if (OnRowClicked)
	{
		OnRowClicked(Row);
	}
}

// ---------------------------------------------------------------- menu

void UAnansePauseMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Backdrop (dusk haze over the live village, or the misty forest), the portrait, and the framed panel
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	Backdrop = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Backdrop"));
	if (UOverlaySlot* S = Root->AddChildToOverlay(Backdrop)) { S->SetHorizontalAlignment(HAlign_Fill); S->SetVerticalAlignment(VAlign_Fill); }
	Portrait = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Portrait"));
	if (const FSlateBrush* B = AnanseUIArt::Image(TEXT("T_UI_PortraitAnanse"))) { Portrait->SetBrush(*B); }
	PortraitBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PortraitBox"));
	PortraitBox->SetWidthOverride(640.f);
	PortraitBox->SetHeightOverride(521.f);
	PortraitBox->AddChild(Portrait);
	if (UOverlaySlot* S = Root->AddChildToOverlay(PortraitBox)) { S->SetHorizontalAlignment(HAlign_Right); S->SetVerticalAlignment(VAlign_Bottom); S->SetPadding(FMargin(0.f, 0.f, 40.f, 0.f)); }

	PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelSize"));
	PanelSize->SetWidthOverride(760.f);
	PanelSize->SetMaxDesiredHeight(780.f);
	if (UOverlaySlot* S = Root->AddChildToOverlay(PanelSize)) { S->SetHorizontalAlignment(HAlign_Center); S->SetVerticalAlignment(VAlign_Center); }
	PanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	if (const FSlateBrush* B = AnanseUIArt::Box(TEXT("T_UI_Panel"), 0.27f))
	{
		PanelBorder->SetBrush(*B);
		PanelBorder->SetBrushColor(FLinearColor::White);
	}
	else
	{
		PanelBorder->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.72f));
	}
	PanelBorder->SetPadding(FMargin(64.f, 36.f));
	PanelSize->AddChild(PanelBorder);

	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("Scroll"));
	Scroll->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::AnimatedScroll);
	Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);
	Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	PanelBorder->SetContent(Scroll);
	Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Box"));
	Scroll->AddChild(Box);
	SetIsFocusable(true);
	Build();
}

void UAnansePauseMenuWidget::AddImage(const TCHAR* Texture, const FVector2D& Size)
{
	const FSlateBrush* B = AnanseUIArt::Image(Texture);
	if (!B)
	{
		return;
	}
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Img->SetBrush(*B);
	USizeBox* Sized = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Sized->SetWidthOverride(Size.X);
	Sized->SetHeightOverride(Size.Y);
	Sized->AddChild(Img);
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Sized))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0.f, 6.f));
	}
}

void UAnansePauseMenuWidget::AddFooter()
{
	// PS4 prompts: Cross select, Circle back
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	auto Item = [this, Row](const TCHAR* Icon, const FText& Text)
	{
		if (const FSlateBrush* B = AnanseUIArt::Image(Icon))
		{
			UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Img->SetBrush(*B);
			Img->SetDesiredSizeOverride(FVector2D(26.f));
			if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Img)) { S->SetVerticalAlignment(VAlign_Center); S->SetPadding(FMargin(14.f, 0.f, 6.f, 0.f)); }
		}
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(Text);
		T->SetFont(AnanseUIArt::BodyFont(16));
		T->SetColorAndOpacity(FSlateColor(Soft));
		if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(T)) { S->SetVerticalAlignment(VAlign_Center); }
	};
	Item(TEXT("T_UI_PadCross"), NSLOCTEXT("Ananse", "FooterSelect", "Select"));
	if (Page != EAnanseMenuPage::Main)
	{
		Item(TEXT("T_UI_PadCircle"), NSLOCTEXT("Ananse", "FooterBack", "Back"));
	}
	if (Page == EAnanseMenuPage::Settings)
	{
		Item(TEXT("T_UI_PadOptions"), NSLOCTEXT("Ananse", "FooterChange", "D-pad left / right: change"));
	}
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Row))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
	}
}

void UAnansePauseMenuWidget::StyleRows()
{
	// The focused row sits on the gold band, in gold; the rest in cream
	const int32 Focus = GetFocusedRow();
	if (Focus == StyledFocus)
	{
		return;
	}
	StyledFocus = Focus;
	const FSlateBrush* Band = AnanseUIArt::Image(TEXT("T_UI_Highlight"));
	for (int32 i = 0; i < Buttons.Num(); ++i)
	{
		UAnanseMenuButton* B = Buttons[i];
		if (!B || !B->GetIsEnabled())
		{
			continue;
		}
		FButtonStyle Style = B->GetStyle();
		FSlateBrush None;
		None.DrawAs = ESlateBrushDrawType::NoDrawType;
		Style.SetNormal(i == Focus && Band ? *Band : None);
		Style.SetHovered(Band ? *Band : None);
		Style.SetPressed(Band ? *Band : None);
		Style.SetNormalPadding(FMargin(12.f, 4.f));
		Style.SetPressedPadding(FMargin(12.f, 4.f));
		B->SetStyle(Style);
		if (B->Text)
		{
			B->Text->SetColorAndOpacity(FSlateColor(i == Focus ? Gold : AnanseUIArt::Cream));
		}
	}
}

void UAnansePauseMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (PendingFocus > 0 && --PendingFocus == 0 && GetFocusedRow() == INDEX_NONE && Buttons.Num() > 0 && Buttons[0])
	{
		if (APlayerController* PC = GetOwningPlayer()) { Buttons[0]->SetUserFocus(PC); }
		Buttons[0]->SetKeyboardFocus();
	}
	StyleRows();
}

void UAnansePauseMenuWidget::ShowPage(EAnanseMenuPage NewPage)
{
	Page = NewPage;
	CaptureRow = INDEX_NONE;
	StyledFocus = -2;
	if (Backdrop)
	{
		// The start menu (and its pages) over the hazy dusk village; in play, the misty forest with Ananse
		const bool bInPlay = !bMainMenu;
		if (const FSlateBrush* B = AnanseUIArt::Image(bInPlay ? TEXT("T_UI_ForestMist") : TEXT("T_UI_DuskHaze")))
		{
			Backdrop->SetBrush(*B);
			Backdrop->SetColorAndOpacity(FLinearColor::White);
		}
		PortraitBox->SetVisibility(bInPlay && Page == EAnanseMenuPage::Pause ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (UOverlaySlot* S = Cast<UOverlaySlot>(PanelSize->Slot))
		{
			const bool bLeft = bInPlay && Page == EAnanseMenuPage::Pause;
			S->SetHorizontalAlignment(bLeft ? HAlign_Left : HAlign_Center);
			S->SetPadding(bLeft ? FMargin(110.f, 0.f, 0.f, 0.f) : FMargin(0.f));
			PanelSize->SetWidthOverride(bLeft ? 560.f : 760.f);
		}
	}
	if (Box)
	{
		Build();
		FocusFirstButton(GetOwningPlayer());
	}
}

void UAnansePauseMenuWidget::AddHeading(const FText& Text, int32 Size, const FLinearColor& Color, bool bCentre)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(Text);
	// Big headings in Cinzel, the small print in Alegreya Sans
	T->SetFont(Size >= 24 ? AnanseUIArt::TitleFont(Size) : AnanseUIArt::BodyFont(Size + 2, false));
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetAutoWrapText(true);
	T->SetShadowOffset(FVector2D(1.5f, 2.f));
	T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f));
	T->SetJustification(bCentre ? ETextJustify::Center : ETextJustify::Left);
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(T))
	{
		S->SetHorizontalAlignment(bCentre ? HAlign_Center : HAlign_Left);
		S->SetPadding(FMargin(0.f, 2.f, 0.f, 10.f));
	}
}

void UAnansePauseMenuWidget::AddRow(TFunction<FText()> Label, TFunction<void(int32)> Change, bool bOption)
{
	const int32 Index = Rows.Num();
	FRow& Row = Rows.AddDefaulted_GetRef();
	Row.Label = MoveTemp(Label);
	Row.Change = MoveTemp(Change);
	Row.bOption = bOption;

	UAnanseMenuButton* Button = WidgetTree->ConstructWidget<UAnanseMenuButton>(UAnanseMenuButton::StaticClass());
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetFont(AnanseUIArt::BodyFont(Page == EAnanseMenuPage::Main || Page == EAnanseMenuPage::Pause ? 26 : 18));
	Text->SetColorAndOpacity(FSlateColor(AnanseUIArt::Cream));
	Text->SetShadowOffset(FVector2D(1.f, 1.5f));
	Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	Text->SetJustification(Page == EAnanseMenuPage::Pause ? ETextJustify::Left : ETextJustify::Center);
	Button->SetContent(Text);
	if (UButtonSlot* BS = Cast<UButtonSlot>(Button->GetContentSlot()))
	{
		BS->SetHorizontalAlignment(Page == EAnanseMenuPage::Pause ? HAlign_Left : HAlign_Center);
		BS->SetPadding(FMargin(Page == EAnanseMenuPage::Pause ? 18.f : 0.f, 2.f));
	}
	{
		FButtonStyle Style = Button->GetStyle();
		FSlateBrush None;
		None.DrawAs = ESlateBrushDrawType::NoDrawType;
		Style.SetNormal(None);
		Style.SetDisabled(None);
		if (const FSlateBrush* Band = AnanseUIArt::Image(TEXT("T_UI_Highlight"))) { Style.SetHovered(*Band); Style.SetPressed(*Band); }
		Button->SetStyle(Style);
	}
	Button->Text = Text;
	Button->Row = Index;
	Button->OnRowClicked = [this](int32 R)
	{
		if (Rows.IsValidIndex(R) && Rows[R].Change)
		{
			Rows[R].Change(+1);
			RefreshLabels();
		}
	};
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Button))
	{
		S->SetPadding(FMargin(0.f, 2.f));
		S->SetHorizontalAlignment(HAlign_Fill);
	}
	Buttons.Add(Button);
}

void UAnansePauseMenuWidget::AddDisabledRow(const FText& Label)
{
	AddRow([Label]() { return Label; }, [](int32) {});
	UAnanseMenuButton* B = Buttons.Last();
	B->SetIsEnabled(false);
	if (B->Text) { B->Text->SetColorAndOpacity(FSlateColor(AnanseUIArt::Dim)); }
}

void UAnansePauseMenuWidget::Build()
{
	Box->ClearChildren();
	Rows.Reset();
	Buttons.Reset();
	UAnanseSettingsSave& S = AnanseSettings::Get();
	auto Changed = []() { AnanseSettings::Save(); AnanseSettings::ApplyGraphics(); };

	switch (Page)
	{
	case EAnanseMenuPage::Main:
	{
		AddHeading(NSLOCTEXT("Ananse", "GameTitleTop", "THE LEGEND OF"), 26, Gold);
		AddHeading(NSLOCTEXT("Ananse", "GameTitle", "ANANSE"), 64, Gold);
		AddImage(TEXT("T_UI_TitleWeb"), FVector2D(110.f, 60.f));
		const UAnanseProgressSave* Web = AnanseSettings::LoadProgress();
		AddRow([]() { return NSLOCTEXT("Ananse", "NewJourney", "New Journey"); }, [this](int32) { NewGame(); });
		if (Web)
		{
			AddRow([]() { return NSLOCTEXT("Ananse", "Continue", "Continue"); }, [this](int32) { Continue(); });
		}
		else
		{
			AddDisabledRow(NSLOCTEXT("Ananse", "Continue", "Continue"));
		}
		AddRow([]() { return NSLOCTEXT("Ananse", "Options", "Options"); }, [this](int32) { ShowPage(EAnanseMenuPage::Settings); });
		AddRow([]() { return NSLOCTEXT("Ananse", "Credits", "Credits"); }, [this](int32) { ShowPage(EAnanseMenuPage::Credits); });
		AddRow([]() { return NSLOCTEXT("Ananse", "QuitGame", "Quit"); }, [this](int32) { Quit(); });
		AddImage(TEXT("T_UI_Divider"), FVector2D(420.f, 40.f));
		if (Web)
		{
			const FText Where = FText::FromString(Web->PlaceName.IsEmpty() ? Web->MapName : Web->PlaceName);
			AddHeading(FText::Format(NSLOCTEXT("Ananse", "NtontanSaved", "Ananse Ntontan - the web holds your tale: {0}"), Where), 12, Soft);
		}
		AddFooter();
		break;
	}
	case EAnanseMenuPage::Pause:
	{
		AddHeading(NSLOCTEXT("Ananse", "PauseTitle", "Paused"), 34, Gold, false);
		AddImage(TEXT("T_UI_Divider"), FVector2D(300.f, 30.f));
		// (Map, Skill Web, Inventory and Journal slot in here once the hub, skill web and charms exist)
		AddRow([]() { return NSLOCTEXT("Ananse", "Resume", "Resume"); }, [this](int32) { Resume(); });
		AddRow([]() { return NSLOCTEXT("Ananse", "Settings", "Settings"); }, [this](int32) { ShowPage(EAnanseMenuPage::Settings); });
		AddRow([]() { return NSLOCTEXT("Ananse", "RestartShrine", "Restart from shrine"); }, [this](int32) { RestartFromShrine(); });
		AddRow([]() { return NSLOCTEXT("Ananse", "QuitTitle", "Quit to title"); }, [this](int32) { ToMainMenu(); });
		AddFooter();
		break;
	}
	case EAnanseMenuPage::Credits:
	{
		AddHeading(NSLOCTEXT("Ananse", "CreditsTitle", "Credits"), 30, Gold);
		AddImage(TEXT("T_UI_Divider"), FVector2D(360.f, 34.f));
		AddHeading(NSLOCTEXT("Ananse", "CreditsBody",
			"Legend of Ananse\nCreated by Jaymin\n\nAkan cultural advisers - credited here once the reviews are signed off\n\n"
			"Built with Unreal Engine 5\nCode, grey box, UI art and story drafts: Jaymin with Claude\n\n"
			"Told in the spirit of Anansesem, the spider stories of the Akan people"), 15, AnanseUIArt::Cream);
		AddRow([]() { return NSLOCTEXT("Ananse", "Back", "Back"); }, [this](int32) { Back(); });
		AddFooter();
		break;
	}
	case EAnanseMenuPage::Settings:
	{
		AddHeading(NSLOCTEXT("Ananse", "SettingsTitle", "Settings"), 30, Gold);
		AddImage(TEXT("T_UI_Divider"), FVector2D(360.f, 34.f));
		AddRow([&S]() { return Fmt(TEXT("Difficulty: {0}"), AnanseSettings::DifficultyName(S.Difficulty)); },
			[&S, Changed](int32 Dir) { Cycle(S.Difficulty, 4, Dir); Changed(); }, true);
		AddRow([&S]()
			{
				const TCHAR* Names[] = { TEXT("Low"), TEXT("Medium"), TEXT("Custom (Medium detail, Low shadows and effects)") };
				return Fmt(TEXT("Graphics quality: {0}"), FText::FromString(Names[(int32)S.Quality]));
			},
			[&S, Changed](int32 Dir) { Cycle(S.Quality, 3, Dir); Changed(); }, true);
		AddRow([&S]() { return FText::Format(NSLOCTEXT("Ananse", "ResScale", "Resolution scale: {0}%"), FText::AsNumber(S.ResolutionScale)); },
			[&S, Changed](int32 Dir)
			{
				static const int32 Steps[] = { 50, 60, 67, 75, 85, 100 };
				int32 i = 0;
				while (i < 5 && Steps[i] < S.ResolutionScale) { ++i; }
				S.ResolutionScale = Steps[(i + Dir + 6) % 6];
				Changed();
			}, true);
		AddRow([&S]() { return FText::Format(NSLOCTEXT("Ananse", "CamSpeed", "Camera sensitivity: {0}"), FText::AsNumber(S.CameraSensitivity)); },
			[&S, Changed](int32 Dir)
			{
				static const float Steps[] = { 0.25f, 0.5f, 0.75f, 1.f, 1.25f, 1.5f, 2.f };
				int32 i = 0;
				while (i < 6 && Steps[i] < S.CameraSensitivity - 0.01f) { ++i; }
				S.CameraSensitivity = Steps[(i + Dir + 7) % 7];
				Changed();
			}, true);
		AddRow([&S]() { return Fmt(TEXT("Invert camera Y: {0}"), OnOff(S.bInvertY)); }, [&S, Changed](int32) { S.bInvertY = !S.bInvertY; Changed(); }, true);
		AddRow([&S]() { return Fmt(TEXT("Subtitles (with speaker names): {0}"), OnOff(S.bSubtitles)); }, [&S, Changed](int32) { S.bSubtitles = !S.bSubtitles; Changed(); }, true);
		AddRow([&S]()
			{
				const TCHAR* Names[] = { TEXT("Off"), TEXT("Half"), TEXT("Full") };
				return Fmt(TEXT("Camera shake: {0}"), FText::FromString(Names[FMath::Clamp(S.CameraShake, 0, 2)]));
			},
			[&S, Changed](int32 Dir) { S.CameraShake = (S.CameraShake + Dir + 3) % 3; Changed(); }, true);
		AddRow([&S]() { return Fmt(TEXT("Colour-blind-safe danger markers: {0}"), OnOff(S.bColourBlindMarkers)); }, [&S, Changed](int32) { S.bColourBlindMarkers = !S.bColourBlindMarkers; Changed(); }, true);
		AddRow([&S]() { return Fmt(TEXT("Strikes: {0}"), S.bHoldToRepeat ? NSLOCTEXT("Ananse", "Hold", "hold the button to keep striking") : NSLOCTEXT("Ananse", "Press", "press for each strike")); },
			[&S, Changed](int32) { S.bHoldToRepeat = !S.bHoldToRepeat; Changed(); }, true);
		AddRow([&S]() { return Fmt(TEXT("VSync (60 fps cap): {0}"), OnOff(S.bVSync)); }, [&S, Changed](int32) { S.bVSync = !S.bVSync; Changed(); }, true);
		AddRow([&S]() { return Fmt(TEXT("Name labels: {0}"), OnOff(S.bNameLabels)); }, [&S, Changed](int32) { S.bNameLabels = !S.bNameLabels; Changed(); }, true);
		AddRow([]() { return NSLOCTEXT("Ananse", "ControlsPage", "Controls: PS4 button legend and remapping"); }, [this](int32) { ShowPage(EAnanseMenuPage::Controls); });
		AddRow([]() { return NSLOCTEXT("Ananse", "GlossaryPage", "Twi glossary"); }, [this](int32) { ShowPage(EAnanseMenuPage::Glossary); });
		AddRow([]() { return NSLOCTEXT("Ananse", "Back", "Back"); }, [this](int32) { Back(); });
		AddFooter();
		break;
	}
	case EAnanseMenuPage::Controls:
	{
		AddHeading(NSLOCTEXT("Ananse", "ControlsTitle", "Controls"), 30, Gold);
		AddImage(TEXT("T_UI_Divider"), FVector2D(360.f, 34.f));
		AddHeading(NSLOCTEXT("Ananse", "ControlsFixed", "Move: left stick / W A S D     Camera: right stick / mouse     Pause: Options / Esc"), 12, Soft);
		for (const FAnanseControl& Control : AnanseSettings::Controls())
		{
			const FName Id = Control.Id;
			AddRow([this, Id]()
				{
					for (const FAnanseControl& C : AnanseSettings::Controls())
					{
						if (C.Id != Id) { continue; }
						return FText::Format(NSLOCTEXT("Ananse", "ControlRow", "{0}:   pad {1}   |   keys {2}"), C.Label,
							AnanseSettings::KeyName(AnanseSettings::PadKey(C)), AnanseSettings::KeyName(AnanseSettings::KeyboardKey(C)));
					}
					return FText::GetEmpty();
				},
				[this](int32) { CaptureRow = GetFocusedRow(); RefreshLabels(); });
		}
		AddRow([]() { return NSLOCTEXT("Ananse", "ResetControls", "Reset all controls to the defaults"); },
			[](int32)
			{
				AnanseSettings::Get().PadKeys.Reset();
				AnanseSettings::Get().KeyboardKeys.Reset();
				AnanseSettings::Save();
			});
		AddRow([]() { return NSLOCTEXT("Ananse", "Back", "Back"); }, [this](int32) { Back(); });
		AddHeading(NSLOCTEXT("Ananse", "RemapHelp", "To remap: select a control with Cross, then press the new pad button - or a key on the keyboard to change its key. Options / Esc cancels."), 11, Soft);
		break;
	}
	case EAnanseMenuPage::Glossary:
	{
		AddHeading(NSLOCTEXT("Ananse", "GlossaryTitle", "Twi glossary"), 30, Gold);
		AddImage(TEXT("T_UI_Divider"), FVector2D(360.f, 34.f));
		AddHeading(NSLOCTEXT("Ananse", "GlossaryBody",
			"Anansesem - spider stories: the tales of Kweku Ananse, told in the evening\n"
			"Kweku Ananse - the spider, trickster and storyteller (Kweku: a boy born on Wednesday)\n"
			"Ananse Ntontan - the spider's web, an Adinkra symbol of wisdom and creativity (your save)\n"
			"Adinkra - Akan symbols, each carrying a proverb or idea\n"
			"Nyame (Onyankopon) - the Sky God, who kept all the stories\n"
			"Owuo - Death\n"
			"Ntikuma - Ananse's son\n"
			"Aso - Ananse's wife\n"
			"Ya Nsia - Ananse's mother\n"
			"Onini - the python\n"
			"Odenkyem - the crocodile\n"
			"Osebo - the leopard\n"
			"Mmoboro - the hornets\n"
			"Mmoatia - the little forest spirits\n"
			"Tano - the river, and the god who lives in it\n"
			"Sunsum - the spirit's strength (Ananse's Health bar)\n"
			"Adwene - the mind (the teal orb: a calm mind, ready to Slip)\n"
			"Honhom - the breath of spirit (the violet orb: Odomankoma's Wake)"), 13, AnanseUIArt::Cream, false);
		AddRow([]() { return NSLOCTEXT("Ananse", "Back", "Back"); }, [this](int32) { Back(); });
		AddFooter();
		break;
	}
	}
	RefreshLabels();
}

void UAnansePauseMenuWidget::RefreshLabels()
{
	for (int32 i = 0; i < Rows.Num() && i < Buttons.Num(); ++i)
	{
		if (!Buttons[i]->Text)
		{
			continue;
		}
		FText Label = Rows[i].Label ? Rows[i].Label() : FText::GetEmpty();
		if (i == CaptureRow)
		{
			Label = FText::Format(NSLOCTEXT("Ananse", "Capturing", "{0}   >> press the new button or key <<"), Label);
		}
		else if (Rows[i].bOption)
		{
			Label = FText::Format(NSLOCTEXT("Ananse", "OptionArrows", "<  {0}  >"), Label);
		}
		Buttons[i]->Text->SetText(Label);
	}
}

TArray<FString> UAnansePauseMenuWidget::GetRowLabels() const
{
	TArray<FString> Out;
	for (const UAnanseMenuButton* B : Buttons)
	{
		Out.Add(B && B->Text ? B->Text->GetText().ToString() : FString());
	}
	return Out;
}

int32 UAnansePauseMenuWidget::GetFocusedRow() const
{
	for (int32 i = 0; i < Buttons.Num(); ++i)
	{
		if (Buttons[i] && (Buttons[i]->HasKeyboardFocus() || Buttons[i]->HasAnyUserFocus()))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

void UAnansePauseMenuWidget::FocusFirstButton(APlayerController* PC)
{
	PendingFocus = 2; // again on the next frames, once the new rows are in the window
	if (Buttons.Num() > 0 && Buttons[0])
	{
		if (PC)
		{
			Buttons[0]->SetUserFocus(PC);
		}
		Buttons[0]->SetKeyboardFocus();
	}
}

FReply UAnansePauseMenuWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// Remapping: the next button or key is the new binding
	if (CaptureRow != INDEX_NONE)
	{
		const FKey Key = InKeyEvent.GetKey();
		const TArray<FAnanseControl>& Controls = AnanseSettings::Controls();
		if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right)
		{
			CaptureRow = INDEX_NONE;
		}
		else if (Controls.IsValidIndex(CaptureRow) && !Key.IsAxis1D() && !Key.IsAxis2D() && Key != EKeys::Gamepad_Special_Left)
		{
			const bool bPad = Key.IsGamepadKey();
			// Stick directions move; they can't be buttons (stick clicks L3 / R3 can)
			if (!bPad || !Key.ToString().Contains(TEXT("Stick_")))
			{
				(bPad ? AnanseSettings::Get().PadKeys : AnanseSettings::Get().KeyboardKeys).Add(Controls[CaptureRow].Id, Key);
				AnanseSettings::Save();
				UE_LOG(LogAnanse, Log, TEXT("Remapped %s (%s) to %s"), *Controls[CaptureRow].Id.ToString(), bPad ? TEXT("pad") : TEXT("keys"), *Key.ToString());
				CaptureRow = INDEX_NONE;
			}
		}
		RefreshLabels();
		// Rebuild Ananse's bindings at once
		if (APlayerController* PC = GetOwningPlayer())
		{
			if (AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(PC->GetPawn()))
			{
				Ananse->ApplyButtonBindings();
			}
		}
		return FReply::Handled();
	}
	// Left / right change the focused setting
	const FKey Key = InKeyEvent.GetKey();
	const bool bLeft = Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Left || Key == EKeys::Gamepad_LeftStick_Left;
	const bool bRight = Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Right || Key == EKeys::Gamepad_LeftStick_Right;
	if (bLeft || bRight)
	{
		const int32 Focused = GetFocusedRow();
		if (Rows.IsValidIndex(Focused) && Rows[Focused].bOption && Rows[Focused].Change)
		{
			Rows[Focused].Change(bRight ? +1 : -1);
			RefreshLabels();
			return FReply::Handled();
		}
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

FReply UAnansePauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right || Key == EKeys::P)
	{
		Back();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAnansePauseMenuWidget::Back()
{
	switch (Page)
	{
	case EAnanseMenuPage::Controls:
	case EAnanseMenuPage::Glossary:
		ShowPage(EAnanseMenuPage::Settings);
		break;
	case EAnanseMenuPage::Credits:
		ShowPage(EAnanseMenuPage::Main);
		break;
	case EAnanseMenuPage::Settings:
		ShowPage(bMainMenu ? EAnanseMenuPage::Main : EAnanseMenuPage::Pause);
		break;
	case EAnanseMenuPage::Pause:
		Resume();
		break;
	default:
		break; // the main menu stays until a choice is made
	}
}

void UAnansePauseMenuWidget::Resume()
{
	if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(GetOwningPlayer()))
	{
		PC->SetPauseMenuOpen(false);
	}
}

void UAnansePauseMenuWidget::Continue()
{
	const UAnanseProgressSave* Web = AnanseSettings::LoadProgress();
	if (!Web)
	{
		return;
	}
	UE_LOG(LogAnanse, Log, TEXT("MENU Continue: %s / %s"), *Web->MapName, *Web->ShrineName);
	Resume();
	const FString Options = Web->ShrineName.IsEmpty() ? FString() : FString::Printf(TEXT("shrine=%s"), *Web->ShrineName);
	UGameplayStatics::OpenLevel(this, FName(*Web->MapName), true, Options);
}

void UAnansePauseMenuWidget::NewGame()
{
	UE_LOG(LogAnanse, Log, TEXT("MENU New Game"));
	AnanseSettings::ClearProgress();
	const bool bJustStart = bFreshStart && UGameplayStatics::GetCurrentLevelName(this) == FirstMap;
	Resume();
	if (!bJustStart)
	{
		UGameplayStatics::OpenLevel(this, FirstMap);
	}
}

void UAnansePauseMenuWidget::RestartFromShrine()
{
	AAnansePlayerController* PC = Cast<AAnansePlayerController>(GetOwningPlayer());
	if (!PC)
	{
		return;
	}
	PC->SetPauseMenuOpen(false);
	if (AAnanseGameMode* GameMode = GetWorld()->GetAuthGameMode<AAnanseGameMode>())
	{
		GameMode->RespawnAtCheckpoint(PC);
	}
}

void UAnansePauseMenuWidget::ToMainMenu()
{
	Resume();
	UGameplayStatics::OpenLevel(this, FirstMap, true, TEXT("menu=1"));
}

void UAnansePauseMenuWidget::Quit()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
