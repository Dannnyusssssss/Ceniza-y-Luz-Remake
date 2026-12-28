#include "CenizaContrast.h"
#include "CenizaTextSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/ArrangedChildren.h"
#include "Misc/AutomationTest.h"
#include "UI/CenizaUiStyle.h"
#include "UI/Kit/SCenizaList.h"
#include "UI/Kit/SCenizaRowButton.h"
#include "UI/Settings/SCenizaSettingsPage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags ScreenTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr int32 TabCount = static_cast<int32>(ECenizaSettingsTab::Count);

	/** One text as laid out: the piece it belongs to and how it came out. */
	struct FLabelLayout
	{
		FString Text;
		/** A tab's name (the others are on a row). */
		bool bTab = false;
		FVector2f BoxPosition = FVector2f::ZeroVector;
		FVector2f BoxSize = FVector2f::ZeroVector;
		float Wanted = 0.0f;
		float LongestWord = 0.0f;
		float Given = 0.0f;
		float Scale = 1.0f;
	};

	/** The widest word of a text in its own font: what must fit on a line that wraps. */
	float GetLongestWord(const STextBlock& Block)
	{
		TArray<FString> Words;
		Block.GetText().ToString().ParseIntoArrayWS(Words);
		float Longest = 0.0f;
		const TSharedRef<STextBlock> Sample = SNew(STextBlock).Font(Block.GetFont());
		for (const FString& Word : Words)
		{
			Sample->SetText(FText::FromString(Word));
			Sample->SlatePrepass(1.0f);
			Longest = FMath::Max(Longest, static_cast<float>(Sample->GetDesiredSize().X));
		}
		return Longest;
	}

	/** Arranges the tree below Widget and collects the texts of its tabs and rows. */
	void CollectLabels(const TSharedRef<SWidget>& Widget, const FGeometry& Geometry, TArray<FLabelLayout>& Out, const FLabelLayout* Box)
	{
		FArrangedChildren Children(EVisibility::Visible);
		Widget->ArrangeChildren(Geometry, Children);
		for (int32 Index = 0; Index < Children.Num(); ++Index)
		{
			const FArrangedWidget& Child = Children[Index];
			const FString Type = Child.Widget->GetType().ToString();
			const bool bTab = Type == TEXT("SCenizaTab");
			if (bTab || Type == TEXT("SCenizaRowButton") || Type == TEXT("SCenizaSelector") || Type == TEXT("SCenizaBindingRow"))
			{
				FLabelLayout Piece;
				Piece.bTab = bTab;
				Piece.BoxPosition = FVector2f(Child.Geometry.GetAbsolutePosition());
				Piece.BoxSize = FVector2f(Child.Geometry.GetAbsoluteSize());
				CollectLabels(Child.Widget, Child.Geometry, Out, &Piece);
				continue;
			}
			if (Box && Type == TEXT("STextBlock"))
			{
				const TSharedRef<STextBlock> Text = StaticCastSharedRef<STextBlock>(Child.Widget);
				FLabelLayout Label = *Box;
				Label.Text = Text->GetText().ToString();
				Label.Wanted = Text->GetDesiredSize().X;
				Label.LongestWord = GetLongestWord(*Text);
				Label.Given = Child.Geometry.GetLocalSize().X;
				Label.Scale = Child.Geometry.GetAccumulatedLayoutTransform().GetScale();
				Out.Add(Label);
			}
			CollectLabels(Child.Widget, Child.Geometry, Out, Box);
		}
	}

	/** Ticks the tree as a frame would (a scroll box and a wrapping line learn there what room they have) and finds the list. */
	void TickTree(const TSharedRef<SWidget>& Widget, const FGeometry& Geometry, TSharedPtr<SCenizaList>& OutList, FGeometry& OutListAt)
	{
		Widget->Tick(Geometry, 0.0, 0.0f);
		FArrangedChildren Children(EVisibility::All);
		Widget->ArrangeChildren(Geometry, Children);
		for (int32 Index = 0; Index < Children.Num(); ++Index)
		{
			const FArrangedWidget& Child = Children[Index];
			if (Child.Widget->GetType() == TEXT("SCenizaList"))
			{
				OutList = StaticCastSharedRef<SCenizaList>(Child.Widget);
				OutListAt = Child.Geometry;
			}
			TickTree(Child.Widget, Child.Geometry, OutList, OutListAt);
		}
	}

	TArray<FLabelLayout> LayOut(const TSharedRef<SWidget>& Screen, const FVector2f Size, TSharedPtr<SCenizaList>& List, FGeometry& ListAt)
	{
		const FGeometry Root = FGeometry::MakeRoot(Size, FSlateLayoutTransform());
		TArray<FLabelLayout> Labels;
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			Screen->MarkPrepassAsDirty();
			Screen->SlatePrepass(1.0f);
			TickTree(Screen, Root, List, ListAt);
		}
		CollectLabels(Screen, Root, Labels, nullptr);
		return Labels;
	}

	/** Where Wanted is arranged below Widget. */
	bool FindArranged(const TSharedRef<SWidget>& Widget, const FGeometry& Geometry, const TSharedRef<SWidget>& Wanted, FGeometry& OutAt)
	{
		FArrangedChildren Children(EVisibility::All);
		Widget->ArrangeChildren(Geometry, Children);
		for (int32 Index = 0; Index < Children.Num(); ++Index)
		{
			const FArrangedWidget& Child = Children[Index];
			if (Child.Widget == Wanted)
			{
				OutAt = Child.Geometry;
				return true;
			}
			if (FindArranged(Child.Widget, Child.Geometry, Wanted, OutAt))
			{
				return true;
			}
		}
		return false;
	}

	TSharedRef<SCenizaSettingsPage> MakeScreen(UCenizaTextSubsystem* Texts, Ceniza::ETextSize TextSize)
	{
		FCenizaKit Kit;
		Kit.Texts = Texts;
		Kit.Device = MakeShared<FCenizaUiDevice>();
		Kit.TextSize = TextSize;
		return SNew(SCenizaSettingsPage, Kit).CanClearData(true);
	}

	/** Every tab of the screen at one design size. bRows: the rows' words must fit too (the game's own texts, with room). */
	void CheckTabs(
		FAutomationTestBase& Test, const TSharedRef<SCenizaSettingsPage>& Screen, const FVector2f Size, const FString& Back, bool bRows)
	{
		TArray<FLabelLayout> First;
		for (int32 Tab = 0; Tab < TabCount; ++Tab)
		{
			TSharedPtr<SCenizaList> List;
			FGeometry ListAt;
			const TArray<FLabelLayout> Labels = LayOut(Screen, Size, List, ListAt);
			const FString Where = FString::Printf(TEXT("%.0fx%.0f, tab %d"), Size.X, Size.Y, Tab);
			// The four tabs and the way out: what stays put whichever tab is open.
			TArray<FLabelLayout> Fixed =
				Labels.FilterByPredicate([&Back](const FLabelLayout& Label) { return Label.bTab || Label.Text == Back; });
			Test.TestEqual(Where + TEXT(": fixed labels"), Fixed.Num(), TabCount + 1);
			for (int32 Index = 0; Index < Fixed.Num(); ++Index)
			{
				const FLabelLayout& Label = Fixed[Index];
				const FString What = Where + TEXT(": ") + Label.Text;
				// A tab's name never wraps: all of it must fit; a row's words may go to a second line.
				const float Needed = Label.bTab ? Label.Wanted : Label.LongestWord;
				Test.TestTrue(What + TEXT(" is whole"), Label.Given + 0.5f >= Needed && Needed > 0.0f);
				Test.TestTrue(What + TEXT(" stays inside its box"),
					Needed <= Label.BoxSize.X + 0.5f && Label.BoxPosition.X + Label.BoxSize.X <= Size.X + 0.5f);
				Test.TestTrue(What + TEXT(" is drawn at its size"), FMath::IsNearlyEqual(Label.Scale, 1.0f, 0.01f));
				if (First.IsValidIndex(Index))
				{
					Test.TestTrue(What + TEXT(" does not move with the tab"),
						Label.BoxPosition.Equals(First[Index].BoxPosition, 0.5f) && Label.BoxSize.Equals(First[Index].BoxSize, 0.5f));
				}
			}
			if (bRows)
			{
				for (const FLabelLayout& Label : Labels)
				{
					Test.TestTrue(Where + TEXT(": no word of '") + Label.Text + TEXT("' is cut"), Label.Given + 0.5f >= Label.LongestWord);
				}
			}
			if (Tab == 0)
			{
				First = Fixed;
			}
			Screen->Handle(Ceniza::EUiCommand::TabNext);
		}
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSettingsScreenScrollBarTest, "CenizaYLuz.UI.SettingsScreen.ScrollBarShowsWhenTheListDoesNotFit", ScreenTestFlags)
bool FSettingsScreenScrollBarTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Slate is up (widgets can be measured)"), FSlateApplication::IsInitialized()))
	{
		return false;
	}
	const TSharedRef<SCenizaSettingsPage> Screen = MakeScreen(nullptr, Ceniza::ETextSize::ExtraLarge);
	// The graphics list at the canvas of 720p with extra large text, and on one with room to spare.
	TSharedPtr<SCenizaList> List;
	FGeometry ListAt;
	LayOut(Screen, FVector2f(1280.0f, 620.0f), List, ListAt);
	if (!TestTrue(TEXT("There is a list"), List.IsValid()))
	{
		return false;
	}
	TestTrue(TEXT("Its bar shows while the rows do not fit"), List->NeedsScrollBar());

	// A click on the bar is used by the list and asks for no focus: the keyboard and the gamepad stay where they were.
	const FVector2D OnBar(ListAt.LocalToAbsolute(FVector2D(ListAt.GetLocalSize().X - 2.0, 8.0)));
	const FPointerEvent Click(0, OnBar, OnBar, TSet<FKey>({EKeys::LeftMouseButton}), EKeys::LeftMouseButton, 0.0f, FModifierKeysState());
	const FReply Reply = List->OnMouseButtonDown(ListAt, Click);
	TestTrue(TEXT("The bar takes the click"), Reply.IsEventHandled());
	TestTrue(TEXT("The click does not move the focus"), !Reply.GetUserFocusRecepient().IsValid());

	LayOut(Screen, FVector2f(1920.0f, 2400.0f), List, ListAt);
	TestFalse(TEXT("Not needed when everything fits"), List->NeedsScrollBar());

	// The thumb is Crema on a track of Tinta, on a panel.
	TestTrue(TEXT("The thumb is seen on its track"), Ceniza::ContrastRatio(CenizaUi::Color::Cream(), CenizaUi::Color::Ink()) >= 3.0);
	TestTrue(TEXT("And on the panel around it"), Ceniza::ContrastRatio(CenizaUi::Color::Cream(), CenizaUi::Color::Panel(1.0f)) >= 3.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FListRevealTest, "CenizaYLuz.UI.SettingsScreen.TheFocusedRowStaysInViewWhenTheRowsAboveGrow", ScreenTestFlags)
bool FListRevealTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Slate is up (widgets can be measured)"), FSlateApplication::IsInitialized()))
	{
		return false;
	}
	// As when the screen is built again for another text size: the focus comes back in the frame the list is made, and the rows
	// above it only take their wrapped height in the next one. The block above stands for them.
	FCenizaKit Kit;
	Kit.Device = MakeShared<FCenizaUiDevice>();
	const TSharedRef<SCenizaList> Built = SNew(SCenizaList);
	const TSharedRef<float> Above = MakeShared<float>(0.0f);
	Built->Add(SNew(SBox).HeightOverride_Lambda([Above]() { return FOptionalSize(*Above); }));
	const TSharedRef<SCenizaRowButton> Focused = SNew(SCenizaRowButton, Kit).Label(FText::FromString(TEXT("Ajuste")));
	Built->AddItem(Focused);
	Focused->OnFocusReceived(FGeometry(), FFocusEvent());

	const TSharedRef<SWidget> Frame = SNew(SBox)[Built];
	const FGeometry Root = FGeometry::MakeRoot(FVector2f(600.0f, 420.0f), FSlateLayoutTransform());
	TSharedPtr<SCenizaList> List;
	FGeometry ListAt;
	Frame->SlatePrepass(1.0f);
	TickTree(Frame, Root, List, ListAt);
	*Above = 900.0f;
	LayOut(Frame, FVector2f(600.0f, 420.0f), List, ListAt);

	FGeometry RowAt;
	if (!TestTrue(TEXT("The focused row is arranged"), FindArranged(Built, ListAt, Focused, RowAt)))
	{
		return false;
	}
	const float Top = static_cast<float>(ListAt.AbsoluteToLocal(RowAt.GetAbsolutePosition()).Y);
	const float Bottom = Top + static_cast<float>(RowAt.GetLocalSize().Y);
	TestTrue(TEXT("The row no longer fits without scrolling"), List.IsValid() && List->NeedsScrollBar());
	TestTrue(TEXT("Its top is in view"), Top >= -0.5f);
	TestTrue(TEXT("Its bottom is in view"), Bottom <= static_cast<float>(ListAt.GetLocalSize().Y) + 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSettingsScreenLabelsTest, "CenizaYLuz.UI.SettingsScreen.LabelsAreNeverCut", ScreenTestFlags)
bool FSettingsScreenLabelsTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Slate is up (widgets can be measured)"), FSlateApplication::IsInitialized()))
	{
		return false;
	}

	// The game's own texts, and then no texts at all: every label is its own key, longer than any real one.
	UGameInstance* const Instance = NewObject<UGameInstance>(GEngine);
	UCenizaTextSubsystem* const Texts = NewObject<UCenizaTextSubsystem>(Instance);
	FSubsystemCollection<UGameInstanceSubsystem> Collection;
	Texts->Initialize(Collection);
	TestTrue(TEXT("The text table loads"), Texts->Has(TEXT("Settings.Tab.Accessibility")));

	// Design sizes: 1080p, 1440p and 4K at any text size (all the same canvas), 720 lines, and a narrow 5:4 window.
	const FVector2f Sizes[] = {FVector2f(1920.0f, 1080.0f), FVector2f(1280.0f, 720.0f), FVector2f(900.0f, 720.0f)};
	const Ceniza::ETextSize TextSizes[] = {Ceniza::ETextSize::Normal, Ceniza::ETextSize::ExtraLarge};
	for (UCenizaTextSubsystem* const Table : {Texts, static_cast<UCenizaTextSubsystem*>(nullptr)})
	{
		const FString Back = Table ? Table->GetString(TEXT("Settings.Back")) : FString(TEXT("Settings.Back"));
		for (const Ceniza::ETextSize TextSize : TextSizes)
		{
			// Without texts the keys are one long word each: only at the normal size is there room for them.
			if (!Table && TextSize != Ceniza::ETextSize::Normal)
			{
				continue;
			}
			const TSharedRef<SCenizaSettingsPage> Screen = MakeScreen(Table, TextSize);
			for (const FVector2f& Size : Sizes)
			{
				CheckTabs(*this, Screen, Size, Back, Table != nullptr && Size.X >= 1280.0f);
			}
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
