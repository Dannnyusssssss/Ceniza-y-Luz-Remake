#include "SCenizaPage.h"

#include "Framework/Application/SlateApplication.h"

#include "CenizaUiLayout.h"

#include "SCenizaActionBar.h"
#include "SCenizaFocusable.h"
#include "SCenizaList.h"
#include "SCenizaMenuArea.h"

using Ceniza::EUiCommand;

void SCenizaPage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	Kit = InKit;
	OnBack = InArgs._OnBack;
}

void SCenizaPage::SetPageContent(const TSharedRef<SWidget>& Content)
{
	ChildSlot[SNew(SCenizaMenuArea)[Content]];
}

void SCenizaPage::AddItem(const TSharedRef<SCenizaFocusable>& Item, int32 Column)
{
	Entries.Add({Item, Column});
}

void SCenizaPage::SetColumnList(int32 Column, const TSharedRef<SCenizaList>& List)
{
	Lists.Add(Column, List);
}

void SCenizaPage::SetInitialItem(const TSharedRef<SCenizaFocusable>& Item)
{
	Initial = Item;
}

void SCenizaPage::ResetItems()
{
	Entries.Reset();
	Lists.Reset();
	Initial.Reset();
	HeldItem.Reset();
	ActionBar.Reset();
	LastIndex = 0;
}

bool SCenizaPage::IsUsable(int32 Index) const
{
	const TSharedPtr<SCenizaFocusable> Item = Entries.IsValidIndex(Index) ? Entries[Index].Item.Pin() : nullptr;
	return Item.IsValid() && Item->GetVisibility().IsVisible() && Item->SupportsKeyboardFocus();
}

int32 SCenizaPage::FindFocused() const
{
	const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetKeyboardFocusedWidget();
	if (Focused.IsValid())
	{
		for (int32 Index = 0; Index < Entries.Num(); ++Index)
		{
			if (Entries[Index].Item.Pin() == Focused)
			{
				return Index;
			}
		}
	}
	return INDEX_NONE;
}

void SCenizaPage::FocusEntry(int32 Index)
{
	if (IsUsable(Index))
	{
		LastIndex = Index;
		FSlateApplication::Get().SetKeyboardFocus(Entries[Index].Item.Pin(), EFocusCause::SetDirectly);
	}
}

void SCenizaPage::FocusInitial()
{
	const TSharedPtr<SCenizaFocusable> Wanted = Initial.Pin();
	for (int32 Index = 0; Wanted.IsValid() && Index < Entries.Num(); ++Index)
	{
		if (Entries[Index].Item.Pin() == Wanted && IsUsable(Index))
		{
			FocusEntry(Index);
			return;
		}
	}
	FocusEntry(Ceniza::NearestFocus(0, Entries.Num(), [this](int32 Index) { return IsUsable(Index); }));
}

void SCenizaPage::EnsureFocus()
{
	const int32 Focused = FindFocused();
	if (Focused != INDEX_NONE)
	{
		LastIndex = Focused;
		return;
	}
	FocusEntry(Ceniza::NearestFocus(LastIndex, Entries.Num(), [this](int32 Index) { return IsUsable(Index); }));
}

void SCenizaPage::MoveInColumn(int32 Current, int32 Step)
{
	const int32 Column = Entries[Current].Column;
	FocusEntry(Ceniza::StepFocus(
		Current, Step, Entries.Num(), true, [this, Column](int32 Index) { return Entries[Index].Column == Column && IsUsable(Index); }));
}

void SCenizaPage::MoveToColumn(int32 Current, int32 Step)
{
	// The same place down the neighbouring column, or its last item if it is shorter.
	const int32 Column = Entries[Current].Column;
	int32 Position = 0;
	for (int32 Index = 0; Index < Current; ++Index)
	{
		Position += Entries[Index].Column == Column && IsUsable(Index) ? 1 : 0;
	}
	int32 Target = INDEX_NONE;
	int32 TargetColumn = Column;
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const int32 Other = Entries[Index].Column;
		const bool bThatSide = Step > 0 ? Other > Column : Other < Column;
		const bool bCloser = TargetColumn == Column || (Step > 0 ? Other < TargetColumn : Other > TargetColumn);
		if (bThatSide && bCloser && IsUsable(Index))
		{
			TargetColumn = Other;
		}
	}
	for (int32 Index = 0, Seen = 0; TargetColumn != Column && Index < Entries.Num(); ++Index)
	{
		if (Entries[Index].Column == TargetColumn && IsUsable(Index))
		{
			Target = Index;
			if (Seen++ == Position)
			{
				break;
			}
		}
	}
	FocusEntry(Target);
}

void SCenizaPage::Handle(EUiCommand Command)
{
	if (Command == EUiCommand::Back)
	{
		const FSimpleDelegate Action = OnBack;
		Action.ExecuteIfBound();
		return;
	}
	EnsureFocus();
	const int32 Current = FindFocused();
	if (Current == INDEX_NONE)
	{
		return;
	}
	const TSharedPtr<SCenizaFocusable> Item = Entries[Current].Item.Pin();
	switch (Command)
	{
		case EUiCommand::Up:
			MoveInColumn(Current, -1);
			break;
		case EUiCommand::Down:
			MoveInColumn(Current, 1);
			break;
		case EUiCommand::Left:
		case EUiCommand::Right:
		{
			const int32 Step = Command == EUiCommand::Left ? -1 : 1;
			if (!Item->HandleSide(Step))
			{
				MoveToColumn(Current, Step);
			}
			break;
		}
		case EUiCommand::Next:
		case EUiCommand::Previous:
			FocusEntry(Ceniza::StepFocus(
				Current, Command == EUiCommand::Next ? 1 : -1, Entries.Num(), true, [this](int32 Index) { return IsUsable(Index); }));
			break;
		case EUiCommand::PageUp:
		case EUiCommand::PageDown:
		{
			const TWeakPtr<SCenizaList>* List = Lists.Find(Entries[Current].Column);
			if (const TSharedPtr<SCenizaList> Pinned = List ? List->Pin() : nullptr)
			{
				Pinned->ScrollPage(Command == EUiCommand::PageDown ? 1 : -1);
			}
			break;
		}
		case EUiCommand::Confirm:
			HeldItem = Item;
			Item->SetHeld(true);
			Item->Activate();
			break;
		default:
			break;
	}
}

void SCenizaPage::ReleaseConfirm()
{
	if (const TSharedPtr<SCenizaFocusable> Item = HeldItem.Pin())
	{
		Item->SetHeld(false);
	}
	HeldItem.Reset();
}

int32 SCenizaPage::GetFocusedIndex() const
{
	// Asked every frame by the action bar: no search through Slate's focus path.
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const TSharedPtr<SCenizaFocusable> Item = Entries[Index].Item.Pin();
		if (Item.IsValid() && Item->HasKeyboardFocus())
		{
			return Index;
		}
	}
	return LastIndex;
}

void SCenizaPage::FocusIndex(int32 Index)
{
	FocusEntry(Ceniza::NearestFocus(Index, Entries.Num(), [this](int32 Other) { return IsUsable(Other); }));
}

FText SCenizaPage::GetConfirmLabel(FText ScreenLabel) const
{
	const int32 Index = GetFocusedIndex();
	if (Entries.IsValidIndex(Index))
	{
		if (const TSharedPtr<SCenizaFocusable> Item = Entries[Index].Item.Pin())
		{
			const TOptional<FText> Hint = Item->GetConfirmHint();
			if (Hint.IsSet())
			{
				return Hint.GetValue();
			}
		}
	}
	return ScreenLabel;
}

TSharedRef<SWidget> SCenizaPage::MakeActionBar(TArray<FCenizaBarAction> Actions, float LineWidth)
{
	for (FCenizaBarAction& Action : Actions)
	{
		if (Action.Prompt == ECenizaPrompt::Confirm)
		{
			Action.LiveLabel = TAttribute<FText>::CreateSP(this, &SCenizaPage::GetConfirmLabel, Action.Label);
		}
	}
	const TSharedRef<SCenizaActionBar> Bar = SNew(SCenizaActionBar, Kit).Actions(Actions).LineWidth(LineWidth);
	ActionBar = Bar;
	return Bar;
}

void SCenizaPage::SetCovered(bool bCovered)
{
	if (const TSharedPtr<SWidget> Bar = ActionBar.Pin())
	{
		Bar->SetVisibility(bCovered ? EVisibility::Hidden : EVisibility::SelfHitTestInvisible);
	}
}

void SCenizaPage::PlayOpen()
{
	OpenedAt = FSlateApplication::Get().GetCurrentTime();
	ClosingAt = -1.0;
	SetColorAndOpacity(TAttribute<FLinearColor>(this, &SCenizaPage::GetFadeTint));
	SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>(this, &SCenizaPage::GetSlide));
}

void SCenizaPage::PlayClose(FSimpleDelegate OnDone)
{
	OnClosed = OnDone;
	ClosingAt = FSlateApplication::Get().GetCurrentTime();
	// Active timers run on real time, so this works with the game paused.
	RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateSP(this, &SCenizaPage::WaitForClose));
}

EActiveTimerReturnType SCenizaPage::WaitForClose(double CurrentTime, float DeltaTime)
{
	if (FSlateApplication::Get().GetCurrentTime() - ClosingAt < GetPageMotion().Close)
	{
		return EActiveTimerReturnType::Continue;
	}
	OnClosed.ExecuteIfBound();
	return EActiveTimerReturnType::Stop;
}

float SCenizaPage::GetOpenShare() const
{
	const bool bClosing = ClosingAt >= 0.0;
	const float Duration = bClosing ? GetPageMotion().Close : GetPageMotion().Open;
	const double From = bClosing ? ClosingAt : OpenedAt;
	if (Duration <= 0.0f || From < 0.0)
	{
		return bClosing ? 0.0f : 1.0f;
	}
	const float Progress = FMath::Clamp(static_cast<float>((FSlateApplication::Get().GetCurrentTime() - From) / Duration), 0.0f, 1.0f);
	return bClosing ? 1.0f - Progress : Progress;
}

FLinearColor SCenizaPage::GetFadeTint() const
{
	return CenizaUi::Color::Fade(GetOpenShare());
}

TOptional<FSlateRenderTransform> SCenizaPage::GetSlide() const
{
	return FSlateRenderTransform(FVector2f(0.0f, GetPageMotion().Slide * (1.0f - GetOpenShare())));
}

FReply SCenizaPage::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// A click on the background keeps the focus where it was.
	return FReply::Handled();
}

FReply SCenizaPage::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	return FReply::Handled();
}

FCursorReply SCenizaPage::OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const
{
	if (Kit.Device.IsValid() && !Kit.Device->State.IsCursorShown())
	{
		return FCursorReply::Cursor(EMouseCursor::None);
	}
	return FCursorReply::Cursor(EMouseCursor::Default);
}
