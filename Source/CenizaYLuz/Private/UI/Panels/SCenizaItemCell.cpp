#include "SCenizaItemCell.h"

#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "../Kit/SCenizaArt.h"
#include "CenizaPanelParts.h"

using namespace CenizaUi;

namespace
{
	/** The outline of the focus: Luz outside, Tinta inside. */
	constexpr float OuterLine = 4.0f;
	constexpr float InnerLine = 2.0f;
	constexpr float FocusScale = 1.06f;
	constexpr float CornerSpark = 28.0f;
	/** The diamonds of a worn talisman and of an empty slot: half width and half height. */
	const FVector2f WornHalf(9.0f, 13.0f);
	const FVector2f EmptyHalf(26.0f, 36.0f);

	void PaintFrame(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry, const FVector2f& Size, float Inset,
		float Thickness, const FLinearColor& Tint)
	{
		const float Width = Size.X - 2.0f * Inset;
		const float Height = Size.Y - 2.0f * Inset;
		const FVector2f Across(Width, Thickness);
		const FVector2f Down(Thickness, Height);
		CenizaUiArt::PaintSolid(Elements, Layer, Geometry, FVector2f(Inset, Inset), Across, Tint);
		CenizaUiArt::PaintSolid(Elements, Layer, Geometry, FVector2f(Inset, Size.Y - Inset - Thickness), Across, Tint);
		CenizaUiArt::PaintSolid(Elements, Layer, Geometry, FVector2f(Inset, Inset), Down, Tint);
		CenizaUiArt::PaintSolid(Elements, Layer, Geometry, FVector2f(Size.X - Inset - Thickness, Inset), Down, Tint);
	}
} // namespace

void SCenizaItemCell::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	Kit = InKit;
	OnPressed = InArgs._OnPressed;
	bEquipped = InArgs._Equipped;
	bEmpty = InArgs._Empty;
	bWide = !InArgs._Heading.IsEmpty();
	if (bWide)
	{
		const TSharedRef<SWidget> Picture =
			bEmpty ? SNullWidget::NullWidget : TSharedRef<SWidget>(SNew(SCenizaArt).Art(InArgs._Art).Side(CenizaPanelParts::CellArt));
		ChildSlot[SNew(SBox)
				.WidthOverride(InArgs._Width)
				.Padding(Metric::SmallGap)
					[SNew(SHorizontalBox) +
						SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[SNew(SBox).WidthOverride(CenizaPanelParts::CellArt).HeightOverride(CenizaPanelParts::CellArt)[Picture]] +
						SHorizontalBox::Slot()
							.FillWidth(1.0f)
							.VAlign(VAlign_Center)
							.Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[SNew(SVerticalBox) +
																		 SVerticalBox::Slot().AutoHeight()[CenizaPanelParts::Line(
																			 Kit, ETextStyle::Label, InArgs._Heading, Color::Mist())] +
																		 SVerticalBox::Slot().AutoHeight()[CenizaKit::Paragraph(
																			 Kit, ETextStyle::Label, InArgs._Caption, Color::Cream())]]]];
	}
	else
	{
		const TSharedRef<STextBlock> Caption = CenizaPanelParts::Line(Kit, ETextStyle::Label, InArgs._Caption, Color::Cream());
		const float CaptionHeight = TextPx(ETextStyle::Label, Kit.TextSize) * Metric::RowTextFactor;
		ChildSlot[SNew(SBox)
				.WidthOverride(InArgs._Width)
				.Padding(Metric::SmallGap)[SNew(SVerticalBox) +
										   SVerticalBox::Slot().AutoHeight().HAlign(
											   HAlign_Center)[SNew(SCenizaArt).Art(InArgs._Art).Side(CenizaPanelParts::CellArt)] +
										   SVerticalBox::Slot().AutoHeight().HAlign(
											   HAlign_Center)[SNew(SBox).HeightOverride(CaptionHeight)[Caption]]]];
	}
	SetRenderTransformPivot(FVector2D(0.5, 0.5));
}

void SCenizaItemCell::OnFocusChanged(bool bFocused)
{
	SetRenderTransform(bFocused ? TOptional<FSlateRenderTransform>(FSlateRenderTransform(FScale2f(FocusScale))) : NullOpt);
}

void SCenizaItemCell::Activate()
{
	// The action draws the grid again: keep the delegate alive until it returns.
	const FSimpleDelegate Action = OnPressed;
	Action.ExecuteIfBound();
}

int32 SCenizaItemCell::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const float Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
	const auto Faded = [Opacity](FLinearColor Tint)
	{
		Tint.A *= Opacity;
		return Tint;
	};
	CenizaUiArt::Paint(
		OutDrawElements, LayerId, AllottedGeometry, FVector2f::ZeroVector, Size, CenizaUiArt::EArt::PlateFill, Faded(Color::PanelHigh()));
	const bool bFocused = HasKeyboardFocus();
	if (bFocused)
	{
		PaintFrame(OutDrawElements, LayerId + 1, AllottedGeometry, Size, 0.0f, OuterLine, Faded(Color::Light()));
		PaintFrame(OutDrawElements, LayerId + 1, AllottedGeometry, Size, OuterLine, InnerLine, Faded(Color::Ink()));
	}
	const int32 Top =
		SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
	FCenizaDiamond Diamond;
	Diamond.Opacity = Opacity;
	if (bEquipped)
	{
		Diamond.bWhole = true;
		Diamond.Half = WornHalf;
		Diamond.Centre = FVector2f(Metric::SmallGap, Metric::SmallGap) + WornHalf * 0.5f;
		Painter.Paint(OutDrawElements, Top + 1, AllottedGeometry, Diamond);
	}
	if (bEmpty)
	{
		Diamond.bWhole = false;
		Diamond.Half = EmptyHalf;
		Diamond.Centre = FVector2f(Metric::SmallGap + CenizaPanelParts::CellArt * 0.5f, Size.Y * 0.5f);
		Painter.Paint(OutDrawElements, Top + 1, AllottedGeometry, Diamond);
	}
	if (bFocused)
	{
		CenizaUiArt::Paint(OutDrawElements, Top + 4, AllottedGeometry, FVector2f(Size.X - CornerSpark, 0.0f),
			FVector2f(CornerSpark, CornerSpark), CenizaUiArt::EArt::Spark, Faded(Color::Light()));
	}
	return Top + 4;
}
