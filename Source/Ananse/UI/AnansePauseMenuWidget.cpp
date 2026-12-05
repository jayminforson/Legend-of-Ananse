// Legend of Ananse

#include "AnansePauseMenuWidget.h"
#include "AnanseGameMode.h"
#include "AnansePlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "InputCoreTypes.h"
#include "Input/Reply.h"

void UAnansePauseMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UBorder* Root = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Root"));
	Root->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.6f));
	Root->SetHorizontalAlignment(HAlign_Center);
	Root->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Root;

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Box"));
	Root->SetContent(Box);

	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
	Title->SetText(NSLOCTEXT("Ananse", "Paused", "Paused"));
	FSlateFontInfo TitleFont = Title->GetFont();
	TitleFont.Size = 32;
	Title->SetFont(TitleFont);
	Title->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.82f, 0.3f)));
	UTextBlock* Help = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Help"));
	Help->SetText(NSLOCTEXT("Ananse", "PauseHelp", "D-pad / stick to choose, Cross to select, Circle or Options to resume.  Mouse works too."));
	Help->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.85f)));
	if (UVerticalBoxSlot* TitleSlot = Box->AddChildToVerticalBox(Title))
	{
		TitleSlot->SetHorizontalAlignment(HAlign_Center);
		TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}
	if (UVerticalBoxSlot* HelpSlot = Box->AddChildToVerticalBox(Help))
	{
		HelpSlot->SetHorizontalAlignment(HAlign_Center);
		HelpSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
	}

	SetIsFocusable(true);
	UTextBlock* Unused = nullptr;
	FirstButton = MakeButton(Box, NSLOCTEXT("Ananse", "Resume", "Resume"), Unused);
	FirstButton->OnClicked.AddDynamic(this, &UAnansePauseMenuWidget::HandleResume);
	MakeButton(Box, NSLOCTEXT("Ananse", "Restart", "Restart from checkpoint"), Unused)->OnClicked.AddDynamic(this, &UAnansePauseMenuWidget::HandleRestart);
	UTextBlock* VSyncLabel = nullptr;
	MakeButton(Box, FText::GetEmpty(), VSyncLabel)->OnClicked.AddDynamic(this, &UAnansePauseMenuWidget::HandleVSync);
	VSyncText = VSyncLabel;
	UTextBlock* LabelsLabel = nullptr;
	MakeButton(Box, FText::GetEmpty(), LabelsLabel)->OnClicked.AddDynamic(this, &UAnansePauseMenuWidget::HandleLabels);
	LabelsText = LabelsLabel;
	MakeButton(Box, NSLOCTEXT("Ananse", "Quit", "Quit to desktop"), Unused)->OnClicked.AddDynamic(this, &UAnansePauseMenuWidget::HandleQuit);

	Refresh();
}

UButton* UAnansePauseMenuWidget::MakeButton(UVerticalBox* Box, const FText& Label, UTextBlock*& OutText)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetText(Label);
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = 18;
	Text->SetFont(Font);
	Text->SetColorAndOpacity(FSlateColor(FLinearColor(0.08f, 0.06f, 0.04f)));
	Button->SetContent(Text);
	if (UVerticalBoxSlot* ButtonSlot = Box->AddChildToVerticalBox(Button))
	{
		ButtonSlot->SetPadding(FMargin(0.f, 6.f));
		ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
	}
	OutText = Text;
	return Button;
}

bool UAnansePauseMenuWidget::IsVSyncOn()
{
	const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	return Settings ? Settings->IsVSyncEnabled() : true;
}

void UAnansePauseMenuWidget::SetVSync(bool bEnabled)
{
	if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		Settings->SetVSyncEnabled(bEnabled);
		Settings->ApplySettings(false);
		Settings->SaveSettings();
	}
	// Metal presents on the display's refresh unless the sync interval is 0
	if (IConsoleVariable* Sync = IConsoleManager::Get().FindConsoleVariable(TEXT("rhi.SyncInterval")))
	{
		Sync->Set(bEnabled ? 1 : 0, ECVF_SetByGameSetting);
	}
	if (IConsoleVariable* VSync = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync")))
	{
		VSync->Set(bEnabled ? 1 : 0, ECVF_SetByGameSetting);
	}
}

void UAnansePauseMenuWidget::FocusFirstButton(APlayerController* PC)
{
	if (FirstButton)
	{
		FirstButton->SetUserFocus(PC);
		FirstButton->SetKeyboardFocus();
	}
}

FReply UAnansePauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::P || Key == EKeys::Gamepad_Special_Right || Key == EKeys::Gamepad_FaceButton_Right)
	{
		HandleResume();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAnansePauseMenuWidget::HandleLabels()
{
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("Ananse.ShowLabels")))
	{
		Var->Set(Var->GetInt() > 0 ? 0 : 1, ECVF_SetByConsole);
	}
	Refresh();
}

void UAnansePauseMenuWidget::Refresh()
{
	if (LabelsText)
	{
		const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("Ananse.ShowLabels"));
		LabelsText->SetText((Var && Var->GetInt() > 0) ? NSLOCTEXT("Ananse", "LabelsOn", "Name labels: On") : NSLOCTEXT("Ananse", "LabelsOff", "Name labels: Off"));
	}
	if (VSyncText)
	{
		VSyncText->SetText(IsVSyncOn() ? NSLOCTEXT("Ananse", "VSyncOn", "VSync: On (60 fps cap)") : NSLOCTEXT("Ananse", "VSyncOff", "VSync: Off (uncapped)"));
	}
}

void UAnansePauseMenuWidget::HandleResume()
{
	if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(GetOwningPlayer()))
	{
		PC->SetPauseMenuOpen(false);
	}
}

void UAnansePauseMenuWidget::HandleRestart()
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

void UAnansePauseMenuWidget::HandleVSync()
{
	SetVSync(!IsVSyncOn());
	Refresh();
}

void UAnansePauseMenuWidget::HandleQuit()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
