#include "SCenizaMenuArea.h"

#include "Layout/ArrangedChildren.h"

#include "CenizaUiLayout.h"

void SCenizaMenuArea::Construct(const FArguments& InArgs)
{
	ChildSlot[InArgs._Content.Widget];
}

void SCenizaMenuArea::OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const
{
	const TSharedRef<SWidget> Child = ChildSlot.GetWidget();
	if (!ArrangedChildren.Accepts(Child->GetVisibility()))
	{
		return;
	}
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const float Width = Ceniza::GetMenuWidth(Size.X, Size.Y);
	ArrangedChildren.AddWidget(
		AllottedGeometry.MakeChild(Child, FVector2f(Width, Size.Y), FSlateLayoutTransform(FVector2f((Size.X - Width) * 0.5f, 0.0f))));
}
