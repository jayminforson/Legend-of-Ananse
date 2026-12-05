// Legend of Ananse

#include "AnansePauseMenuWidget.h"
#include "AnanseCharacter.h"
#include "AnanseGameMode.h"
#include "AnansePlayerController.h"
#include "AnanseSettings.h"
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
	const FLinearColor Gold(1.f, 0.82f, 0.3f);
	const FLinearColor Soft(0.85f, 0.85f, 0.85f);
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

	UBorder* Root = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Root"));
	Root->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.72f));
	Root->SetHorizontalAlignment(HAlign_Center);
	Root->SetVerticalAlignment(VAlign_Center);
	Root->SetPadding(FMargin(40.f, 30.f));
	WidgetTree->RootWidget = Root;

	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("Scroll"));
	Scroll->SetScrollWhenFocusChanges(EScrollWhenFocusChanges::AnimatedScroll);
	Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);
	Root->SetContent(Scroll);
	Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Box"));
	Scroll->AddChild(Box);
	SetIsFocusable(true);
	Build();
}

void UAnansePauseMenuWidget::ShowPage(EAnanseMenuPage NewPage)
{
	Page = NewPage;
	CaptureRow = INDEX_NONE;
	if (Box)
	{
		Build();
		FocusFirstButton(GetOwningPlayer());
	}
}

void UAnansePauseMenuWidget::AddHeading(const FText& Text, int32 Size, const FLinearColor& Color)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(Text);
	FSlateFontInfo Font = T->GetFont();
	Font.Size = Size;
	T->SetFont(Font);
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetAutoWrapText(true);
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(T))
	{
		S->SetHorizontalAlignment(HAlign_Center);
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
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = 16;
	Text->SetFont(Font);
	Text->SetColorAndOpacity(FSlateColor(FLinearColor(0.08f, 0.06f, 0.04f)));
	Button->SetContent(Text);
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
		S->SetPadding(FMargin(0.f, 3.f));
		S->SetHorizontalAlignment(HAlign_Fill);
	}
	Buttons.Add(Button);
}

void UAnansePauseMenuWidget::Build()
{
	Box->ClearChildren();
	Rows.Reset();
	Buttons.Reset();
	UAnanseSettingsSave& S = AnanseSettings::Get();
	auto Changed = []() { AnanseSettings::Save(); AnanseSettings::ApplyGraphics(); };
	const FText PadHelp = NSLOCTEXT("Ananse", "MenuHelp", "D-pad / stick: choose   Cross: select   D-pad left / right: change   Circle: back.  Mouse works too.");

	switch (Page)
	{
	case EAnanseMenuPage::Main:
	{
		AddHeading(NSLOCTEXT("Ananse", "GameTitle", "Legend of Ananse"), 40, Gold);
		AddHeading(NSLOCTEXT("Ananse", "GameSubtitle", "Kweku Ananse, the spider, and the price of all the stories"), 14, Soft);
		if (const UAnanseProgressSave* Web = AnanseSettings::LoadProgress())
		{
			const FText Where = FText::FromString(Web->PlaceName.IsEmpty() ? Web->MapName : Web->PlaceName);
			AddHeading(FText::Format(NSLOCTEXT("Ananse", "NtontanSaved", "Ananse Ntontan - the spider's web holds your tale: {0}, {1}"), Where, FText::AsDateTime(Web->SavedAt)), 12, Gold);
			AddRow([]() { return NSLOCTEXT("Ananse", "Continue", "Continue"); }, [this](int32) { Continue(); });
		}
		else
		{
			AddHeading(NSLOCTEXT("Ananse", "NtontanEmpty", "Ananse Ntontan - the web is empty: begin the tale"), 12, Soft);
		}
		AddRow([]() { return NSLOCTEXT("Ananse", "NewGame", "New Game"); }, [this](int32) { NewGame(); });
		AddRow([]() { return NSLOCTEXT("Ananse", "Settings", "Settings"); }, [this](int32) { ShowPage(EAnanseMenuPage::Settings); });
		AddRow([]() { return NSLOCTEXT("Ananse", "QuitGame", "Quit"); }, [this](int32) { Quit(); });
		AddHeading(PadHelp, 11, Soft);
		break;
	}
	case EAnanseMenuPage::Pause:
	{
		AddHeading(NSLOCTEXT("Ananse", "Paused", "Paused"), 32, Gold);
		AddRow([]() { return NSLOCTEXT("Ananse", "Resume", "Resume"); }, [this](int32) { Resume(); });
		AddRow([]() { return NSLOCTEXT("Ananse", "RestartShrine", "Restart from shrine"); }, [this](int32) { RestartFromShrine(); });
		AddRow([]() { return NSLOCTEXT("Ananse", "Settings", "Settings"); }, [this](int32) { ShowPage(EAnanseMenuPage::Settings); });
		AddRow([]() { return NSLOCTEXT("Ananse", "MainMenu", "Main menu"); }, [this](int32) { ToMainMenu(); });
		AddRow([]() { return NSLOCTEXT("Ananse", "Quit", "Quit to desktop"); }, [this](int32) { Quit(); });
		AddHeading(PadHelp, 11, Soft);
		break;
	}
	case EAnanseMenuPage::Settings:
	{
		AddHeading(NSLOCTEXT("Ananse", "SettingsTitle", "Settings"), 30, Gold);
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
		AddHeading(PadHelp, 11, Soft);
		break;
	}
	case EAnanseMenuPage::Controls:
	{
		AddHeading(NSLOCTEXT("Ananse", "ControlsTitle", "Controls"), 30, Gold);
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
			"Tano - the river, and the god who lives in it"), 13, Soft);
		AddRow([]() { return NSLOCTEXT("Ananse", "Back", "Back"); }, [this](int32) { Back(); });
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
