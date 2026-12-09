// Legend of Ananse

#include "AnanseSettings.h"
#include "Ananse.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	const TCHAR* const SettingsSlot = TEXT("AnanseSettings");
	const TCHAR* const ProgressSlot = TEXT("AnanseNtontan");
	TStrongObjectPtr<UAnanseSettingsSave> GSettings;

	/** -nosave (scripted tests): default settings, and nothing is written to the player's saves */
	bool IsTestRun() { return FParse::Param(FCommandLine::Get(), TEXT("nosave")); }

	void SetCVar(const TCHAR* Name, int32 Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Var->Set(Value, ECVF_SetByGameSetting);
		}
	}
}

namespace AnanseSettings
{
	UAnanseSettingsSave& Get()
	{
		if (!GSettings.IsValid())
		{
			UAnanseSettingsSave* Loaded = nullptr;
			if (!IsTestRun() && UGameplayStatics::DoesSaveGameExist(SettingsSlot, 0))
			{
				Loaded = Cast<UAnanseSettingsSave>(UGameplayStatics::LoadGameFromSlot(SettingsSlot, 0));
			}
			if (!Loaded)
			{
				Loaded = Cast<UAnanseSettingsSave>(UGameplayStatics::CreateSaveGameObject(UAnanseSettingsSave::StaticClass()));
			}
			GSettings.Reset(Loaded);
		}
		return *GSettings.Get();
	}

	void Save()
	{
		if (IsTestRun()) { return; }
		UGameplayStatics::SaveGameToSlot(&Get(), SettingsSlot, 0);
	}

	void ApplyGraphics()
	{
		const UAnanseSettingsSave& S = Get();
		UGameUserSettings* User = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		if (User)
		{
			switch (S.Quality)
			{
			case EAnanseQuality::Low:
				User->SetOverallScalabilityLevel(0);
				User->SetShadowQuality(1); // characters keep their shadows on Low (they looked flat and floating without)
				break;
			case EAnanseQuality::Medium: User->SetOverallScalabilityLevel(1); break;
			case EAnanseQuality::Custom:
				// Medium detail where it is cheap (textures, view distance, shading), Low where it costs most
				User->SetOverallScalabilityLevel(1);
				User->SetShadowQuality(0);
				User->SetGlobalIlluminationQuality(0);
				User->SetReflectionQuality(0);
				User->SetPostProcessingQuality(0);
				break;
			}
			User->SetResolutionScaleValueEx((float)FMath::Clamp(S.ResolutionScale, 50, 100));
			User->SetVSyncEnabled(S.bVSync);
			User->ApplyNonResolutionSettings(); // never touch the window here: changing resolution or fullscreen on the first frame can hang on Mac
			User->SaveSettings();
		}
		SetCVar(TEXT("r.ScreenPercentage"), FMath::Clamp(S.ResolutionScale, 50, 100));
		// Metal presents on the display's refresh unless the sync interval is 0
		SetCVar(TEXT("rhi.SyncInterval"), S.bVSync ? 1 : 0);
		SetCVar(TEXT("r.VSync"), S.bVSync ? 1 : 0);
		SetCVar(TEXT("Ananse.ShowLabels"), S.bNameLabels ? 1 : 0);
	}

	const TArray<FAnanseControl>& Controls()
	{
		static const TArray<FAnanseControl> List = {
			{ TEXT("LightAttack"), NSLOCTEXT("Ananse", "CtlStrike", "Strike (staff combo)"), EKeys::Gamepad_FaceButton_Left, EKeys::J, { EKeys::LeftMouseButton } },
			{ TEXT("ThrowStaff"), NSLOCTEXT("Ananse", "CtlThrow", "Throw staff"), EKeys::Gamepad_RightTrigger, EKeys::K, { EKeys::RightMouseButton } },
			{ TEXT("RecallStaff"), NSLOCTEXT("Ananse", "CtlRecall", "Recall staff"), EKeys::Gamepad_RightShoulder, EKeys::R, {} },
			{ TEXT("SilkPull"), NSLOCTEXT("Ananse", "CtlPull", "Silk Pull"), EKeys::Gamepad_LeftShoulder, EKeys::F, {} },
			{ TEXT("SilkBind"), NSLOCTEXT("Ananse", "CtlBind", "Silk Bind"), EKeys::Gamepad_LeftTrigger, EKeys::G, {} },
			{ TEXT("Slip"), NSLOCTEXT("Ananse", "CtlSlip", "Slip (dodge)"), EKeys::Gamepad_FaceButton_Right, EKeys::LeftShift, { EKeys::LeftAlt } },
			{ TEXT("Twist"), NSLOCTEXT("Ananse", "CtlTwist", "Twist"), EKeys::Gamepad_FaceButton_Top, EKeys::V, {} },
			{ TEXT("Jump"), NSLOCTEXT("Ananse", "CtlJump", "Jump"), EKeys::Gamepad_FaceButton_Bottom, EKeys::SpaceBar, {} },
			{ TEXT("LockOn"), NSLOCTEXT("Ananse", "CtlLock", "Lock on / off"), EKeys::Gamepad_RightThumbstick, EKeys::Tab, { EKeys::MiddleMouseButton } },
			{ TEXT("SwitchTargetLeft"), NSLOCTEXT("Ananse", "CtlSwitchL", "Switch target left"), EKeys::Gamepad_DPad_Left, EKeys::Q, {} },
			{ TEXT("SwitchTargetRight"), NSLOCTEXT("Ananse", "CtlSwitchR", "Switch target right"), EKeys::Gamepad_DPad_Right, EKeys::E, {} },
			{ TEXT("ToggleHint"), NSLOCTEXT("Ananse", "CtlHint", "Show / hide controls"), EKeys::Gamepad_Special_Left, EKeys::H, {} },
		};
		return List;
	}

	FKey PadKey(const FAnanseControl& Control)
	{
		const FKey* Key = Get().PadKeys.Find(Control.Id);
		return Key && Key->IsValid() ? *Key : Control.DefaultPad;
	}

	FKey KeyboardKey(const FAnanseControl& Control)
	{
		const FKey* Key = Get().KeyboardKeys.Find(Control.Id);
		return Key && Key->IsValid() ? *Key : Control.DefaultKey;
	}

	FText KeyName(const FKey& Key)
	{
		static const TMap<FKey, FText> Names = {
			{ EKeys::Gamepad_FaceButton_Bottom, NSLOCTEXT("Ananse", "PadCross", "Cross") },
			{ EKeys::Gamepad_FaceButton_Right, NSLOCTEXT("Ananse", "PadCircle", "Circle") },
			{ EKeys::Gamepad_FaceButton_Left, NSLOCTEXT("Ananse", "PadSquare", "Square") },
			{ EKeys::Gamepad_FaceButton_Top, NSLOCTEXT("Ananse", "PadTriangle", "Triangle") },
			{ EKeys::Gamepad_LeftShoulder, NSLOCTEXT("Ananse", "PadL1", "L1") },
			{ EKeys::Gamepad_RightShoulder, NSLOCTEXT("Ananse", "PadR1", "R1") },
			{ EKeys::Gamepad_LeftTrigger, NSLOCTEXT("Ananse", "PadL2", "L2") },
			{ EKeys::Gamepad_RightTrigger, NSLOCTEXT("Ananse", "PadR2", "R2") },
			{ EKeys::Gamepad_LeftThumbstick, NSLOCTEXT("Ananse", "PadL3", "L3") },
			{ EKeys::Gamepad_RightThumbstick, NSLOCTEXT("Ananse", "PadR3", "R3") },
			{ EKeys::Gamepad_DPad_Up, NSLOCTEXT("Ananse", "PadUp", "D-pad up") },
			{ EKeys::Gamepad_DPad_Down, NSLOCTEXT("Ananse", "PadDown", "D-pad down") },
			{ EKeys::Gamepad_DPad_Left, NSLOCTEXT("Ananse", "PadLeft", "D-pad left") },
			{ EKeys::Gamepad_DPad_Right, NSLOCTEXT("Ananse", "PadRight", "D-pad right") },
			{ EKeys::Gamepad_Special_Left, NSLOCTEXT("Ananse", "PadShare", "Share") },
			{ EKeys::Gamepad_Special_Right, NSLOCTEXT("Ananse", "PadOptions", "Options") },
		};
		const FText* Name = Names.Find(Key);
		return Name ? *Name : Key.GetDisplayName(false);
	}

	float DamageTakenScale()
	{
		switch (Get().Difficulty)
		{
		case EAnanseDifficulty::Story: return 0.25f;
		case EAnanseDifficulty::Easy: return 0.6f;
		case EAnanseDifficulty::Hard: return 1.4f;
		default: return 1.f;
		}
	}

	FText DifficultyName(EAnanseDifficulty Difficulty)
	{
		switch (Difficulty)
		{
		case EAnanseDifficulty::Story: return NSLOCTEXT("Ananse", "DiffStory", "Story (the tale first)");
		case EAnanseDifficulty::Easy: return NSLOCTEXT("Ananse", "DiffEasy", "Easy");
		case EAnanseDifficulty::Hard: return NSLOCTEXT("Ananse", "DiffHard", "Hard");
		default: return NSLOCTEXT("Ananse", "DiffNormal", "Normal");
		}
	}

	float CameraShakeScale()
	{
		return FMath::Clamp(Get().CameraShake, 0, 2) * 0.5f;
	}

	UAnanseProgressSave* LoadProgress()
	{
		if (IsTestRun() || !UGameplayStatics::DoesSaveGameExist(ProgressSlot, 0))
		{
			return nullptr;
		}
		UAnanseProgressSave* Save = Cast<UAnanseProgressSave>(UGameplayStatics::LoadGameFromSlot(ProgressSlot, 0));
		return Save && !Save->MapName.IsEmpty() ? Save : nullptr;
	}

	void SaveProgress(const FString& MapName, const FString& ShrineName, const FString& PlaceName)
	{
		// Scripted tests never touch the player's web
		if (IsTestRun())
		{
			return;
		}
		UAnanseProgressSave* Save = Cast<UAnanseProgressSave>(UGameplayStatics::CreateSaveGameObject(UAnanseProgressSave::StaticClass()));
		Save->MapName = MapName;
		Save->ShrineName = ShrineName;
		Save->PlaceName = PlaceName;
		Save->SavedAt = FDateTime::Now();
		UGameplayStatics::SaveGameToSlot(Save, ProgressSlot, 0);
		UE_LOG(LogAnanse, Log, TEXT("Ananse Ntontan: saved %s / %s (%s)"), *MapName, *ShrineName, *PlaceName);
	}

	void ClearProgress()
	{
		if (IsTestRun()) { return; }
		UGameplayStatics::DeleteGameInSlot(ProgressSlot, 0);
	}
}
