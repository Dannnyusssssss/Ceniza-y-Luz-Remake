#include "SCenizaDialoguePage.h"

#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "../Kit/SCenizaFocusable.h"
#include "../Kit/SCenizaPanel.h"
#include "CenizaPanelParts.h"

using namespace CenizaUi;

namespace
{
	constexpr float PanelWidth = 1180.0f;
	constexpr int32 LineCount = 3;
	/** Height of a line, in text sizes. */
	constexpr float LineBox = 1.4f;

	/** The panel as one target: confirm and click both move the text on. */
	class SCenizaTapArea : public SCenizaFocusable
	{
	public:
		SLATE_BEGIN_ARGS(SCenizaTapArea) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_EVENT(FSimpleDelegate, OnPressed)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs, const FCenizaKit& InKit)
		{
			Kit = InKit;
			OnPressed = InArgs._OnPressed;
			ChildSlot[InArgs._Content.Widget];
		}

		virtual void Activate() override
		{
			// The press may close the screen: keep the delegate alive until it returns.
			const FSimpleDelegate Action = OnPressed;
			Action.ExecuteIfBound();
		}

	private:
		FSimpleDelegate OnPressed;
	};
} // namespace

void SCenizaDialoguePage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	SCenizaPage::Construct(SCenizaPage::FArguments().OnBack(InArgs._OnBack), InKit);
	OnAdvance = InArgs._OnAdvance;
	OnKey = InArgs._OnKey;
	OnGetShown = InArgs._OnGetShown;
}

void SCenizaDialoguePage::Refresh(const FCenizaDialogueView& View)
{
	ResetItems();
	Lines = View.Lines;
	Blocks.Reset();

	const float LineHeight = TextPx(ETextStyle::Body, Kit.TextSize) * LineBox;
	const TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	for (int32 Index = 0; Index < FMath::Max(LineCount, Lines.Num()); ++Index)
	{
		const TSharedRef<STextBlock> Block = CenizaPanelParts::Line(Kit, ETextStyle::Body, FText::GetEmpty(), Color::Cream());
		Blocks.Add(Block);
		Body->AddSlot().AutoHeight()[SNew(SBox).HeightOverride(LineHeight).VAlign(VAlign_Center)[Block]];
	}
	Body->AddSlot().AutoHeight().HAlign(HAlign_Right)[CenizaPanelParts::ConfirmHint(Kit, View.Hint)];

	const TSharedRef<SCenizaTapArea> Area =
		SNew(SCenizaTapArea, Kit).OnPressed(OnAdvance)[SNew(SCenizaPanel).Padding(FMargin(40.0f, Metric::Gap))[Body]];
	AddItem(Area);
	SetInitialItem(Area);

	SetPageContent(
		SNew(SOverlay) +
		SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Bottom)
			.Padding(0.0f, 0.0f, 0.0f, Metric::SafeTop)[SNew(SBox).WidthOverride(
				PanelWidth)[SNew(SVerticalBox) +
							SVerticalBox::Slot()
								.AutoHeight()
								.HAlign(HAlign_Left)
								.Padding(40.0f, 0.0f, 0.0f, 0.0f)[SNew(SCenizaPanel)
										.Padding(FMargin(Metric::Gap, Metric::SmallGap))
										.Opacity(1.0f)[CenizaPanelParts::Line(Kit, ETextStyle::Button, View.Speaker, View.SpeakerColor)]] +
							SVerticalBox::Slot().AutoHeight()[Area]]]);
	FocusInitial();

	Shown = INDEX_NONE;
	UpdateShown();
}

int32 SCenizaDialoguePage::GetLength() const
{
	int32 Total = 0;
	for (const FString& Text : Lines)
	{
		Total += Text.Len();
	}
	return Total;
}

void SCenizaDialoguePage::UpdateShown()
{
	const int32 Length = GetLength();
	const int32 Now = OnGetShown.IsBound() ? FMath::Min(OnGetShown.Execute(), Length) : Length;
	if (Now != Shown)
	{
		Shown = Now;
		int32 Left = Now;
		for (int32 Index = 0; Index < Blocks.Num(); ++Index)
		{
			const FString& Text = Lines.IsValidIndex(Index) ? Lines[Index] : FString();
			const int32 Count = FMath::Clamp(Left, 0, Text.Len());
			Left -= Count;
			Blocks[Index]->SetText(FText::AsCultureInvariant(Text.Left(Count)));
		}
	}
	// A timer only while letters are still to come.
	if (Shown < Length && !bRevealing)
	{
		bRevealing = true;
		RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateSP(this, &SCenizaDialoguePage::Reveal));
	}
}

EActiveTimerReturnType SCenizaDialoguePage::Reveal(double CurrentTime, float DeltaTime)
{
	UpdateShown();
	bRevealing = Shown < GetLength();
	return bRevealing ? EActiveTimerReturnType::Continue : EActiveTimerReturnType::Stop;
}

bool SCenizaDialoguePage::HandleKey(const FKeyEvent& Event)
{
	// A key still held from the game (its repeats) is taken and does nothing.
	if (Event.IsRepeat())
	{
		return true;
	}
	return OnKey.IsBound() && OnKey.Execute(Event.GetKey());
}
