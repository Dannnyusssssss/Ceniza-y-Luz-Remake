#include "SCenizaActionBar.h"

#include "Styling/StyleDefaults.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

using namespace CenizaUi;

void SCenizaActionBar::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	Actions = InArgs._Actions;
	Actions.StableSort([](const FCenizaBarAction& A, const FCenizaBarAction& B) { return A.Prompt < B.Prompt; });
	ensureMsgf(Actions.Num() <= MaxActions, TEXT("The action bar holds %d hints at most."), MaxActions);

	const bool bFixed = InArgs._LineWidth > 0.0f;
	const TSharedRef<SWrapBox> Line =
		SNew(SWrapBox).UseAllottedSize(!bFixed).PreferredSize(bFixed ? InArgs._LineWidth : 100.0f).HAlign(HAlign_Right);
	for (int32 Index = 0; Index < FMath::Min(Actions.Num(), MaxActions); ++Index)
	{
		const FCenizaBarAction& Action = Actions[Index];
		const TSharedRef<STextBlock> Label = CenizaKit::Text(InKit, ETextStyle::Label, Action.Label, Color::Cream(), true);
		Label->SetAutoWrapText(false);
		TAttribute<EVisibility> Shown = EVisibility::Visible;
		if (Action.LiveLabel.IsSet())
		{
			const TAttribute<FText> Live = Action.LiveLabel;
			Label->SetText(Live);
			Shown = TAttribute<EVisibility>::CreateLambda(
				[Live]() { return Live.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; });
		}
		const FSimpleDelegate OnClicked = Action.OnClicked;
		Line->AddSlot().Padding(Metric::ActionGap, Metric::SmallGap, 0.0f, 0.0f)[SNew(SBorder)
				.Visibility(Shown)
				.BorderImage(FStyleDefaults::GetNoBrush())
				.Padding(0.0f)
				.OnMouseButtonDown_Lambda(
					[OnClicked](const FGeometry&, const FPointerEvent& Event)
					{
						if (Event.GetEffectingButton() != EKeys::LeftMouseButton)
						{
							return FReply::Unhandled();
						}
						OnClicked.ExecuteIfBound();
						return FReply::Handled();
					})[SNew(SHorizontalBox) +
					   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SCenizaActionIcon, InKit).Prompt(Action.Prompt)] +
					   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[Label]]];
	}
	ChildSlot[Line];
}
