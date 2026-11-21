#include "CenizaDisplaySettings.h"
#include "CenizaSettingsChoices.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaUiStyle.h"
#include "SCenizaChoice.h"
#include "SCenizaSettingsScreen.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"

using namespace Ceniza;

namespace
{
	constexpr float TabsRowGap = 10.0f;

	/** Builds the labels of a list of values, one text each. */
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
} // namespace

void SCenizaSettingsScreen::AddRow(const TSharedRef<SWidget>& Row)
{
	Rows->AddSlot().Padding(0.0f, 0.0f, 0.0f, TabsRowGap)[Row];
}

void SCenizaSettingsScreen::SetHelp(const TCHAR* HelpKey)
{
	HelpText = HelpKey ? Context.T(HelpKey) : FText::GetEmpty();
}

TSharedRef<SCenizaChoice> SCenizaSettingsScreen::MakeChoice(
	const FText& Label, TArray<FText> Options, int32 Selected, TFunction<void(int32)> OnChanged, bool bWrap, const TCHAR* HelpKey)
{
	return SNew(SCenizaChoice)
		.Label(Label)
		.Options(MoveTemp(Options))
		.Selected(Selected)
		.bWrap(bWrap)
		.OnChanged(FOnCenizaChoiceChanged::CreateLambda([OnChanged](int32 Index) { OnChanged(Index); }))
		.OnFocused(FSimpleDelegate::CreateLambda([this, HelpKey]() { SetHelp(HelpKey); }));
}

TSharedRef<SCenizaChoice> SCenizaSettingsScreen::MakeToggle(
	const FText& Label, bool bValue, TFunction<void(bool)> OnChanged, const TCHAR* HelpKey)
{
	// "No" first, "Sí" second: the value is the index.
	TArray<FText> Options = {Context.T("Settings.Off"), Context.T("Settings.On")};
	return MakeChoice(Label, MoveTemp(Options), bValue ? 1 : 0, [OnChanged](int32 Index) { OnChanged(Index == 1); }, true, HelpKey);
}

void SCenizaSettingsScreen::BuildGraphicsTab()
{
	// Quality: the engine's scalability levels 0 to 3.
	const TCHAR* const QualityKeys[] = {
		TEXT("Settings.Quality.Low"), TEXT("Settings.Quality.Medium"), TEXT("Settings.Quality.High"), TEXT("Settings.Quality.Epic")};
	TArray<FText> Qualities;
	for (const TCHAR* Key : QualityKeys)
	{
		Qualities.Add(Context.T(Key));
	}
	AddRow(MakeChoice(
		Context.T("Settings.Quality"), MoveTemp(Qualities), Draft.Quality, [this](int32 Index) { Draft.Quality = Index; }, false));

	// Resolution: what the screen offers, plus the current one.
	const FIntPoint Current(Draft.ResolutionWidth, Draft.ResolutionHeight);
	const TArray<FIntPoint> Sizes = MakeResolutionChoices(CenizaDisplay::GetAvailableResolutions(), Current);
	const int32 SizeIndex = FMath::Max(0, Sizes.IndexOfByKey(Current));
	AddRow(MakeChoice(Context.T("Settings.Resolution"),
		MakeLabels(Sizes, [](const FIntPoint& Size) { return FText::FromString(FString::Printf(TEXT("%d x %d"), Size.X, Size.Y)); }),
		SizeIndex,
		[this, Sizes](int32 Index)
		{
			if (Sizes.IsValidIndex(Index))
			{
				Draft.ResolutionWidth = Sizes[Index].X;
				Draft.ResolutionHeight = Sizes[Index].Y;
			}
		}));

	// Window mode.
	TArray<FText> Modes = {Context.T("Settings.WindowMode.Fullscreen"), Context.T("Settings.WindowMode.Borderless"),
		Context.T("Settings.WindowMode.Windowed")};
	AddRow(MakeChoice(Context.T("Settings.WindowMode"), MoveTemp(Modes), static_cast<int32>(Draft.WindowMode),
		[this](int32 Index) { Draft.WindowMode = static_cast<Ceniza::EWindowMode>(Index); }));

	AddRow(MakeToggle(Context.T("Settings.VSync"), Draft.bVSync, [this](bool bValue) { Draft.bVSync = bValue; }));

	// Frame-rate cap: the presets by name where the texts have one, the others by number.
	const TArray<int32> Caps = MakeFpsLimitChoices(Draft.FpsLimit);
	const int32 CapIndex = FMath::Max(0, Caps.IndexOfByKey(Draft.FpsLimit));
	AddRow(MakeChoice(Context.T("Settings.FpsLimit"),
		MakeLabels(Caps,
			[this](int32 Cap)
			{
				if (Cap == 0)
				{
					return Context.T("Settings.FpsLimit.Off");
				}
				if (Cap == SettingsLimits::FpsLimit.Default)
				{
					return Context.T("Settings.FpsLimit.Auto");
				}
				if (Cap == FpsLimitPresets[0])
				{
					return Context.T("Settings.FpsLimit.Saver");
				}
				return FText::Format(Context.T("Settings.FpsLimit.Value"), FText::AsNumber(Cap));
			}),
		CapIndex,
		[this, Caps](int32 Index)
		{
			if (Caps.IsValidIndex(Index))
			{
				Draft.FpsLimit = Caps[Index];
			}
		}));
}

void SCenizaSettingsScreen::BuildAudioTab()
{
	// Volumes in tenths. There is no sound mix in the game yet: the values are saved, and they apply when the mix exists.
	const TArray<float> Steps = MakeStepValues(0.0f, 1.0f, VolumeStep);
	const auto MakeVolume = [this, &Steps](const TCHAR* LabelKey, float Current, TFunction<void(float)> Set)
	{
		AddRow(MakeChoice(
			Context.T(LabelKey), MakeLabels(Steps, [](float Value) { return FText::AsPercent(Value); }),
			FMath::Max(0, FindNearestIndex(Steps, Current)),
			[Steps, Set](int32 Index)
			{
				if (Steps.IsValidIndex(Index))
				{
					Set(Steps[Index]);
				}
			},
			false));
	};
	MakeVolume(TEXT("Settings.Volume.Master"), Draft.MasterVolume, [this](float Value) { Draft.MasterVolume = Value; });
	MakeVolume(TEXT("Settings.Music"), Draft.MusicVolume, [this](float Value) { Draft.MusicVolume = Value; });
	MakeVolume(TEXT("Settings.Volume.Effects"), Draft.EffectsVolume, [this](float Value) { Draft.EffectsVolume = Value; });
	AddRow(MakeToggle(Context.T("Settings.Muted"), Draft.bMuted, [this](bool bValue) { Draft.bMuted = bValue; }));
}

void SCenizaSettingsScreen::BuildAccessibilityTab()
{
	AddRow(MakeToggle(
		Context.T("Settings.ReduceFlashing"), Draft.bReduceFlashing, [this](bool bValue) { Draft.bReduceFlashing = bValue; },
		TEXT("Settings.Help.ReduceFlashing")));
	AddRow(MakeToggle(
		Context.T("Settings.ReduceMotion"), Draft.bReduceMotion, [this](bool bValue) { Draft.bReduceMotion = bValue; },
		TEXT("Settings.Help.ReduceMotion")));

	TArray<FText> Damage = {Context.T("Settings.DamageTaken.Normal"), Context.T("Settings.DamageTaken.Reduced")};
	AddRow(MakeChoice(
		Context.T("Settings.DamageTaken"), MoveTemp(Damage), static_cast<int32>(Draft.DamageTaken),
		[this](int32 Index) { Draft.DamageTaken = static_cast<EDamageTaken>(Index); }, false, TEXT("Settings.Help.DamageTaken")));

	TArray<FText> Sizes = {
		Context.T("Settings.TextSize.Normal"), Context.T("Settings.TextSize.Large"), Context.T("Settings.TextSize.XLarge")};
	AddRow(MakeChoice(
		Context.T("Settings.TextSize"), MoveTemp(Sizes), static_cast<int32>(Draft.TextSize),
		[this](int32 Index) { Draft.TextSize = static_cast<ETextSize>(Index); }, false, TEXT("Settings.Help.TextSize")));

	// The filter itself comes with the final look (Hito 2): for now the choice is saved.
	TArray<FText> Modes = {Context.T("Settings.ColorBlind.Off"), Context.T("Settings.ColorBlind.Deuteranopia"),
		Context.T("Settings.ColorBlind.Protanopia"), Context.T("Settings.ColorBlind.Tritanopia")};
	AddRow(MakeChoice(
		Context.T("Settings.ColorBlind"), MoveTemp(Modes), static_cast<int32>(Draft.Colorblind),
		[this](int32 Index) { Draft.Colorblind = static_cast<EColorblindMode>(Index); }, true, TEXT("Settings.Help.ColorBlind")));

	const TArray<float> Fovs = MakeStepValues(SettingsLimits::FieldOfView.Min, SettingsLimits::FieldOfView.Max, FieldOfViewStep);
	AddRow(MakeChoice(
		Context.T("Settings.Fov"),
		MakeLabels(Fovs,
			[this](float Value)
			{
				return FText::Format(
					FText::FromString(TEXT("{0}{1}")), FText::AsNumber(FMath::RoundToInt(Value)), Context.T("Settings.FovUnit"));
			}),
		FMath::Max(0, FindNearestIndex(Fovs, Draft.FieldOfView)),
		[this, Fovs](int32 Index)
		{
			if (Fovs.IsValidIndex(Index))
			{
				Draft.FieldOfView = Fovs[Index];
			}
		},
		false, TEXT("Settings.Help.Fov")));
}
