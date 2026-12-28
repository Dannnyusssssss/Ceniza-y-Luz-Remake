#include "SCenizaPanel.h"

#include "CenizaUiArt.h"

void SCenizaPanel::Construct(const FArguments& InArgs)
{
	Fill = InArgs._Opacity;
	ChildSlot.Padding(InArgs._Padding)[InArgs._Content.Widget];
}

int32 SCenizaPanel::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const float Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
	CenizaUiArt::Paint(OutDrawElements, LayerId, AllottedGeometry, FVector2f::ZeroVector, Size, CenizaUiArt::EArt::PanelFill,
		CenizaUi::Color::Panel(Fill * Opacity));
	CenizaUiArt::Paint(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f::ZeroVector, Size, CenizaUiArt::EArt::PanelLine,
		CenizaUi::Color::Line(CenizaUi::Metric::PanelBorderOpacity * Opacity));
	return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
}
