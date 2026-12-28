#pragma once

#include "CoreMinimal.h"
#include "Layout/Children.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SPanel.h"

/**
 * Words on the left and something beside them on the right. When the longest word would not fit beside it, the second goes
 * below instead, so a word is never broken in two.
 */
class SCenizaSplit : public SPanel
{
public:
	SLATE_BEGIN_ARGS(SCenizaSplit) : _MainMinWidth(0.0f), _Gap(0.0f) {}
	/** The width of the longest word on the left. */
	SLATE_ARGUMENT(float, MainMinWidth)
	SLATE_ARGUMENT(float, Gap)
	SLATE_END_ARGS()

	SCenizaSplit();

	void Construct(const FArguments& InArgs, const TSharedRef<SWidget>& Main, const TSharedRef<SWidget>& Aside);

	virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override;
	virtual FChildren* GetChildren() override { return &Children; }

protected:
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	bool IsStacked(float Width) const;

	TSlotlessChildren<SWidget> Children;
	float MainMinWidth = 0.0f;
	float Gap = 0.0f;
	/** The width of the last layout: the height asked for depends on it, as with wrapped text. */
	mutable float ArrangedWidth = 0.0f;
};
