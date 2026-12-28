#include "SCenizaCapped.h"

#include "Layout/ArrangedChildren.h"

void SCenizaCapped::Construct(const FArguments& InArgs)
{
	MaxWidth = InArgs._MaxWidth;
	ChildSlot[InArgs._Content.Widget];
}

void SCenizaCapped::OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const
{
	const TSharedRef<SWidget> Child = ChildSlot.GetWidget();
	if (!ArrangedChildren.Accepts(Child->GetVisibility()))
	{
		return;
	}
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const float Width = FMath::Min(Size.X, MaxWidth);
	ArrangedChildren.AddWidget(
		AllottedGeometry.MakeChild(Child, FVector2f(Width, Size.Y), FSlateLayoutTransform(FVector2f((Size.X - Width) * 0.5f, 0.0f))));
}
