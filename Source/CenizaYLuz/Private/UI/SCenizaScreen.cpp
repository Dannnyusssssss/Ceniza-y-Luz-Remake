#include "SCenizaScreen.h"

#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"

void SCenizaScreen::Construct(const FArguments& InArgs)
{
	OnBack = InArgs._OnBack;

	FLinearColor Backdrop = CenizaUi::Backdrop;
	if (InArgs._bTransparent)
	{
		Backdrop.A = 0.82f;
	}

	ChildSlot[SNew(SBorder)
			.BorderImage(CenizaUi::Solid())
			.BorderBackgroundColor(Backdrop)
			.HAlign(HAlign_Center)
			.VAlign(InArgs._bFillHeight ? VAlign_Fill : VAlign_Center)
			.Padding(FMargin(48.0f, 32.0f))[SNew(SBox).MaxDesiredWidth(InArgs._MaxWidth)[InArgs._Content.Widget]]];
}

FReply SCenizaScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent)
{
	if (OnBack.IsBound() && !KeyEvent.IsRepeat() &&
		FSlateApplication::Get().GetNavigationActionFromKey(KeyEvent) == EUINavigationAction::Back)
	{
		OnBack.Execute();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}
