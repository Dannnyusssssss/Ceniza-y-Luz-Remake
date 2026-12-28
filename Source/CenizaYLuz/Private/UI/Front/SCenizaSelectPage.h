#pragma once

#include "CoreMinimal.h"

#include "CenizaSelection.h"

#include "../Kit/SCenizaPage.h"

class ACenizaMenuStage;
class APlayerController;
class SCenizaTwinItem;

/**
 * The choice between the twins over their scene: the title at the top, each twin's name under it (the twin itself answers
 * to the mouse too) and the action bar. It moves the focus and turns the model on the stage's selection rules; asking the
 * question and starting the game are the host's job. With no stage (a map without the scene) the choice still works.
 */
class SCenizaSelectPage : public SCenizaPage
{
public:
	DECLARE_DELEGATE_OneParam(FOnChosen, int32);

	SLATE_BEGIN_ARGS(SCenizaSelectPage) {}
	SLATE_ARGUMENT(TWeakObjectPtr<ACenizaMenuStage>, Stage)
	SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Player)
	/** A twin was picked: ask before starting. */
	SLATE_EVENT(FOnChosen, OnChosen)
	SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	/** The choice was accepted: the Blade goes out, and any key or click skips it. */
	void Leave();

	bool IsLeaving() const { return bLeaving; }

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual void Handle(Ceniza::EUiCommand Command) override;
	virtual void HandleRelease(Ceniza::EUiCommand Command) override;
	virtual void HandleLook(float Value) override;
	virtual void SetCovered(bool bCovered) override;
	virtual bool TakesAnyKey() const override { return bLeaving; }
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

#if !UE_BUILD_SHIPPING
	/** Development: moves the focus, now or many times in quick succession; and hides the words, to measure contrast. */
	void DebugFocus(int32 Twin);
	void DebugSwitch(int32 Times, double Seconds);
	void DebugHideWords();
#endif

private:
	TSharedRef<SWidget> MakeTitle();
	TSharedRef<SWidget> MakeFoot();
	TSharedRef<SWidget> MakeTwin(int32 Twin);
	/** Puts each twin's item over its model and its name under its feet. */
	void Place(const FGeometry& AllottedGeometry);
	Ceniza::FSelectScene* GetSelection() const;
	void Turn(double Degrees);
	void ConfirmFocused();

	TWeakObjectPtr<ACenizaMenuStage> Stage;
	TWeakObjectPtr<APlayerController> Player;
	FOnChosen OnChosen;
	FSimpleDelegate OnLeaveScreen;

	TSharedPtr<SCenizaTwinItem> Items[Ceniza::SelectTwinCount];
	TSharedPtr<SWidget> Foot;
	/** What is written on the two veils of the screen. */
	TSharedPtr<SWidget> HeadWords;
	TSharedPtr<SWidget> FootWords;
	/** Where each item goes (design units of the page) and how much room its model takes. */
	FVector2f ItemAt[Ceniza::SelectTwinCount] = {FVector2f::ZeroVector, FVector2f::ZeroVector};
	float ModelHeight[Ceniza::SelectTwinCount] = {0.0f, 0.0f};
	float ItemWidth = 0.0f;
	/** The tallest the words of a twin have been: the focused ones. */
	float WordsHeight = 0.0f;
	/** Keys held to turn (+1 left, -1 right) and the stick pushed sideways. */
	bool bTurningLeft = false;
	bool bTurningRight = false;
	float Stick = 0.0f;
	bool bLeaving = false;
};
