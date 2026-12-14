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
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "AnanseShrine.h"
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

	// Full-screen, like the art direction (Docs/art-direction/ref_menus.jpg): the scene (live village at dusk,
	// misty forest, or a shrine room) fills a gold-filigree frame; the content sits straight on it
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	auto Fill = [Root](UWidget* W, const FMargin& Pad = FMargin(0.f))
	{
		if (UOverlaySlot* S = Root->AddChildToOverlay(W)) { S->SetHorizontalAlignment(HAlign_Fill); S->SetVerticalAlignment(VAlign_Fill); S->SetPadding(Pad); }
	};
	Backdrop = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Backdrop"));
	Fill(Backdrop);

	Portrait = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Portrait"));
	if (const FSlateBrush* B = AnanseUIArt::Image(TEXT("T_UI_PortraitAnanse"))) { Portrait->SetBrush(*B); }
	PortraitBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PortraitBox"));
	PortraitBox->SetWidthOverride(900.f);
	PortraitBox->SetHeightOverride(733.f);
	PortraitBox->AddChild(Portrait);
	if (UOverlaySlot* S = Root->AddChildToOverlay(PortraitBox)) { S->SetHorizontalAlignment(HAlign_Right); S->SetVerticalAlignment(VAlign_Bottom); S->SetPadding(FMargin(0.f, 0.f, 30.f, 24.f)); }

	// Cobwebs in the top corners (pause menu)
	WebLeft = MakeImage(TEXT("T_UI_Cobweb"), FVector2D(420.f), 0.8f);
	WebRight = MakeImage(TEXT("T_UI_Cobweb"), FVector2D(420.f), 0.8f);
	WebRight->SetRenderTransform(FWidgetTransform(FVector2D::ZeroVector, FVector2D(-1.f, 1.f), FVector2D::ZeroVector, 0.f));
	if (UOverlaySlot* S = Root->AddChildToOverlay(WebLeft)) { S->SetHorizontalAlignment(HAlign_Left); S->SetVerticalAlignment(VAlign_Top); S->SetPadding(FMargin(24.f)); }
	if (UOverlaySlot* S = Root->AddChildToOverlay(WebRight)) { S->SetHorizontalAlignment(HAlign_Right); S->SetVerticalAlignment(VAlign_Top); S->SetPadding(FMargin(24.f)); }

	// A dark veil behind the text pages (settings, controls, journal...)
	Scrim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Scrim"));
	Scrim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.55f));
	Fill(Scrim);

	PageCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PageCanvas"));
	Fill(PageCanvas, FMargin(40.f));

	// The page's title at the top, on a gold underline (all pages but the start and pause menus)
	TopTitle = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TopTitle"));
	if (UOverlaySlot* S = Root->AddChildToOverlay(TopTitle)) { S->SetHorizontalAlignment(HAlign_Center); S->SetVerticalAlignment(VAlign_Top); S->SetPadding(FMargin(0.f, 46.f, 0.f, 0.f)); }

	PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelSize"));
	PanelSize->SetWidthOverride(760.f);
	if (UOverlaySlot* S = Root->AddChildToOverlay(PanelSize)) { S->SetHorizontalAlignment(HAlign_Center); S->SetVerticalAlignment(VAlign_Center); }
	PanelBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	{
		FSlateBrush None;
		None.DrawAs = ESlateBrushDrawType::NoDrawType;
		PanelBorder->SetBrush(None);
	}
	PanelBorder->SetPadding(FMargin(0.f));
	PanelSize->AddChild(PanelBorder);

	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("Scroll"));
	Scroll->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::AnimatedScroll);
	Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);
	Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	PanelBorder->SetContent(Scroll);
	Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Box"));
	Scroll->AddChild(Box);

	// The frame over everything, and the button prompts along its bottom edge
	Frame = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Frame"));
	if (const FSlateBrush* B = AnanseUIArt::Box(TEXT("T_UI_ScreenFrame"), 0.25f)) { Frame->SetBrush(*B); }
	Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
	Fill(Frame, FMargin(14.f));
	FooterBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Footer"));
	if (UOverlaySlot* S = Root->AddChildToOverlay(FooterBox)) { S->SetHorizontalAlignment(HAlign_Center); S->SetVerticalAlignment(VAlign_Bottom); S->SetPadding(FMargin(0.f, 0.f, 0.f, 40.f)); }

	SetIsFocusable(true);
	Build();
}

UImage* UAnansePauseMenuWidget::MakeImage(const TCHAR* Texture, const FVector2D& Size, float Opacity)
{
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (const FSlateBrush* B = AnanseUIArt::Image(Texture))
	{
		FSlateBrush Sized = *B;
		Sized.ImageSize = Size; // the brush's own size: boxes lay it out at this size
		Img->SetBrush(Sized);
	}
	Img->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, Opacity));
	Img->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Img;
}

UTextBlock* UAnansePauseMenuWidget::MakeText(const FText& Text, const FSlateFontInfo& Font, const FLinearColor& Color)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(Text);
	T->SetFont(Font);
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetShadowOffset(FVector2D(1.5f, 2.f));
	T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.75f));
	return T;
}

void UAnansePauseMenuWidget::SetTopTitle(const FText& Title)
{
	TopTitle->ClearChildren();
	if (Title.IsEmpty())
	{
		TopTitle->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	TopTitle->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UVerticalBoxSlot* S = TopTitle->AddChildToVerticalBox(MakeText(Title, AnanseUIArt::TitleFont(34), Gold))) { S->SetHorizontalAlignment(HAlign_Center); }
	if (UVerticalBoxSlot* S = TopTitle->AddChildToVerticalBox(MakeImage(TEXT("T_UI_Underline"), FVector2D(900.f, 40.f)))) { S->SetHorizontalAlignment(HAlign_Center); }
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
	// PS4 prompts along the frame's bottom edge: Cross select, Circle back
	FooterBox->ClearChildren();
	auto Item = [this](const TCHAR* Icon, const FText& Text)
	{
		if (const FSlateBrush* B = AnanseUIArt::Image(Icon))
		{
			UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Img->SetBrush(*B);
			Img->SetDesiredSizeOverride(FVector2D(28.f));
			if (UHorizontalBoxSlot* S = FooterBox->AddChildToHorizontalBox(Img)) { S->SetVerticalAlignment(VAlign_Center); S->SetPadding(FMargin(22.f, 0.f, 8.f, 0.f)); }
		}
		if (UHorizontalBoxSlot* S = FooterBox->AddChildToHorizontalBox(MakeText(Text, AnanseUIArt::BodyFont(19), AnanseUIArt::Cream))) { S->SetVerticalAlignment(VAlign_Center); }
	};
	if (Page != EAnanseMenuPage::Map && Page != EAnanseMenuPage::Journal)
	{
		Item(TEXT("T_UI_PadCross"), NSLOCTEXT("Ananse", "FooterSelect", "Select"));
	}
	if (Page != EAnanseMenuPage::Main)
	{
		Item(TEXT("T_UI_PadCircle"), NSLOCTEXT("Ananse", "FooterBack", "Back"));
	}
	if (Page == EAnanseMenuPage::Settings)
	{
		Item(TEXT("T_UI_PadOptions"), NSLOCTEXT("Ananse", "FooterChange", "D-pad left / right: change"));
	}
	// Centred under the start menu, in the bottom right corner elsewhere (as in the art)
	if (UOverlaySlot* S = Cast<UOverlaySlot>(FooterBox->Slot))
	{
		const bool bCentre = Page == EAnanseMenuPage::Main;
		S->SetHorizontalAlignment(bCentre ? HAlign_Center : HAlign_Right);
		S->SetPadding(bCentre ? FMargin(0.f, 0.f, 0.f, 40.f) : FMargin(0.f, 0.f, 70.f, 40.f));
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
		if (!B)
		{
			continue;
		}
		if (B->FocusRing)
		{
			B->FocusRing->SetVisibility(i == Focus ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
			if (i == Focus && TipTitle && TipBody && Rows.IsValidIndex(i))
			{
				TipTitle->SetText(Rows[i].Label ? Rows[i].Label() : FText::GetEmpty());
				TipBody->SetText(Rows[i].Tip);
			}
			continue;
		}
		if (!B->GetIsEnabled())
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
	// Never leave the pad without a row: if focus went elsewhere (the game window came up behind another app, or a
	// mouse click on empty space), give it back to the row that last had it
	const int32 Row = GetFocusedRow();
	if (Row != INDEX_NONE)
	{
		LastFocusedRow = Row;
		RefocusWait = 0.f;
	}
	else if (PendingFocus == 0 && Buttons.Num() > 0 && (RefocusWait += InDeltaTime) > 0.2f)
	{
		RefocusWait = 0.f;
		UAnanseMenuButton* Target = Buttons.IsValidIndex(LastFocusedRow) && Buttons[LastFocusedRow] ? Buttons[LastFocusedRow] : Buttons[0];
		if (Target)
		{
			if (APlayerController* PC = GetOwningPlayer()) { Target->SetUserFocus(PC); }
			Target->SetKeyboardFocus();
		}
	}
	StyleRows();
}

void UAnansePauseMenuWidget::ShowPage(EAnanseMenuPage NewPage)
{
	LastFocusedRow = 0;
	Page = NewPage;
	CaptureRow = INDEX_NONE;
	StyledFocus = -2;
	TipTitle = nullptr;
	TipBody = nullptr;
	if (Backdrop)
	{
		// The start menu over the hazy live village; in play, the misty forest with Ananse; the charms in a shrine room
		const bool bInPlay = !bMainMenu;
		const TCHAR* Scene = Page == EAnanseMenuPage::Inventory ? TEXT("T_UI_ShrineRoom") : ((bInPlay && Page != EAnanseMenuPage::SkillWeb) ? TEXT("T_UI_ForestMist") : TEXT("T_UI_DuskHaze"));
		if (const FSlateBrush* B = AnanseUIArt::Image(Scene))
		{
			Backdrop->SetBrush(*B);
			Backdrop->SetColorAndOpacity(FLinearColor::White);
		}
		const bool bPause = Page == EAnanseMenuPage::Pause;
		const bool bFullPage = Page == EAnanseMenuPage::SkillWeb || Page == EAnanseMenuPage::Inventory || Page == EAnanseMenuPage::Map;
		const bool bTextPage = !bPause && Page != EAnanseMenuPage::Main && !bFullPage;
		PortraitBox->SetVisibility(bInPlay && bPause ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		WebLeft->SetVisibility(bPause ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		WebRight->SetVisibility(bPause ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		// The Skill Web sits on a deep sepia wash, as in the art; text pages on a plain dark one
		const bool bWeb = Page == EAnanseMenuPage::SkillWeb;
		Scrim->SetBrushColor(bWeb ? FLinearColor(0.09f, 0.06f, 0.035f, 0.86f) : FLinearColor(0.f, 0.f, 0.f, 0.55f));
		Scrim->SetVisibility(bTextPage || bWeb ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		PanelSize->SetVisibility(bFullPage ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
		PageCanvas->ClearChildren();
		PageCanvas->SetVisibility(bFullPage ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		if (UOverlaySlot* S = Cast<UOverlaySlot>(PanelSize->Slot))
		{
			S->SetHorizontalAlignment(bPause ? HAlign_Left : HAlign_Center);
			S->SetVerticalAlignment(bTextPage ? VAlign_Top : VAlign_Center);
			S->SetPadding(bPause ? FMargin(150.f, 0.f, 0.f, 40.f) : (bTextPage ? FMargin(0.f, 150.f, 0.f, 110.f) : FMargin(0.f, 0.f, 0.f, 60.f)));
			PanelSize->SetWidthOverride(bPause ? 620.f : (bTextPage ? 980.f : 760.f));
		}
	}
	if (Box)
	{
		SetTopTitle(FText::GetEmpty());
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
		S->SetHorizontalAlignment(bCentre ? HAlign_Center : HAlign_Fill);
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
	Text->SetFont(AnanseUIArt::BodyFont(Page == EAnanseMenuPage::Pause ? 34 : (Page == EAnanseMenuPage::Main ? 31 : 20)));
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
		// Carved-gold title over a faint web, as in the art
		AddImage(TEXT("T_UI_Title"), FVector2D(760.f, 223.f));
		AddImage(TEXT("T_UI_TitleWeb"), FVector2D(190.f, 100.f));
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
		AddImage(TEXT("T_UI_Divider"), FVector2D(470.f, 44.f));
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
		// "Pause Menu" with its Adinkra mark, on a gold underline; the list down the left, Ananse on the right
		UHorizontalBox* Head = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UHorizontalBoxSlot* HS = Head->AddChildToHorizontalBox(MakeText(NSLOCTEXT("Ananse", "PauseTitle", "Pause Menu"), AnanseUIArt::TitleFont(46), Gold))) { HS->SetVerticalAlignment(VAlign_Center); }
		if (UHorizontalBoxSlot* HS = Head->AddChildToHorizontalBox(MakeImage(TEXT("T_UI_HeadGlyph"), FVector2D(62.f)))) { HS->SetVerticalAlignment(VAlign_Center); HS->SetPadding(FMargin(20.f, 0.f, 0.f, 0.f)); }
		if (UVerticalBoxSlot* VS = Box->AddChildToVerticalBox(Head)) { VS->SetPadding(FMargin(14.f, 0.f, 0.f, 0.f)); }
		if (UVerticalBoxSlot* VS = Box->AddChildToVerticalBox(MakeImage(TEXT("T_UI_Underline"), FVector2D(520.f, 32.f)))) { VS->SetHorizontalAlignment(HAlign_Left); VS->SetPadding(FMargin(0.f, 0.f, 0.f, 36.f)); }
		AddRow([]() { return NSLOCTEXT("Ananse", "Resume", "Resume"); }, [this](int32) { Resume(); });
		AddRow([]() { return NSLOCTEXT("Ananse", "Map", "Map"); }, [this](int32) { ShowPage(EAnanseMenuPage::Map); });
		AddRow([]() { return NSLOCTEXT("Ananse", "SkillWeb", "Skill Web"); }, [this](int32) { ShowPage(EAnanseMenuPage::SkillWeb); });
		AddRow([]() { return NSLOCTEXT("Ananse", "Inventory", "Inventory"); }, [this](int32) { ShowPage(EAnanseMenuPage::Inventory); });
		AddRow([]() { return NSLOCTEXT("Ananse", "Journal", "Journal"); }, [this](int32) { ShowPage(EAnanseMenuPage::Journal); });
		AddRow([]() { return NSLOCTEXT("Ananse", "Settings", "Settings"); }, [this](int32) { ShowPage(EAnanseMenuPage::Settings); });
		AddRow([]() { return NSLOCTEXT("Ananse", "RestartShrine", "Restart from shrine"); }, [this](int32) { RestartFromShrine(); });
		AddRow([]() { return NSLOCTEXT("Ananse", "QuitTitle", "Quit to title"); }, [this](int32) { ToMainMenu(); });
		AddFooter();
		break;
	}
	case EAnanseMenuPage::Map: BuildMap(); AddFooter(); break;
	case EAnanseMenuPage::SkillWeb: BuildSkillWeb(); AddFooter(); break;
	case EAnanseMenuPage::Inventory: BuildInventory(); AddFooter(); break;
	case EAnanseMenuPage::Journal: BuildJournal(); AddFooter(); break;
	case EAnanseMenuPage::Credits:
	{
		SetTopTitle(NSLOCTEXT("Ananse", "CreditsTitle", "Credits"));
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
		SetTopTitle(NSLOCTEXT("Ananse", "SettingsTitle", "Settings"));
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
		AddRow([&S]() { return Fmt(TEXT("Physics: {0}"), FText::FromString(S.bJoltPhysics ? TEXT("Jolt") : TEXT("Unreal"))); }, [&S, Changed](int32) { S.bJoltPhysics = !S.bJoltPhysics; Changed(); }, true);
		AddRow([&S]() { return Fmt(TEXT("Name labels: {0}"), OnOff(S.bNameLabels)); }, [&S, Changed](int32) { S.bNameLabels = !S.bNameLabels; Changed(); }, true);
		AddRow([]() { return NSLOCTEXT("Ananse", "ControlsPage", "Controls: PS4 button legend and remapping"); }, [this](int32) { ShowPage(EAnanseMenuPage::Controls); });
		AddRow([]() { return NSLOCTEXT("Ananse", "GlossaryPage", "Twi glossary"); }, [this](int32) { GlossaryFrom = EAnanseMenuPage::Settings; ShowPage(EAnanseMenuPage::Glossary); });
		AddRow([]() { return NSLOCTEXT("Ananse", "Back", "Back"); }, [this](int32) { Back(); });
		AddFooter();
		break;
	}
	case EAnanseMenuPage::Controls:
	{
		SetTopTitle(NSLOCTEXT("Ananse", "ControlsTitle", "Controls"));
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
		AddFooter();
		AddHeading(NSLOCTEXT("Ananse", "RemapHelp", "To remap: select a control with Cross, then press the new pad button - or a key on the keyboard to change its key. Options / Esc cancels."), 11, Soft);
		break;
	}
	case EAnanseMenuPage::Glossary:
	{
		SetTopTitle(NSLOCTEXT("Ananse", "GlossaryTitle", "Twi glossary"));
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
		if (!Buttons[i] || !Buttons[i]->Text)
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
	for (int32 i = 0; i < Buttons.Num(); ++i)
	{
		const UAnanseMenuButton* B = Buttons[i];
		Out.Add(B && B->Text ? B->Text->GetText().ToString() : (Rows.IsValidIndex(i) && Rows[i].Label ? Rows[i].Label().ToString() : FString()));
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
		ShowPage(EAnanseMenuPage::Settings);
		break;
	case EAnanseMenuPage::Glossary:
		ShowPage(GlossaryFrom);
		break;
	case EAnanseMenuPage::Credits:
		ShowPage(EAnanseMenuPage::Main);
		break;
	case EAnanseMenuPage::Settings:
		ShowPage(bMainMenu ? EAnanseMenuPage::Main : EAnanseMenuPage::Pause);
		break;
	case EAnanseMenuPage::Map:
	case EAnanseMenuPage::SkillWeb:
	case EAnanseMenuPage::Inventory:
	case EAnanseMenuPage::Journal:
		ShowPage(EAnanseMenuPage::Pause);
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

// ---------------------------------------------------------------- full-screen pages

UAnanseMenuButton* UAnansePauseMenuWidget::AddCanvasButton(const FVector2D& Centre, const FVector2D& Size, UWidget* Content, const FText& Label, const FText& Tip, TFunction<void(int32)> Press)
{
	const int32 Index = Rows.Num();
	FRow& Row = Rows.AddDefaulted_GetRef();
	Row.Label = [Label]() { return Label; };
	Row.Change = MoveTemp(Press);
	Row.Tip = Tip;

	UAnanseMenuButton* Button = WidgetTree->ConstructWidget<UAnanseMenuButton>(UAnanseMenuButton::StaticClass());
	FButtonStyle Style = Button->GetStyle();
	FSlateBrush None;
	None.DrawAs = ESlateBrushDrawType::NoDrawType;
	Style.SetNormal(None); Style.SetHovered(None); Style.SetPressed(None); Style.SetDisabled(None);
	Style.SetNormalPadding(FMargin(0.f)); Style.SetPressedPadding(FMargin(0.f));
	Button->SetStyle(Style);
	UOverlay* Stack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	if (UOverlaySlot* S = Stack->AddChildToOverlay(Content)) { S->SetHorizontalAlignment(HAlign_Fill); S->SetVerticalAlignment(VAlign_Fill); }
	// Round nodes get a gold ring; slots and list entries a gold frame with a soft band
	const bool bRound = FMath::IsNearlyEqual(Size.X, Size.Y) && Size.X < 100.f;
	UImage* Ring = nullptr;
	if (bRound)
	{
		Ring = MakeImage(TEXT("T_UI_NodeFocus"), Size * 1.25f);
	}
	else
	{
		Ring = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		if (const FSlateBrush* B = AnanseUIArt::Box(TEXT("T_UI_FocusFrame"), 0.2f)) { Ring->SetBrush(*B); }
		Ring->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	Ring->SetVisibility(ESlateVisibility::Hidden);
	if (UOverlaySlot* S = Stack->AddChildToOverlay(Ring))
	{
		S->SetHorizontalAlignment(bRound ? HAlign_Center : HAlign_Fill);
		S->SetVerticalAlignment(bRound ? VAlign_Center : VAlign_Fill);
	}
	Button->SetContent(Stack);
	if (UButtonSlot* BS = Cast<UButtonSlot>(Button->GetContentSlot())) { BS->SetHorizontalAlignment(HAlign_Fill); BS->SetVerticalAlignment(VAlign_Fill); BS->SetPadding(FMargin(0.f)); }
	Button->FocusRing = Ring;
	Button->Row = Index;
	Button->OnRowClicked = [this](int32 R) { if (Rows.IsValidIndex(R) && Rows[R].Change) { Rows[R].Change(+1); } };
	if (UCanvasPanelSlot* S = PageCanvas->AddChildToCanvas(Button))
	{
		S->SetAnchors(FAnchors(0.5f, 0.5f));
		S->SetAlignment(FVector2D(0.5f, 0.5f));
		S->SetPosition(Centre);
		S->SetSize(Size);
	}
	Buttons.Add(Button);
	return Button;
}

namespace
{
	UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* W, const FVector2D& Centre, const FVector2D& Size, const FVector2D& Align = FVector2D(0.5f, 0.5f))
	{
		UCanvasPanelSlot* S = Canvas->AddChildToCanvas(W);
		S->SetAnchors(FAnchors(0.5f, 0.5f));
		S->SetAlignment(Align);
		S->SetPosition(Centre);
		S->SetSize(Size);
		return S;
	}
}

void UAnansePauseMenuWidget::BuildSkillWeb()
{
	SetTopTitle(NSLOCTEXT("Ananse", "SkillWebTitle", "Skill Web"));
	// Ananse in shadow behind the web, as in the art
	UImage* Shade = MakeImage(TEXT("T_UI_AnanseShadow"), FVector2D(760.f, 619.f), 0.95f);
	Place(PageCanvas, Shade, FVector2D(420.f, 120.f), FVector2D(760.f, 619.f));
	const FVector2D Hub(-200.f, 50.f);
	Place(PageCanvas, MakeImage(TEXT("T_UI_SkillWebBG"), FVector2D(800.f)), Hub, FVector2D(800.f));

	struct FNode { const TCHAR* Icon; FText Name; FText Tip; float Angle; float Dist; bool bLearned; };
	const float L = 1.f;
	const TArray<FNode> Nodes = {
		{ TEXT("T_UI_IconStrike"), NSLOCTEXT("Ananse", "SkStrike", "Staff Strikes"), NSLOCTEXT("Ananse", "SkStrikeTip", "Square: a three-blow staff combo. Each blow wears down Composure.\nLearned"), -135.f, 150.f, true },
		{ TEXT("T_UI_IconThrow"), NSLOCTEXT("Ananse", "SkThrow", "Staff Throw"), NSLOCTEXT("Ananse", "SkThrowTip", "R2: throw the staff. It pins an enemy, or lodges in a wall or a branch.\nLearned"), -135.f, 260.f, true },
		{ TEXT("T_UI_IconRecall"), NSLOCTEXT("Ananse", "SkRecall", "Recall"), NSLOCTEXT("Ananse", "SkRecallTip", "R1: the staff flies back to your hand.\nLearned"), -135.f, 370.f, true },
		{ TEXT("T_UI_IconPull"), NSLOCTEXT("Ananse", "SkPull", "Silk Pull"), NSLOCTEXT("Ananse", "SkPullTip", "L1: yank a light enemy or an object towards you.\nLearned"), 180.f, 150.f, true },
		{ TEXT("T_UI_IconZip"), NSLOCTEXT("Ananse", "SkZip", "Silk Zip"), NSLOCTEXT("Ananse", "SkZipTip", "L1 at a silk anchor: zip up to it - climb towers, cross gaps.\nLearned"), 180.f, 260.f, true },
		{ TEXT("T_UI_IconSlip"), NSLOCTEXT("Ananse", "SkSlip", "Slip"), NSLOCTEXT("Ananse", "SkSlipTip", "Circle: slip through a blow. Right on time, it's a Perfect Slip.\nLearned"), 180.f, 370.f, true },
		{ TEXT("T_UI_IconBind"), NSLOCTEXT("Ananse", "SkBind", "Silk Bind"), NSLOCTEXT("Ananse", "SkBindTip", "L2: bind an enemy fast - or reel a pot in beside one.\nLearned"), 135.f, 150.f, true },
		{ TEXT("T_UI_IconTwist"), NSLOCTEXT("Ananse", "SkTwist", "Twist"), NSLOCTEXT("Ananse", "SkTwistTip", "Triangle on a broken enemy: fling it into others, throw it into a hazard, or hold it as a shield.\nLearned"), 135.f, 260.f, true },
		{ TEXT("T_UI_IconWake"), NSLOCTEXT("Ananse", "SkWake", "Odomankoma's Wake"), NSLOCTEXT("Ananse", "SkWakeTip", "Every Twist fills the violet Honhom orb. What the Wake can do comes later in the tale."), 135.f, 370.f, false },
		{ TEXT("T_UI_IconLocked"), NSLOCTEXT("Ananse", "SkHeavy", "Heavy Finishers"), NSLOCTEXT("Ananse", "SkHeavyTip", "Triangle finishers at the end of a staff combo.\nComing with the new combat animations"), 0.f, 150.f, false },
		{ TEXT("T_UI_IconLocked"), NSLOCTEXT("Ananse", "SkLauncher", "Launcher"), NSLOCTEXT("Ananse", "SkLauncherTip", "Knock an enemy into the air and follow it up.\nComing with the new combat animations"), 0.f, 260.f, false },
		{ TEXT("T_UI_IconLocked"), NSLOCTEXT("Ananse", "SkSweep", "Charged Sweep"), NSLOCTEXT("Ananse", "SkSweepTip", "Hold Square for a wide sweep of the staff.\nComing with the new combat animations"), -67.5f, 200.f, false },
		{ TEXT("T_UI_IconLocked"), NSLOCTEXT("Ananse", "SkAir", "Air Combo"), NSLOCTEXT("Ananse", "SkAirTip", "Strike again and again in the air.\nComing with the new combat animations"), 67.5f, 200.f, false },
	};
	(void)L;
	// Hub: the web's heart
	Place(PageCanvas, MakeImage(TEXT("T_UI_NodeHub"), FVector2D(124.f)), Hub, FVector2D(124.f));
	for (const FNode& N : Nodes)
	{
		const float A = FMath::DegreesToRadians(N.Angle);
		const FVector2D At = Hub + FVector2D(FMath::Cos(A), FMath::Sin(A)) * N.Dist;
		UOverlay* Node = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		if (UOverlaySlot* S = Node->AddChildToOverlay(MakeImage(N.bLearned ? TEXT("T_UI_NodeLit") : TEXT("T_UI_NodeDim"), FVector2D(84.f)))) { S->SetHorizontalAlignment(HAlign_Fill); S->SetVerticalAlignment(VAlign_Fill); }
		UImage* Icon = MakeImage(N.Icon, FVector2D(54.f), N.bLearned ? 1.f : 0.5f);
		if (UOverlaySlot* S = Node->AddChildToOverlay(Icon)) { S->SetHorizontalAlignment(HAlign_Center); S->SetVerticalAlignment(VAlign_Center); }
		AddCanvasButton(At, FVector2D(84.f), Node, N.Name, N.Tip, [](int32) {});
	}
	// Branch names on the arc
	auto Branch = [this, Hub](const FText& Name, float AngleDeg)
	{
		const float A = FMath::DegreesToRadians(AngleDeg);
		UTextBlock* T = MakeText(Name, AnanseUIArt::BodyFont(24), AnanseUIArt::Cream);
		Place(PageCanvas, T, Hub + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 455.f, FVector2D(180.f, 34.f), FVector2D(1.f, 0.5f))->SetAutoSize(true);
	};
	Branch(NSLOCTEXT("Ananse", "BrCombat", "Combat"), -135.f);
	Branch(NSLOCTEXT("Ananse", "BrTraversal", "Traversal"), 180.f);
	Branch(NSLOCTEXT("Ananse", "BrTrickster", "Trickster"), 135.f);
	// The tooltip, beside the web
	UBorder* Tip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Tip->SetBrushColor(FLinearColor(0.03f, 0.02f, 0.015f, 0.88f));
	Tip->SetPadding(FMargin(22.f, 14.f));
	UVerticalBox* TipBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	TipTitle = MakeText(FText::GetEmpty(), AnanseUIArt::BodyFont(24, true), Gold);
	TipBody = MakeText(FText::GetEmpty(), AnanseUIArt::BodyFont(19), AnanseUIArt::Cream);
	TipBody->SetAutoWrapText(true);
	TipBox->AddChildToVerticalBox(TipTitle);
	TipBox->AddChildToVerticalBox(TipBody);
	Tip->SetContent(TipBox);
	Place(PageCanvas, Tip, FVector2D(330.f, 250.f), FVector2D(470.f, 150.f));
}

void UAnansePauseMenuWidget::BuildInventory()
{
	SetTopTitle(NSLOCTEXT("Ananse", "InventoryTitle", "Inventory / Asuman Charms"));
	// The staff, big, on the left; its slot and the three charm slots
	Place(PageCanvas, MakeImage(TEXT("T_UI_IconStaff"), FVector2D(220.f, 330.f)), FVector2D(-700.f, 40.f), FVector2D(220.f, 330.f));
	auto Label = [this](const FText& Text, const FVector2D& At)
	{
		Place(PageCanvas, MakeText(Text, AnanseUIArt::BodyFont(22), AnanseUIArt::Cream), At, FVector2D(260.f, 30.f), FVector2D(0.5f, 1.f))->SetAutoSize(true);
	};
	{
		UOverlay* Slot = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		if (UOverlaySlot* S = Slot->AddChildToOverlay(MakeImage(TEXT("T_UI_Slot"), FVector2D(170.f, 280.f)))) { S->SetHorizontalAlignment(HAlign_Fill); S->SetVerticalAlignment(VAlign_Fill); }
		if (UOverlaySlot* S = Slot->AddChildToOverlay(MakeImage(TEXT("T_UI_IconStaff"), FVector2D(140.f, 210.f)))) { S->SetHorizontalAlignment(HAlign_Center); S->SetVerticalAlignment(VAlign_Center); }
		Label(NSLOCTEXT("Ananse", "PrimaryStaff", "Primary Staff"), FVector2D(-440.f, -120.f));
		AddCanvasButton(FVector2D(-440.f, 25.f), FVector2D(170.f, 280.f), Slot, NSLOCTEXT("Ananse", "PrimaryStaff", "Primary Staff"),
			NSLOCTEXT("Ananse", "PrimaryStaffTip", "Ananse's palm-wood staff: strike, throw, recall. Equipped."), [](int32) {});
	}
	for (int32 i = 0; i < 3; ++i)
	{
		const FVector2D At(-200.f, -60.f + i * 160.f);
		const FText Name = FText::Format(NSLOCTEXT("Ananse", "CharmSlot", "Charm Slot {0}"), FText::AsNumber(i + 1));
		Label(Name, At - FVector2D(0.f, 62.f));
		AddCanvasButton(At, FVector2D(110.f), MakeImage(TEXT("T_UI_Slot"), FVector2D(110.f)), Name,
			NSLOCTEXT("Ananse", "CharmSlotTip", "Empty. Asuman charms you find can be worn here."), [](int32) {});
	}
	// Asuman: the charms of the tale
	UBorder* ListBack = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	if (const FSlateBrush* B = AnanseUIArt::Box(TEXT("T_UI_Slot"), 0.12f)) { ListBack->SetBrush(*B); ListBack->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.92f)); }
	Place(PageCanvas, ListBack, FVector2D(390.f, 70.f), FVector2D(640.f, 600.f));
	Place(PageCanvas, MakeText(NSLOCTEXT("Ananse", "Asuman", "Asuman"), AnanseUIArt::BodyFont(28), Gold), FVector2D(390.f, -260.f), FVector2D(200.f, 40.f))->SetAutoSize(true);
	struct FCharm { const TCHAR* Icon; FText Name; FText Effect; };
	const TArray<FCharm> Charms = {
		{ TEXT("T_UI_CharmNtontan"), NSLOCTEXT("Ananse", "ChNtontan", "Ntontan Charm"), NSLOCTEXT("Ananse", "ChNtontanFx", "Longer silk binds") },
		{ TEXT("T_UI_CharmOsebo"), NSLOCTEXT("Ananse", "ChOsebo", "Osebo Pelt"), NSLOCTEXT("Ananse", "ChOseboFx", "Quicker slips") },
		{ TEXT("T_UI_CharmBia"), NSLOCTEXT("Ananse", "ChBia", "Bia Water"), NSLOCTEXT("Ananse", "ChBiaFx", "Health slowly returns near water") },
	};
	for (int32 i = 0; i < Charms.Num(); ++i)
	{
		const FCharm& C = Charms[i];
		UHorizontalBox* Entry = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UHorizontalBoxSlot* S = Entry->AddChildToHorizontalBox(MakeImage(C.Icon, FVector2D(84.f), 0.55f))) { S->SetVerticalAlignment(VAlign_Center); S->SetPadding(FMargin(16.f, 0.f)); }
		UVerticalBox* Words = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Words->AddChildToVerticalBox(MakeText(C.Name, AnanseUIArt::BodyFont(26, true), AnanseUIArt::Cream));
		Words->AddChildToVerticalBox(MakeText(C.Effect, AnanseUIArt::BodyFont(19), AnanseUIArt::Dim));
		if (UHorizontalBoxSlot* S = Entry->AddChildToHorizontalBox(Words)) { S->SetVerticalAlignment(VAlign_Center); }
		AddCanvasButton(FVector2D(390.f, -150.f + i * 120.f), FVector2D(600.f, 104.f), Entry, C.Name,
			FText::Format(NSLOCTEXT("Ananse", "CharmTip", "{0}. Not found yet - it waits further along the tale."), C.Effect), [](int32) {});
	}
	UBorder* Tip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Tip->SetBrushColor(FLinearColor(0.03f, 0.02f, 0.015f, 0.0f));
	UVerticalBox* TipBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	TipTitle = MakeText(FText::GetEmpty(), AnanseUIArt::BodyFont(22, true), Gold);
	TipBody = MakeText(FText::GetEmpty(), AnanseUIArt::BodyFont(18), AnanseUIArt::Cream);
	TipBody->SetAutoWrapText(true);
	TipBox->AddChildToVerticalBox(TipTitle);
	TipBox->AddChildToVerticalBox(TipBody);
	Tip->SetContent(TipBox);
	Place(PageCanvas, Tip, FVector2D(390.f, 280.f), FVector2D(580.f, 110.f));
}

void UAnansePauseMenuWidget::BuildMap()
{
	SetTopTitle(FText::FromString(UGameplayStatics::GetCurrentLevelName(this) == TEXT("Lvl_Act1_Tano") ? TEXT("Map - the Tano river") : TEXT("Map - the village")));
	APawn* Pawn = GetOwningPlayer() ? GetOwningPlayer()->GetPawn() : nullptr;
	const float Span = 6500.f; // cm across the map
	const FVector2D MapSize(760.f, 760.f);
	if (Pawn)
	{
		// One top-down look at the land round Ananse, north (+X) up
		if (!MapTarget)
		{
			MapTarget = NewObject<UTextureRenderTarget2D>(this);
			MapTarget->InitAutoFormat(1024, 1024);
		}
		USceneCaptureComponent2D* Cap = NewObject<USceneCaptureComponent2D>(this);
		Cap->ProjectionType = ECameraProjectionMode::Orthographic;
		Cap->OrthoWidth = Span;
		Cap->TextureTarget = MapTarget;
		Cap->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		Cap->bCaptureEveryFrame = false;
		Cap->bCaptureOnMovement = false;
		Cap->RegisterComponentWithWorld(GetWorld());
		Cap->SetWorldLocationAndRotation(Pawn->GetActorLocation() + FVector(0.f, 0.f, 6000.f), FRotator(-90.f, 0.f, 0.f));
		Cap->CaptureScene();
		Cap->DestroyComponent();
		UImage* MapImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		MapImg->SetBrushResourceObject(MapTarget);
		MapImg->SetVisibility(ESlateVisibility::HitTestInvisible);
		UBorder* MapFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		if (const FSlateBrush* B = AnanseUIArt::Box(TEXT("T_UI_Slot"), 0.06f)) { MapFrame->SetBrush(*B); }
		MapFrame->SetPadding(FMargin(14.f));
		Place(PageCanvas, MapFrame, FVector2D(0.f, 40.f), MapSize + FVector2D(28.f));
		Place(PageCanvas, MapImg, FVector2D(0.f, 40.f), MapSize);
		// Shrines (gold marks) and Ananse (an arrow, the way he faces)
		auto ToMap = [&](const FVector& World)
		{
			const FVector D = World - Pawn->GetActorLocation();
			return FVector2D(D.Y, -D.X) / Span * MapSize.X + FVector2D(0.f, 40.f);
		};
		for (TActorIterator<AAnanseShrine> It(GetWorld()); It; ++It)
		{
			const FVector2D P = ToMap(It->GetActorLocation());
			if (FMath::Abs(P.X) < MapSize.X / 2 && FMath::Abs(P.Y - 40.f) < MapSize.Y / 2)
			{
				Place(PageCanvas, MakeImage(TEXT("T_UI_HeadGlyph"), FVector2D(40.f)), P, FVector2D(40.f));
			}
		}
		UImage* Arrow = MakeImage(TEXT("T_UI_IconJump"), FVector2D(54.f));
		Arrow->SetColorAndOpacity(Gold);
		Arrow->SetRenderTransformAngle(Pawn->GetActorRotation().Yaw);
		Place(PageCanvas, Arrow, FVector2D(0.f, 40.f), FVector2D(54.f));
	}
	Place(PageCanvas, MakeText(NSLOCTEXT("Ananse", "MapKey", "Ananse: the gold arrow      Shrines: the gold web marks"), AnanseUIArt::BodyFont(19), AnanseUIArt::Cream), FVector2D(0.f, 445.f), FVector2D(700.f, 30.f))->SetAutoSize(true);
	// One row, so the page has focus and Circle / Cross go back
	UAnanseMenuButton* BackButton = AddCanvasButton(FVector2D(600.f, 380.f), FVector2D(200.f, 56.f), MakeText(NSLOCTEXT("Ananse", "Back", "Back"), AnanseUIArt::BodyFont(28), AnanseUIArt::Cream),
		NSLOCTEXT("Ananse", "Back", "Back"), FText::GetEmpty(), [this](int32) { Back(); });
	BackButton->FocusRing = nullptr; // a text row: the gold band shows focus
	if (UOverlay* Stack = Cast<UOverlay>(BackButton->GetContent()))
	{
		BackButton->Text = Cast<UTextBlock>(Stack->GetChildAt(0));
		Stack->GetChildAt(1)->SetVisibility(ESlateVisibility::Collapsed);
		if (UOverlaySlot* TS = Cast<UOverlaySlot>(Stack->GetChildAt(0)->Slot)) { TS->SetHorizontalAlignment(HAlign_Center); TS->SetVerticalAlignment(VAlign_Center); }
	}
}

void UAnansePauseMenuWidget::BuildJournal()
{
	SetTopTitle(NSLOCTEXT("Ananse", "JournalTitle", "Journal"));
	const TArray<TPair<FText, FText>>& Log = AAnansePlayerController::GetJournal();
	if (Log.Num() == 0)
	{
		AddHeading(NSLOCTEXT("Ananse", "JournalEmpty", "The tale's pages fill in as you play."), 16, AnanseUIArt::Cream);
	}
	for (int32 i = Log.Num() - 1; i >= 0; --i)
	{
		AddHeading(Log[i].Key, 22, Gold, false);
		FString Body = Log[i].Value.ToString();
		Body.RemoveFromStart(TEXT("[Cutscene] "));
		AddHeading(FText::FromString(Body), 17, AnanseUIArt::Cream, false);
	}
	AddRow([]() { return NSLOCTEXT("Ananse", "GlossaryPage", "Twi glossary"); }, [this](int32) { GlossaryFrom = EAnanseMenuPage::Journal; ShowPage(EAnanseMenuPage::Glossary); });
	AddRow([]() { return NSLOCTEXT("Ananse", "Back", "Back"); }, [this](int32) { Back(); });
}
