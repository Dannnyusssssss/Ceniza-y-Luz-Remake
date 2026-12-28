#include "SCenizaRowButton.h"

#include "Framework/Application/SlateApplication.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaUiArt.h"
#include "SCenizaSplit.h"

using namespace CenizaUi;

void SCenizaRowButton::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	Kit = InKit;
	OnPressed = InArgs._OnPressed;
	Preview = InArgs._Preview;
	bUnavailable = InArgs._Unavailable;
	bDangerous = InArgs._Dangerous;
	bCard = InArgs._Card;
	bOverScene = InArgs._OverScene;

	const float IconSize = TextPx(ETextStyle::Button, Kit.TextSize);
	const auto Icon = [this, IconSize](CenizaUiArt::EArt Art, TAttribute<EVisibility> Visibility)
	{
		return SNew(SBox).WidthOverride(IconSize).HeightOverride(IconSize).Visibility(
			Visibility)[SNew(SImage).Image(CenizaUiArt::Brush(Art)).ColorAndOpacity(this, &SCenizaRowButton::GetTextColor)];
	};

	const TSharedRef<STextBlock> Label = CenizaKit::Text(Kit, ETextStyle::Button, InArgs._Label, Color::Cream());
	Label->SetColorAndOpacity(TAttribute<FSlateColor>(this, &SCenizaRowButton::GetTextColor));
	const TSharedRef<STextBlock> Reason = CenizaKit::Text(Kit, ETextStyle::Label, InArgs._Reason, Color::Cream(), bOverScene);
	const bool bHasReason = !InArgs._Reason.IsEmpty();
	Reason->SetVisibility(TAttribute<EVisibility>::CreateLambda(
		[this, bHasReason]()
		{
			return bHasReason && GetState() == ECenizaRowState::UnavailableFocus ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		}));
	if (bOverScene)
	{
		// The shadow only makes sense over the scene, not on the light plate of the focus.
		Label->SetShadowOffset(FVector2D(0.0, Metric::TextShadowOffset));
		Label->SetShadowColorAndOpacity(
			TAttribute<FLinearColor>::CreateLambda([this]() { return Color::Ink(IsOnPlate() ? 0.0f : Metric::TextShadowOpacity); }));
	}

	TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
	if (bUnavailable)
	{
		Line->AddSlot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(0.0f, 0.0f, Metric::SmallGap, 0.0f)[Icon(CenizaUiArt::EArt::Lock, EVisibility::HitTestInvisible)];
	}
	if (InArgs._Leading.Widget != SNullWidget::NullWidget)
	{
		Line->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, Metric::SmallGap, 0.0f)[InArgs._Leading.Widget];
	}
	const TSharedRef<SVerticalBox> Stacked =
		SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Label] + SVerticalBox::Slot().AutoHeight()[Reason];
	if (InArgs._Below.Widget != SNullWidget::NullWidget)
	{
		Stacked->AddSlot().AutoHeight().Padding(0.0f, Metric::SmallGap, 0.0f, 0.0f)[InArgs._Below.Widget];
	}
	TSharedRef<SWidget> Words = Stacked;
	if (InArgs._Trailing.Widget != SNullWidget::NullWidget)
	{
		TArray<FString> Parts;
		InArgs._Label.ToString().ParseIntoArrayWS(Parts);
		float LongestWord = 0.0f;
		for (const FString& Part : Parts)
		{
			LongestWord = FMath::Max(LongestWord, CenizaKit::MeasureWidth(Kit, ETextStyle::Button, FText::FromString(Part)));
		}
		Words = SNew(SCenizaSplit, Words, InArgs._Trailing.Widget).MainMinWidth(FMath::CeilToFloat(LongestWord)).Gap(Metric::SmallGap);
	}
	Line->AddSlot().FillWidth(1.0f).VAlign(VAlign_Center)[Words];
	if (bDangerous)
	{
		// Its room is always taken, so the words do not wrap differently when the sign appears.
		Line->AddSlot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[Icon(CenizaUiArt::EArt::Warning,
				TAttribute<EVisibility>::CreateLambda([this]()
					{ return GetState() == ECenizaRowState::DangerFocus ? EVisibility::HitTestInvisible : EVisibility::Hidden; }))];
	}

	ChildSlot[SNew(SBox)
			.MinDesiredHeight(RowHeight(Kit.TextSize))
			.MinDesiredWidth(Metric::RowMinWidth)
			.VAlign(VAlign_Center)
			.Padding(FMargin(Metric::MarkGutter + Metric::RowPaddingX, Metric::RowPaddingY, Metric::RowPaddingX + Metric::FocusShift,
				Metric::RowPaddingY))
			.RenderTransform(this, &SCenizaRowButton::GetShift)[Line]];
}

ECenizaRowState SCenizaRowButton::GetState() const
{
	if (Preview.IsSet())
	{
		return Preview.GetValue();
	}
	const bool bFocused = HasKeyboardFocus();
	if (bUnavailable)
	{
		return bFocused ? ECenizaRowState::UnavailableFocus : ECenizaRowState::Unavailable;
	}
	if (!bFocused)
	{
		return ECenizaRowState::Rest;
	}
	if (IsHeld())
	{
		return ECenizaRowState::Pressed;
	}
	return bDangerous ? ECenizaRowState::DangerFocus : ECenizaRowState::Focus;
}

bool SCenizaRowButton::IsOnPlate() const
{
	const ECenizaRowState State = GetState();
	return State == ECenizaRowState::Focus || State == ECenizaRowState::Pressed || State == ECenizaRowState::DangerFocus;
}

FSlateColor SCenizaRowButton::GetTextColor() const
{
	if (IsOnPlate())
	{
		return Color::Ink();
	}
	if (GetState() == ECenizaRowState::Unavailable && !bOverScene)
	{
		return Color::Muted();
	}
	return Color::Cream();
}

void SCenizaRowButton::OnFocusChanged(bool bFocused)
{
	FocusChangedAt = FSlateApplication::Get().GetCurrentTime();
}

TOptional<FSlateRenderTransform> SCenizaRowButton::GetShift() const
{
	const ECenizaRowState State = GetState();
	if (State == ECenizaRowState::Pressed)
	{
		return FSlateRenderTransform(FVector2f(Metric::PressedShift, 0.0f));
	}
	const bool bAside =
		State == ECenizaRowState::Focus || State == ECenizaRowState::UnavailableFocus || State == ECenizaRowState::DangerFocus;
	float Amount = bAside ? 1.0f : 0.0f;
	const float Duration = Kit.Motion().Focus;
	if (!Preview.IsSet() && Duration > 0.0f && FocusChangedAt >= 0.0)
	{
		const float Progress =
			FMath::Clamp(static_cast<float>((FSlateApplication::Get().GetCurrentTime() - FocusChangedAt) / Duration), 0.0f, 1.0f);
		Amount = bAside ? Progress : 1.0f - Progress;
	}
	return FSlateRenderTransform(FVector2f(Metric::FocusShift * Amount, 0.0f));
}

TOptional<FText> SCenizaRowButton::GetConfirmHint() const
{
	return bUnavailable ? TOptional<FText>(FText::GetEmpty()) : SCenizaFocusable::GetConfirmHint();
}

void SCenizaRowButton::Activate()
{
	if (!bUnavailable && !Preview.IsSet())
	{
		// The action may close the screen this row is on: keep the delegate alive until it returns.
		const FSimpleDelegate Action = OnPressed;
		Action.ExecuteIfBound();
	}
}

int32 SCenizaRowButton::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const float Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
	const FVector2f PlateAt(Metric::MarkGutter, 0.0f);
	const FVector2f PlateSize(Size.X - Metric::MarkGutter, Size.Y);
	const FVector2f MarkAt((Metric::MarkGutter - Metric::MarkSize) * 0.5f, (Size.Y - Metric::MarkSize) * 0.5f);
	const FVector2f MarkSize(Metric::MarkSize, Metric::MarkSize);
	const ECenizaRowState State = GetState();

	const auto Draw = [&](int32 Layer, const FVector2f& At, const FVector2f& Extent, CenizaUiArt::EArt Art, FLinearColor Tint)
	{
		Tint.A *= Opacity;
		CenizaUiArt::Paint(OutDrawElements, Layer, AllottedGeometry, At, Extent, Art, Tint);
	};

	if (IsOnPlate())
	{
		Draw(LayerId, PlateAt, PlateSize, CenizaUiArt::EArt::PlateFill, Color::Light());
		Draw(LayerId + 1, PlateAt, PlateSize, CenizaUiArt::EArt::PlateLine, Color::Ink());
		Draw(LayerId + 1, MarkAt, MarkSize, CenizaUiArt::EArt::Spark, Color::Light());
	}
	else
	{
		if (bCard)
		{
			Draw(LayerId, PlateAt, PlateSize, CenizaUiArt::EArt::PlateFill, Color::PanelHigh());
		}
		if (State == ECenizaRowState::UnavailableFocus)
		{
			Draw(LayerId + 1, PlateAt, PlateSize, CenizaUiArt::EArt::PlateLine, Color::Light());
			Draw(LayerId + 1, MarkAt, MarkSize, CenizaUiArt::EArt::SparkHollow, Color::Light());
		}
	}
	return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
}
