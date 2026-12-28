#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

#include "../Kit/SCenizaFocusable.h"

/**
 * One twin of the selection: the room over its model and, under it, its name. Pointing at either gives it the focus and a
 * click chooses it; dragging turns the model. While it is the current twin the name sits on the plate, with the spark, and
 * the epithet and the line of character show under it; otherwise only the name.
 */
class SCenizaTwinItem : public SCenizaFocusable
{
public:
	/** Sideways movement of a drag, in design pixels. */
	DECLARE_DELEGATE_OneParam(FOnDragged, float);

	SLATE_BEGIN_ARGS(SCenizaTwinItem) : _ModelHeight(0.0f), _Width(0.0f) {}
	SLATE_ARGUMENT(FText, Name)
	SLATE_ARGUMENT(FText, Epithet)
	SLATE_ARGUMENT(FText, Tagline)
	/** Room over the words for the model: it answers to the mouse too. */
	SLATE_ATTRIBUTE(float, ModelHeight)
	SLATE_ARGUMENT(float, Width)
	/** The twin that is chosen right now: it stays so while a modal holds the focus. Without it, the focus says it. */
	SLATE_ATTRIBUTE(bool, Current)
	SLATE_EVENT(FSimpleDelegate, OnPressed)
	SLATE_EVENT(FOnDragged, OnDragged)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	/** How far under the top of the words the name starts, how far the veil goes on under them and around them. */
	static float GetWordsInset();
	static float GetWordsOutset();
	static float GetWordsMargin();

	/** Height of the words as they are now. */
	float GetWordsHeight() const;

	virtual void Activate() override;

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

#if !UE_BUILD_SHIPPING
	/** Development: the veils with nothing written on them, to measure what lies behind the words. */
	void DebugHideWords();
#endif

protected:
	virtual void Click(const FPointerEvent& MouseEvent) override;

private:
	bool IsCurrent() const;
	TSharedPtr<SWidget> Words;
	TArray<TSharedPtr<SWidget>> Written;
	TAttribute<bool> Current;
	FSimpleDelegate OnPressed;
	FOnDragged OnDragged;
	/** Screen places of the press and of the last move of a drag. */
	float PressedAt = 0.0f;
	float DraggedFrom = 0.0f;
	bool bDragged = false;
};
