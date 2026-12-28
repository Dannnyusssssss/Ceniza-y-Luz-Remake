#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

#include "Kit/CenizaKit.h"

/*
 * The pieces the files of the HUD share: the line of text and the widget that drives the HUD each frame. Nothing of the HUD
 * stands on a veil or a box: its words and drawings carry a solid Tinta ring, so the scene stays in sight.
 */
namespace CenizaHudParts
{
	/** The life the boss has lost, in its bar. */
	inline const FLinearColor BossTrack = CenizaUi::Color::Ink();
	/** The dark ring around the light frame of a bar. */
	inline constexpr float BarRim = 2.0f;

	/*
	 * The boss's block is kept short, so the boss is seen under it: name and life, the bar, one line for the stage or the
	 * warning and one for a message. In design pixels.
	 */
	/** From the top of the screen to the first line. */
	inline constexpr float BossTop = 30.0f;
	/** Height of one of its lines over the height of its text. */
	inline constexpr float BossLineBox = 1.15f;
	inline constexpr float BossBarHeight = 20.0f;
	inline constexpr float BossBarGap = 6.0f;

	/** From the top of the screen to the foot of the whole block, message included. */
	inline float BossBlockHeight(Ceniza::ETextSize Size)
	{
		using CenizaUi::ETextStyle;
		const float Lines = 2.0f * CenizaUi::TextPx(ETextStyle::Data, Size) + CenizaUi::TextPx(ETextStyle::Label, Size);
		return BossTop + Lines * BossLineBox + BossBarHeight + 2.0f * (BarRim + BossBarGap);
	}

	/** A line of the HUD in one of the design's styles, ringed, with a short shadow. It wraps at WrapAt design pixels (0: never). */
	TSharedRef<STextBlock> Line(const FCenizaKit& Kit, CenizaUi::ETextStyle Style, TAttribute<FText> Content, const FLinearColor& Color,
		float WrapAt = 0.0f, ETextJustify::Type Justification = ETextJustify::Left);
} // namespace CenizaHudParts

/** The HUD's place in the window: every frame it asks its owner to look at the game, and then shows what it built. */
class SCenizaHudRoot : public SCompoundWidget
{
public:
	DECLARE_DELEGATE_TwoParams(FOnFrame, const FVector2f& /*Size*/, float /*DeltaSeconds*/);

	SLATE_BEGIN_ARGS(SCenizaHudRoot) {}
	SLATE_EVENT(FOnFrame, OnFrame)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetContent(const TSharedRef<SWidget>& Content);

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	FOnFrame OnFrame;
};
