#include "SCenizaSplit.h"

#include "Layout/ArrangedChildren.h"

SCenizaSplit::SCenizaSplit() : Children(this) {}

void SCenizaSplit::Construct(const FArguments& InArgs, const TSharedRef<SWidget>& Main, const TSharedRef<SWidget>& Aside)
{
	MainMinWidth = InArgs._MainMinWidth;
	Gap = InArgs._Gap;
	Children.Add(Main);
	Children.Add(Aside);
}

bool SCenizaSplit::IsStacked(float Width) const
{
	const float AsideWidth = static_cast<float>(Children[1]->GetDesiredSize().X);
	return Width > 0.0f && MainMinWidth + Gap + AsideWidth > Width;
}

void SCenizaSplit::OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const
{
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	ArrangedWidth = Size.X;
	const TSharedRef<SWidget> Main = ConstCastSharedRef<SWidget>(Children[0]);
	const TSharedRef<SWidget> Aside = ConstCastSharedRef<SWidget>(Children[1]);
	const FVector2f MainDesired(Main->GetDesiredSize());
	const FVector2f AsideDesired(Aside->GetDesiredSize());

	const auto Place = [&](const TSharedRef<SWidget>& Child, const FVector2f& At, const FVector2f& Extent)
	{ ArrangedChildren.AddWidget(AllottedGeometry.MakeChild(Child, Extent, FSlateLayoutTransform(At))); };

	if (IsStacked(Size.X))
	{
		Place(Main, FVector2f::ZeroVector, FVector2f(Size.X, MainDesired.Y));
		Place(Aside, FVector2f(FMath::Max(0.0f, Size.X - AsideDesired.X), MainDesired.Y), AsideDesired);
		return;
	}
	const float MainWidth = FMath::Max(0.0f, Size.X - Gap - AsideDesired.X);
	Place(Main, FVector2f(0.0f, (Size.Y - MainDesired.Y) * 0.5f), FVector2f(MainWidth, MainDesired.Y));
	Place(Aside, FVector2f(Size.X - AsideDesired.X, (Size.Y - AsideDesired.Y) * 0.5f), AsideDesired);
}

FVector2D SCenizaSplit::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	const FVector2D Main = Children[0]->GetDesiredSize();
	const FVector2D Aside = Children[1]->GetDesiredSize();
	if (IsStacked(ArrangedWidth))
	{
		return FVector2D(FMath::Max(MainMinWidth, static_cast<float>(Aside.X)), Main.Y + Aside.Y);
	}
	return FVector2D(MainMinWidth + Gap + Aside.X, FMath::Max(Main.Y, Aside.Y));
}
