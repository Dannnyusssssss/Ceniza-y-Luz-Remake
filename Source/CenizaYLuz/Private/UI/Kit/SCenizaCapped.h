#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

/** Gives what it holds the width there is up to a limit, centred, and all the height: a wide screen made for any window. */
class SCenizaCapped : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaCapped) : _MaxWidth(0.0f) {}
	SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_ARGUMENT(float, MaxWidth)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override;

private:
	float MaxWidth = 0.0f;
};
