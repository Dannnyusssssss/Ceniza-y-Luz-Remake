#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

class SCenizaPage;
class SOverlay;

/**
 * The screens built with the kit, one over another. Only the top one gets input. Closing it gives the focus back to what
 * opened it. They are scaled by the screen's short side alone (their text size comes from the text styles), with a floor so
 * the smallest text stays readable.
 */
class FCenizaUiStack : public TSharedFromThis<FCenizaUiStack>
{
public:
	/** The widget to put in the game window. */
	TSharedRef<SWidget> MakeWidget();

	/** bHidesBelow: the screen underneath is not seen (rather than showing around it). */
	void Push(const TSharedRef<SCenizaPage>& Page, bool bHidesBelow = false);
	void Pop();
	/** Removes every screen at once, without animation. */
	void Clear();

	TSharedPtr<SCenizaPage> GetTop() const;

	/** True also while the stack is out of sight: nothing of it takes input then. */
	bool IsEmpty() const { return bHidden || Pages.IsEmpty(); }

	/** Puts the whole stack out of sight (an older screen is over the menu), keeping its screens. */
	void SetShown(bool bShown);

private:
	struct FEntry
	{
		TSharedPtr<SCenizaPage> Page;
		/** What had the focus when this screen opened. */
		TWeakPtr<SWidget> FocusBefore;
	};

	/** Turns the engine's interface scale into the kit's (they differ only below the floor). */
	static float GetScaleCorrection();
	void Remove(TSharedRef<SCenizaPage> Page);

	TArray<FEntry> Pages;
	TSharedPtr<SWidget> Root;
	TSharedPtr<SOverlay> Layers;
	bool bHidden = false;
};
