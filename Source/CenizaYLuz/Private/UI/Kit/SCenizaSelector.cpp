#include "SCenizaSelector.h"

#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaUiArt.h"

using namespace CenizaUi;

namespace
{
	constexpr float DimmedArrow = 0.35f;
} // namespace

void SCenizaSelector::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	Kit = InKit;
	Values = InArgs._Values;
	Index = FMath::Clamp(InArgs._Index, 0, FMath::Max(Values.Num() - 1, 0));
	OnChanged = InArgs._OnChanged;
	bConfirmCycles = InArgs._ConfirmCycles;

	float Widest = 0.0f;
	for (const FText& Value : Values)
	{
		Widest = FMath::Max(Widest, CenizaKit::MeasureWidth(Kit, ETextStyle::Button, Value));
	}

	const float ArrowSize = TextPx(ETextStyle::Button, Kit.TextSize);
	const TSharedRef<STextBlock> Value = CenizaKit::Text(Kit, ETextStyle::Button, FText::GetEmpty(), Color::Cream());
	Value->SetText(TAttribute<FText>(this, &SCenizaSelector::GetValue));
	Value->SetColorAndOpacity(TAttribute<FSlateColor>(this, &SCenizaRowButton::GetTextColor));
	Value->SetAutoWrapText(false);
	Value->SetJustification(ETextJustify::Center);
	Previous =
		SNew(SImage).Image(CenizaUiArt::Brush(CenizaUiArt::EArt::ArrowLeft)).ColorAndOpacity(this, &SCenizaSelector::GetArrowColor, -1);
	Next = SNew(SImage).Image(CenizaUiArt::Brush(CenizaUiArt::EArt::ArrowRight)).ColorAndOpacity(this, &SCenizaSelector::GetArrowColor, 1);

	SCenizaRowButton::Construct(
		SCenizaRowButton::FArguments()
			.Label(InArgs._Label)
			.Card(InArgs._Card)
			.OverScene(InArgs._OverScene)
			.Trailing()[SNew(SHorizontalBox) +
						SHorizontalBox::Slot().AutoWidth().VAlign(
							VAlign_Center)[SNew(SBox).WidthOverride(ArrowSize).HeightOverride(ArrowSize)[Previous.ToSharedRef()]] +
						SHorizontalBox::Slot()
							.AutoWidth()
							.VAlign(VAlign_Center)
							.Padding(Metric::SmallGap, 0.0f)[SNew(SBox).MinDesiredWidth(Widest)[Value]] +
						SHorizontalBox::Slot().AutoWidth().VAlign(
							VAlign_Center)[SNew(SBox).WidthOverride(ArrowSize).HeightOverride(ArrowSize)[Next.ToSharedRef()]]],
		InKit);
}

FText SCenizaSelector::GetValue() const
{
	return Values.IsValidIndex(Index) ? Values[Index] : FText::GetEmpty();
}

FSlateColor SCenizaSelector::GetArrowColor(int32 Step) const
{
	FLinearColor Tint = GetTextColor().GetSpecifiedColor();
	if (!Values.IsValidIndex(Index + Step))
	{
		Tint.A *= DimmedArrow;
	}
	return Tint;
}

bool SCenizaSelector::HandleSide(int32 Step)
{
	if (Values.IsValidIndex(Index + Step))
	{
		Index += Step;
		OnChanged.ExecuteIfBound(Index);
	}
	return true;
}

void SCenizaSelector::Click(const FPointerEvent& MouseEvent)
{
	const FVector2D At = MouseEvent.GetScreenSpacePosition();
	if (Previous.IsValid() && Previous->GetCachedGeometry().IsUnderLocation(At))
	{
		HandleSide(-1);
	}
	else if (Next.IsValid() && Next->GetCachedGeometry().IsUnderLocation(At))
	{
		HandleSide(1);
	}
	else
	{
		Activate();
	}
}

void SCenizaSelector::Activate()
{
	if (bConfirmCycles && Values.Num() > 1)
	{
		Index = (Index + 1) % Values.Num();
		OnChanged.ExecuteIfBound(Index);
	}
}

TOptional<FText> SCenizaSelector::GetConfirmHint() const
{
	// Without the cycle, Confirm does nothing on a value.
	return bConfirmCycles ? SCenizaRowButton::GetConfirmHint() : TOptional<FText>(FText::GetEmpty());
}
