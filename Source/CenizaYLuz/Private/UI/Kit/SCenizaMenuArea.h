#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

/**
 * Keeps a menu in a centred 16:9 area on wider screens. Veils and dimming layers inside still reach the edges of the screen:
 * they paint outwards.
 */
class SCenizaMenuArea : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaMenuArea) {}
	SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override;
};
