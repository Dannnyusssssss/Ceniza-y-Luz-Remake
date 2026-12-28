#include "SCenizaSettingsPage.h"

#include "CenizaDisplaySettings.h"
#include "CenizaSettingsChoices.h"
#include "CenizaTextFormat.h"
#include "CenizaTextSubsystem.h"

#include "../Kit/SCenizaList.h"
#include "../Kit/SCenizaRowButton.h"
#include "../Kit/SCenizaSelector.h"

using namespace CenizaUi;
using namespace Ceniza;

namespace
{
	/** The labels of a list of values, one text each. */
	template<typename TValue, typename TLabel>
	TArray<FText> MakeLabels(const TArray<TValue>& Values, TLabel Label)
	{
		TArray<FText> Labels;
		Labels.Reserve(Values.Num());
		for (const TValue& Value : Values)
		{
			Labels.Add(Label(Value));
		}
		return Labels;
	}

	FText Whole(const FCenizaKit& Kit, int64 Value)
	{
		return Kit.Texts.IsValid() ? Kit.Texts->Number(Value) : FText::AsCultureInvariant(LexToString(Value));
	}
} // namespace

void SCenizaSettingsPage::AddRow(const TSharedRef<SCenizaFocusable>& Row, const FText& Title, const TCHAR* HelpKey)
{
	const FText Help = Said(HelpKey);
	Row->OnFocusArrived = FSimpleDelegate::CreateSPLambda(this,
		[this, Title, Help]()
		{
			HelpTitle->SetText(Title);
			HelpText->SetText(Help);
		});
	AddItem(Row);
	List->AddItem(Row, FMargin(0.0f, 0.0f, 0.0f, Metric::SmallGap));
}

void SCenizaSettingsPage::AddChoice(
	const TCHAR* Key, const TCHAR* HelpKey, const TArray<FText>& Values, int32 Index, TFunction<void(FSettings&, int32)> Set)
{
	const TSharedRef<SCenizaSelector> Selector =
		SNew(SCenizaSelector, Kit)
			.Label(Said(Key))
			.Values(Values)
			.Index(Index)
			.Card(true)
			.ConfirmCycles(true)
			.OnChanged_Lambda([this, Set](int32 Value) { Change([&Set, Value](FSettings& Settings) { Set(Settings, Value); }); });
	Selector->SetConfirmHint(Said(TEXT("ActionBar.Change")));
	AddRow(Selector, Said(Key), HelpKey);
}

void SCenizaSettingsPage::AddSwitch(const TCHAR* Key, const TCHAR* HelpKey, bool bValue, TFunction<void(FSettings&, bool)> Set)
{
	// "No" first, "Sí" second: the value is the index.
	AddChoice(Key, HelpKey, {Said(TEXT("Settings.Off")), Said(TEXT("Settings.On"))}, bValue ? 1 : 0,
		[Set](FSettings& Settings, int32 Index) { Set(Settings, Index == 1); });
}

void SCenizaSettingsPage::AddButton(const TCHAR* Key, const TCHAR* HelpKey, const FSimpleDelegate& OnPressed, bool bDangerous)
{
	AddRow(SNew(SCenizaRowButton, Kit).Label(Said(Key)).Card(true).Dangerous(bDangerous).OnPressed(OnPressed), Said(Key), HelpKey);
}

void SCenizaSettingsPage::BuildGraphics()
{
	const FSettings& Now = Current();
	// Quality: the engine's scalability levels 0 to 3.
	AddChoice(TEXT("Settings.Quality"), TEXT("Settings.Help.Quality"),
		{Said(TEXT("Settings.Quality.Low")), Said(TEXT("Settings.Quality.Medium")), Said(TEXT("Settings.Quality.High")),
			Said(TEXT("Settings.Quality.Epic"))},
		Now.Quality, [](FSettings& Settings, int32 Index) { Settings.Quality = Index; });

	// Resolution: what the screen offers, plus the current one.
	const FIntPoint Size(Now.ResolutionWidth, Now.ResolutionHeight);
	const TArray<FIntPoint> Sizes = MakeResolutionChoices(CenizaDisplay::GetAvailableResolutions(), Size);
	const FText Format = Said(TEXT("Format.Resolution"));
	AddChoice(TEXT("Settings.Resolution"), TEXT("Settings.Help.Resolution"),
		MakeLabels(
			Sizes, [this, &Format](const FIntPoint& Value) { return FText::Format(Format, Whole(Kit, Value.X), Whole(Kit, Value.Y)); }),
		FMath::Max(0, Sizes.IndexOfByKey(Size)),
		[Sizes](FSettings& Settings, int32 Index)
		{
			if (Sizes.IsValidIndex(Index))
			{
				Settings.ResolutionWidth = Sizes[Index].X;
				Settings.ResolutionHeight = Sizes[Index].Y;
			}
		});

	AddChoice(TEXT("Settings.WindowMode"), TEXT("Settings.Help.WindowMode"),
		{Said(TEXT("Settings.WindowMode.Fullscreen")), Said(TEXT("Settings.WindowMode.Borderless")),
			Said(TEXT("Settings.WindowMode.Windowed"))},
		static_cast<int32>(Now.WindowMode),
		[](FSettings& Settings, int32 Index) { Settings.WindowMode = static_cast<Ceniza::EWindowMode>(Index); });

	AddSwitch(TEXT("Settings.VSync"), TEXT("Settings.Help.VSync"), Now.bVSync,
		[](FSettings& Settings, bool bValue) { Settings.bVSync = bValue; });

	// Frame-rate cap: the presets by name where the texts have one, the others by number.
	const TArray<int32> Caps = MakeFpsLimitChoices(Now.FpsLimit);
	AddChoice(TEXT("Settings.FpsLimit"), TEXT("Settings.Help.FpsLimit"),
		MakeLabels(Caps,
			[this](int32 Cap)
			{
				if (Cap == 0)
				{
					return Said(TEXT("Settings.FpsLimit.Off"));
				}
				if (Cap == SettingsLimits::FpsLimit.Default)
				{
					return Said(TEXT("Settings.FpsLimit.Auto"));
				}
				if (Cap == FpsLimitPresets[0])
				{
					return Said(TEXT("Settings.FpsLimit.Saver"));
				}
				return FText::Format(Said(TEXT("Settings.FpsLimit.Value")), Whole(Kit, Cap));
			}),
		FMath::Max(0, Caps.IndexOfByKey(Now.FpsLimit)),
		[Caps](FSettings& Settings, int32 Index)
		{
			if (Caps.IsValidIndex(Index))
			{
				Settings.FpsLimit = Caps[Index];
			}
		});
}

void SCenizaSettingsPage::BuildAudio()
{
	// Volumes in tenths.
	const TArray<float> Steps = MakeStepValues(0.0f, 1.0f, VolumeStep);
	const FText Format = Said(TEXT("Format.Percent"));
	const TArray<FText> Labels =
		MakeLabels(Steps, [this, &Format](float Value) { return FText::Format(Format, Whole(Kit, FMath::RoundToInt(Value * 100.0f))); });
	const auto AddVolume = [this, &Steps, &Labels](const TCHAR* Key, const TCHAR* HelpKey, float FSettings::* Field)
	{
		AddChoice(Key, HelpKey, Labels, FMath::Max(0, FindNearestIndex(Steps, Current().*Field)),
			[Steps, Field](FSettings& Settings, int32 Index)
			{
				if (Steps.IsValidIndex(Index))
				{
					Settings.*Field = Steps[Index];
				}
			});
	};
	AddVolume(TEXT("Settings.Volume.Master"), TEXT("Settings.Help.Master"), &FSettings::MasterVolume);
	AddVolume(TEXT("Settings.Music"), TEXT("Settings.Help.Music"), &FSettings::MusicVolume);
	AddVolume(TEXT("Settings.Volume.Effects"), TEXT("Settings.Help.Effects"), &FSettings::EffectsVolume);
	AddSwitch(TEXT("Settings.Muted"), TEXT("Settings.Help.Muted"), Current().bMuted,
		[](FSettings& Settings, bool bValue) { Settings.bMuted = bValue; });
}

void SCenizaSettingsPage::BuildAccessibility()
{
	const FSettings& Now = Current();
	AddSwitch(TEXT("Settings.ReduceFlashing"), TEXT("Settings.Help.ReduceFlashing"), Now.bReduceFlashing,
		[](FSettings& Settings, bool bValue) { Settings.bReduceFlashing = bValue; });
	AddSwitch(TEXT("Settings.ReduceMotion"), TEXT("Settings.Help.ReduceMotion"), Now.bReduceMotion,
		[](FSettings& Settings, bool bValue) { Settings.bReduceMotion = bValue; });
	AddChoice(TEXT("Settings.DamageTaken"), TEXT("Settings.Help.DamageTaken"),
		{Said(TEXT("Settings.DamageTaken.Normal")), Said(TEXT("Settings.DamageTaken.Reduced"))}, static_cast<int32>(Now.DamageTaken),
		[](FSettings& Settings, int32 Index) { Settings.DamageTaken = static_cast<EDamageTaken>(Index); });
	AddChoice(TEXT("Settings.TextSize"), TEXT("Settings.Help.TextSize"),
		{Said(TEXT("Settings.TextSize.Normal")), Said(TEXT("Settings.TextSize.Large")), Said(TEXT("Settings.TextSize.XLarge"))},
		static_cast<int32>(Now.TextSize), [](FSettings& Settings, int32 Index) { Settings.TextSize = static_cast<ETextSize>(Index); });
	AddSwitch(TEXT("Settings.HudAlways"), TEXT("Settings.Help.HudAlways"), Now.bHudAlwaysVisible,
		[](FSettings& Settings, bool bValue) { Settings.bHudAlwaysVisible = bValue; });
	AddChoice(TEXT("Settings.DialogueSpeed"), TEXT("Settings.Help.DialogueSpeed"),
		{Said(TEXT("Settings.DialogueSpeed.Slow")), Said(TEXT("Settings.DialogueSpeed.Normal")),
			Said(TEXT("Settings.DialogueSpeed.Instant"))},
		static_cast<int32>(Now.DialogueSpeed),
		[](FSettings& Settings, int32 Index) { Settings.DialogueSpeed = static_cast<EDialogueSpeed>(Index); });
	AddChoice(TEXT("Settings.ColorBlind"), TEXT("Settings.Help.ColorBlind"),
		{Said(TEXT("Settings.ColorBlind.Off")), Said(TEXT("Settings.ColorBlind.Deuteranopia")),
			Said(TEXT("Settings.ColorBlind.Protanopia")), Said(TEXT("Settings.ColorBlind.Tritanopia"))},
		static_cast<int32>(Now.Colorblind),
		[](FSettings& Settings, int32 Index) { Settings.Colorblind = static_cast<EColorblindMode>(Index); });

	const TArray<float> Fovs = MakeStepValues(SettingsLimits::FieldOfView.Min, SettingsLimits::FieldOfView.Max, FieldOfViewStep);
	const FText Unit = Said(TEXT("Settings.FovUnit"));
	AddChoice(TEXT("Settings.Fov"), TEXT("Settings.Help.Fov"),
		MakeLabels(Fovs, [this, &Unit](float Value)
			{ return FText::Format(FText::FromString(TEXT("{0}{1}")), Whole(Kit, FMath::RoundToInt(Value)), Unit); }),
		FMath::Max(0, FindNearestIndex(Fovs, Now.FieldOfView)),
		[Fovs](FSettings& Settings, int32 Index)
		{
			if (Fovs.IsValidIndex(Index))
			{
				Settings.FieldOfView = Fovs[Index];
			}
		});

	AddButton(TEXT("Settings.ReadNotice"), TEXT("Settings.Help.ReadNotice"), OnReadNotice);
}

void SCenizaSettingsPage::BuildEnd()
{
	AddButton(TEXT("Settings.Reset"), TEXT("Settings.Help.Reset"), FSimpleDelegate::CreateSP(this, &SCenizaSettingsPage::AskRestore));
	if (bCanClearData)
	{
		AddButton(TEXT("Settings.ClearData"), TEXT("Settings.Help.ClearData"), OnClearData, true);
	}
}

void SCenizaSettingsPage::AskRestore()
{
	OnAsk.ExecuteIfBound(Said(TEXT("Settings.Reset")), Said(TEXT("Settings.ResetConfirm")), Said(TEXT("Settings.ResetYes")),
		Said(TEXT("Settings.ClearNo")), true,
		[Weak = TWeakPtr<SCenizaSettingsPage>(SharedThis(this))]()
		{
			if (const TSharedPtr<SCenizaSettingsPage> Page = Weak.Pin())
			{
				Page->Change([](FSettings& Settings) { Settings = MakeRestoredSettings(Settings); });
				Page->Refresh();
			}
		});
}
