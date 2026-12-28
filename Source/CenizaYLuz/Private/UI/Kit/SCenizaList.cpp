#include "SCenizaList.h"

#include "Rendering/DrawElements.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Layout/SScrollBox.h"

#include "CenizaUiArt.h"
#include "SCenizaFocusable.h"

using namespace CenizaUi;

namespace
{
	constexpr float Gutter = Metric::ScrollBarWidth + Metric::ScrollBarSpacing;
	constexpr float PageShare = 0.6f;
	constexpr float StepDistance = 96.0f;
	/** Frames a focused item is brought into view again: wrapped text takes its height after it has been laid out once. */
	constexpr int32 RevealAgainFrames = 3;
	/** Scroll distances under this are rounding, not more content. */
	constexpr float ScrollSlack = 1.0f;
	/** Over the scene, the band fades out sideways over this much. */
	constexpr float SideFeather = 96.0f;
	constexpr float OverSceneOpacity = 0.9f;
	/** Steps of the fade over the scene, where each one also softens its sides: few enough pixels each not to show. */
	constexpr int32 FadeSteps = 16;
	/** What a list's end covers: the fade and, past it, the plain band of the arrow. */
	constexpr float EndCover = Metric::ScrollFade + Metric::ScrollArrowSize;

	/** No shadows at the ends: the list draws its own fade. */
	const FScrollBoxStyle& PlainScrollStyle()
	{
		static const FScrollBoxStyle Style = FScrollBoxStyle()
												 .SetTopShadowBrush(FSlateNoResource())
												 .SetBottomShadowBrush(FSlateNoResource())
												 .SetLeftShadowBrush(FSlateNoResource())
												 .SetRightShadowBrush(FSlateNoResource());
		return Style;
	}
} // namespace

void SCenizaList::Construct(const FArguments& InArgs)
{
	SetCanTick(false);
	bOverScene = InArgs._OverScene;
	ChildSlot.Padding(0.0f, 0.0f, Gutter, 0.0f)[SAssignNew(Scroll, SScrollBox)
			.Style(&PlainScrollStyle())
			.ScrollBarVisibility(EVisibility::Collapsed)
			.AllowOverscroll(EAllowOverscroll::No)
			.AnimateWheelScrolling(false)
			.EnableTouchScrolling(false)];
}

void SCenizaList::Add(const TSharedRef<SWidget>& Widget, const FMargin& Padding)
{
	Scroll->AddSlot().Padding(Padding)[Widget];
}

void SCenizaList::AddItem(const TSharedRef<SCenizaFocusable>& Item, const FMargin& Padding)
{
	Show(Item);
	Add(Item, Padding);
}

void SCenizaList::Show(const TSharedRef<SCenizaFocusable>& Item)
{
	Item->OnItemFocused.BindSP(this, &SCenizaList::BringIntoView);
}

void SCenizaList::BringIntoView(const TSharedRef<SCenizaFocusable>& Item)
{
	Reveal(Item);
	// In a list just built, the items above may still grow and push this one out of view.
	Revealing = Item;
	RevealFrames = RevealAgainFrames;
	SetCanTick(true);
}

void SCenizaList::Reveal(const TSharedRef<SCenizaFocusable>& Item)
{
	// Room for the fade, so the focused item is never under it.
	Scroll->ScrollDescendantIntoView(Item, false, EDescendantScrollDestination::IntoView, EndCover);
}

void SCenizaList::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	const TSharedPtr<SCenizaFocusable> Item = Revealing.Pin();
	if (RevealFrames > 0 && Item.IsValid())
	{
		--RevealFrames;
		Reveal(Item.ToSharedRef());
		return;
	}
	RevealFrames = 0;
	SetCanTick(false);
}

void SCenizaList::ScrollPage(int32 Direction)
{
	const float Page = static_cast<float>(Scroll->GetCachedGeometry().GetLocalSize().Y) * PageShare;
	Scroll->SetScrollOffset(FMath::Clamp(Scroll->GetScrollOffset() + Page * Direction, 0.0f, Scroll->GetScrollOffsetOfEnd()));
}

void SCenizaList::ScrollStep(int32 Direction)
{
	Scroll->SetScrollOffset(FMath::Clamp(Scroll->GetScrollOffset() + StepDistance * Direction, 0.0f, Scroll->GetScrollOffsetOfEnd()));
}

float SCenizaList::GetScrollOffset() const
{
	return Scroll->GetScrollOffset();
}

void SCenizaList::SetScrollOffset(float Offset)
{
	Scroll->SetScrollOffset(FMath::Max(Offset, 0.0f));
}

bool SCenizaList::NeedsScrollBar() const
{
	return Scroll->GetScrollOffsetOfEnd() > ScrollSlack;
}

void SCenizaList::Empty()
{
	Scroll->ClearChildren();
}

bool SCenizaList::GetThumb(float Height, float& OutTop, float& OutLength) const
{
	const float End = Scroll->GetScrollOffsetOfEnd();
	if (End <= ScrollSlack || Height <= 0.0f)
	{
		return false;
	}
	OutLength = FMath::Min(Height, FMath::Max(Metric::ScrollThumbMin, Height * Scroll->GetViewFraction()));
	OutTop = (Height - OutLength) * FMath::Clamp(Scroll->GetScrollOffset() / End, 0.0f, 1.0f);
	return true;
}

void SCenizaList::DragTo(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	const float Height = static_cast<float>(MyGeometry.GetLocalSize().Y);
	float Top = 0.0f;
	float Length = 0.0f;
	if (!GetThumb(Height, Top, Length) || Height - Length <= 0.0f)
	{
		return;
	}
	const float At = static_cast<float>(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()).Y);
	const float Share = FMath::Clamp((At - Length * 0.5f) / (Height - Length), 0.0f, 1.0f);
	Scroll->SetScrollOffset(Share * Scroll->GetScrollOffsetOfEnd());
}

FReply SCenizaList::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	const FVector2D At = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton || At.X < MyGeometry.GetLocalSize().X - Gutter)
	{
		return FReply::Unhandled();
	}
	// The focus stays where it was: the bar is not an item.
	DragTo(MyGeometry, MouseEvent);
	return FReply::Handled().CaptureMouse(AsShared());
}

FReply SCenizaList::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	DragTo(MyGeometry, MouseEvent);
	return FReply::Handled();
}

FReply SCenizaList::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
}

int32 SCenizaList::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const FVector2f Size(AllottedGeometry.GetLocalSize());
	float Top = 0.0f;
	float Length = 0.0f;
	if (!GetThumb(Size.Y, Top, Length))
	{
		return Layer;
	}
	const float Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
	const float ViewWidth = Size.X - Gutter;
	const float Offset = Scroll->GetScrollOffset();

	const FVector2f View(ViewWidth, Size.Y);
	if (Offset > ScrollSlack)
	{
		PaintEnd(OutDrawElements, Layer + 1, AllottedGeometry, View, true, Opacity);
	}
	if (Offset < Scroll->GetScrollOffsetOfEnd() - ScrollSlack)
	{
		PaintEnd(OutDrawElements, Layer + 1, AllottedGeometry, View, false, Opacity);
	}

	const float BarLeft = Size.X - Metric::ScrollBarWidth;
	CenizaUiArt::PaintSolid(OutDrawElements, Layer + 1, AllottedGeometry, FVector2f(BarLeft, 0.0f),
		FVector2f(Metric::ScrollBarWidth, Size.Y), Color::Ink(Opacity));
	CenizaUiArt::PaintSolid(OutDrawElements, Layer + 2, AllottedGeometry, FVector2f(BarLeft, Top),
		FVector2f(Metric::ScrollBarWidth, Length), Color::Cream(Opacity));
	return Layer + 2;
}

void SCenizaList::PaintEnd(FSlateWindowElementList& OutDrawElements, int32 Layer, const FGeometry& AllottedGeometry, const FVector2f& View,
	bool bAtTop, float Opacity) const
{
	const FLinearColor Base = bOverScene ? Color::Ink(OverSceneOpacity) : Color::Panel(1.0f);
	const float Feather = FMath::Min(SideFeather, View.X * 0.5f);
	// One slice of the band over the scene, clear at both sides; From is measured from the list's end towards its middle.
	const auto Slice = [&](float From, float Height, float Strength)
	{
		FLinearColor Solid = Base;
		Solid.A *= Opacity * Strength;
		FLinearColor Side = Solid;
		Side.A = 0.0f;
		TArray<FSlateGradientStop> Stops;
		Stops.Reserve(4);
		Stops.Emplace(FVector2f(0.0f, 0.0f), Side);
		Stops.Emplace(FVector2f(Feather, 0.0f), Solid);
		Stops.Emplace(FVector2f(View.X - Feather, 0.0f), Solid);
		Stops.Emplace(FVector2f(View.X, 0.0f), Side);
		const FVector2f At(0.0f, bAtTop ? From : View.Y - From - Height);
		// Slate names a gradient after the direction of its lines: vertical lines vary along x.
		FSlateDrawElement::MakeGradient(OutDrawElements, Layer,
			AllottedGeometry.ToPaintGeometry(FVector2f(View.X, Height), FSlateLayoutTransform(At)), MoveTemp(Stops), Orient_Vertical);
	};

	// The arrow has a plain band of its own, so it never lies over words.
	if (!bOverScene)
	{
		FLinearColor Solid = Base;
		Solid.A *= Opacity;
		FLinearColor Gone = Base;
		Gone.A = 0.0f;
		TArray<FSlateGradientStop> Stops;
		Stops.Reserve(3);
		Stops.Emplace(FVector2f(0.0f, 0.0f), bAtTop ? Solid : Gone);
		Stops.Emplace(FVector2f(0.0f, bAtTop ? Metric::ScrollArrowSize : Metric::ScrollFade), Solid);
		Stops.Emplace(FVector2f(0.0f, EndCover), bAtTop ? Gone : Solid);
		const FVector2f At(0.0f, bAtTop ? 0.0f : View.Y - EndCover);
		// Slate names a gradient after the direction of its lines: horizontal lines vary along y.
		FSlateDrawElement::MakeGradient(OutDrawElements, Layer,
			AllottedGeometry.ToPaintGeometry(FVector2f(View.X, EndCover), FSlateLayoutTransform(At)), MoveTemp(Stops), Orient_Horizontal);
	}
	else
	{
		constexpr float StepHeight = Metric::ScrollFade / FadeSteps;
		Slice(0.0f, Metric::ScrollArrowSize, 1.0f);
		for (int32 Step = 0; Step < FadeSteps; ++Step)
		{
			Slice(Metric::ScrollArrowSize + StepHeight * Step, StepHeight, 1.0f - (Step + 1.0f) / (FadeSteps + 1.0f));
		}
	}

	const FVector2f ArrowSize(Metric::ScrollArrowSize, Metric::ScrollArrowSize);
	const FVector2f ArrowAt((View.X - ArrowSize.X) * 0.5f, bAtTop ? 0.0f : View.Y - ArrowSize.Y);
	CenizaUiArt::Paint(OutDrawElements, Layer + 1, AllottedGeometry, ArrowAt, ArrowSize,
		bAtTop ? CenizaUiArt::EArt::ArrowUp : CenizaUiArt::EArt::ArrowDown, Color::Cream(Opacity));
}
