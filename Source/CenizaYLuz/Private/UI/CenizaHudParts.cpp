#include "CenizaHudParts.h"

using namespace CenizaUi;

namespace CenizaHudParts
{
	TSharedRef<STextBlock> Line(const FCenizaKit& Kit, ETextStyle Style, TAttribute<FText> Content, const FLinearColor& Color, float WrapAt,
		ETextJustify::Type Justification)
	{
		return SNew(STextBlock)
			.Text(Content)
			.Font(OutlinedFont(Style, Kit.TextSize))
			.ColorAndOpacity(Color)
			.ShadowOffset(FVector2D(0.0, Metric::TextShadowOffset))
			.ShadowColorAndOpacity(Color::Ink(Metric::TextShadowOpacity))
			.Justification(Justification)
			.WrapTextAt(WrapAt);
	}
} // namespace CenizaHudParts

void SCenizaHudRoot::Construct(const FArguments& InArgs)
{
	OnFrame = InArgs._OnFrame;
	SetCanTick(true);
}

void SCenizaHudRoot::SetContent(const TSharedRef<SWidget>& Content)
{
	ChildSlot[Content];
}

void SCenizaHudRoot::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	OnFrame.ExecuteIfBound(FVector2f(AllottedGeometry.GetLocalSize()), InDeltaTime);
}
