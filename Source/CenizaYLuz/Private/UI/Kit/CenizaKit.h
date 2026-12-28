#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

#include "CenizaUiInput.h"

#include "../CenizaUiStyle.h"

class STextBlock;
class UCenizaSettingsSubsystem;
class UCenizaTextSubsystem;

/** The device the player is using, and who wants to know when it changes. */
struct FCenizaUiDevice
{
	Ceniza::FUiDeviceState State;
	FSimpleMulticastDelegate OnChanged;

	Ceniza::EUiDevice Get() const { return State.Get(); }
};

/** What every piece of the interface needs. The text size and motion are taken when a screen is built. */
struct FCenizaKit
{
	TWeakObjectPtr<UCenizaTextSubsystem> Texts;
	TWeakObjectPtr<UCenizaSettingsSubsystem> Settings;
	TSharedPtr<FCenizaUiDevice> Device;
	Ceniza::ETextSize TextSize = Ceniza::ETextSize::Normal;
	bool bReduceMotion = false;

	CenizaUi::FMotion Motion() const { return CenizaUi::GetMotion(bReduceMotion); }
};

namespace CenizaKit
{
	/**
	 * A text in one of the design's styles. It wraps and the widget grows; it is never shrunk or cut with dots. bShadow is for
	 * text over the 3D scene.
	 */
	TSharedRef<STextBlock> Text(
		const FCenizaKit& Kit, CenizaUi::ETextStyle Style, const FText& Content, const FLinearColor& Color, bool bShadow = false);

	/** The same with the line height of a paragraph. */
	TSharedRef<STextBlock> Paragraph(const FCenizaKit& Kit, CenizaUi::ETextStyle Style, const FText& Content, const FLinearColor& Color);

	/** Width in design pixels of a one-line text in a style. */
	float MeasureWidth(const FCenizaKit& Kit, CenizaUi::ETextStyle Style, const FText& Content);
} // namespace CenizaKit
