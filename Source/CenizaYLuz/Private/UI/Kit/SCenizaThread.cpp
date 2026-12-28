#include "SCenizaThread.h"

#include "CenizaUiArt.h"

void SCenizaThread::Construct(const FArguments& InArgs)
{
	Color = InArgs._Color;
	SparkColor = InArgs._SparkColor;
	bSpark = InArgs._Spark;
	Width = InArgs._Width;
}

FVector2D SCenizaThread::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(Width, bSpark ? CenizaUi::Metric::MarkSize : CenizaUi::Metric::ThreadHeight);
}

int32 SCenizaThread::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const float Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
	const float Height = CenizaUi::Metric::ThreadHeight;

	FLinearColor Line = Color;
	Line.A *= Opacity;
	CenizaUiArt::Paint(OutDrawElements, LayerId, AllottedGeometry, FVector2f(0.0f, (Size.Y - Height) * 0.5f), FVector2f(Size.X, Height),
		CenizaUiArt::EArt::Thread, Line);
	if (bSpark)
	{
		const FVector2f Mark(CenizaUi::Metric::MarkSize, CenizaUi::Metric::MarkSize);
		FLinearColor Glow = SparkColor;
		Glow.A *= Opacity;
		CenizaUiArt::Paint(OutDrawElements, LayerId + 1, AllottedGeometry, (Size - Mark) * 0.5f, Mark, CenizaUiArt::EArt::Spark, Glow);
	}
	return LayerId + 1;
}
