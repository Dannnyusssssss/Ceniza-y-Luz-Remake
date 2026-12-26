#include "CenizaContrast.h"
#include "CenizaTextSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/ArrangedChildren.h"
#include "Misc/AutomationTest.h"
#include "UI/CenizaUiStyle.h"
#include "UI/SCenizaButton.h"
#include "UI/SCenizaScrollBar.h"
#include "UI/SCenizaSettingsScreen.h"
#include "Widgets/Text/STextBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags ScreenTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** One single-line button label as laid out: where its button is and how its text came out. */
	struct FLabelLayout
	{
		FString Text;
		FVector2f ButtonPosition = FVector2f::ZeroVector;
		FVector2f ButtonSize = FVector2f::ZeroVector;
		float Wanted = 0.0f;
		float Given = 0.0f;
		/** 1: drawn at its size. Less: drawn smaller to fit. */
		float Scale = 1.0f;
	};

	/** Arranges the tree below Widget and collects the labels of its single-line buttons (those inside a scale box). */
	void CollectLabels(const TSharedRef<SWidget>& Widget, const FGeometry& Geometry, bool bScaled, TArray<FLabelLayout>& Out,
		const FVector2f ButtonPosition, const FVector2f ButtonSize)
	{
		FArrangedChildren Children(EVisibility::Visible);
		Widget->ArrangeChildren(Geometry, Children);
		for (int32 Index = 0; Index < Children.Num(); ++Index)
		{
			const FArrangedWidget& Child = Children[Index];
			const FName Type = Child.Widget->GetType();
			const bool bIsButton = Type == TEXT("SCenizaButton");
			const bool bInScaleBox = bScaled || Type == TEXT("SScaleBox");
			const FVector2f Position = bIsButton ? FVector2f(Child.Geometry.GetAbsolutePosition()) : ButtonPosition;
			const FVector2f Size = bIsButton ? FVector2f(Child.Geometry.GetAbsoluteSize()) : ButtonSize;
			if (bScaled && Type == TEXT("STextBlock"))
			{
				const TSharedRef<STextBlock> Text = StaticCastSharedRef<STextBlock>(Child.Widget);
				FLabelLayout Label;
				Label.Text = Text->GetText().ToString();
				Label.ButtonPosition = Position;
				Label.ButtonSize = Size;
				Label.Wanted = Text->GetDesiredSize().X;
				Label.Given = Child.Geometry.GetLocalSize().X;
				Label.Scale = Child.Geometry.GetAccumulatedLayoutTransform().GetScale();
				Out.Add(Label);
			}
			CollectLabels(Child.Widget, Child.Geometry, bInScaleBox, Out, Position, Size);
		}
	}

	TArray<FLabelLayout> LayOut(const TSharedRef<SWidget>& Screen, const FVector2f Size)
	{
		// Twice: a scale box learns its scale in one pass and uses it in the next.
		TArray<FLabelLayout> Labels;
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			Labels.Reset();
			Screen->MarkPrepassAsDirty();
			Screen->SlatePrepass(1.0f);
			CollectLabels(
				Screen, FGeometry::MakeRoot(Size, FSlateLayoutTransform()), false, Labels, FVector2f::ZeroVector, FVector2f::ZeroVector);
		}
		return Labels;
	}

	/** Every tab of the screen at one design size. bFullSize: the labels must also be drawn without shrinking. */
	void CheckTabs(FAutomationTestBase& Test, const TSharedRef<SCenizaSettingsScreen>& Screen, const FVector2f Size, bool bFullSize)
	{
		TArray<FLabelLayout> First;
		for (int32 Tab = 0; Tab < static_cast<int32>(SCenizaSettingsScreen::ETab::Count); ++Tab)
		{
			const TArray<FLabelLayout> Labels = LayOut(Screen, Size);
			const FString Where = FString::Printf(TEXT("%.0fx%.0f, tab %d"), Size.X, Size.Y, Tab);
			// Four tabs and four footer buttons.
			Test.TestEqual(Where + TEXT(": single-line labels"), Labels.Num(), 8);
			for (int32 Index = 0; Index < Labels.Num(); ++Index)
			{
				const FLabelLayout& Label = Labels[Index];
				const FString What = Where + TEXT(": ") + Label.Text;
				Test.TestTrue(What + TEXT(" is whole"), Label.Given + 0.5f >= Label.Wanted && Label.Wanted > 0.0f);
				Test.TestTrue(What + TEXT(" stays inside its button"), Label.Wanted * Label.Scale <= Label.ButtonSize.X + 0.5f &&
																		   Label.ButtonPosition.X + Label.ButtonSize.X <= Size.X + 0.5f);
				if (bFullSize)
				{
					Test.TestTrue(What + TEXT(" is drawn at its size"), FMath::IsNearlyEqual(Label.Scale, 1.0f, 0.01f));
				}
				if (First.IsValidIndex(Index))
				{
					Test.TestTrue(
						What + TEXT(" does not move with the tab"), Label.ButtonPosition.Equals(First[Index].ButtonPosition, 0.5f) &&
																		Label.ButtonSize.Equals(First[Index].ButtonSize, 0.5f));
				}
			}
			if (Tab == 0)
			{
				First = Labels;
			}
			// Right shoulder: the next tab, as a gamepad does it.
			Screen->OnKeyDown(FGeometry(), FKeyEvent(EKeys::Gamepad_RightShoulder, FModifierKeysState(), 0, false, 0, 0));
		}
	}
	/** Ticks the tree as a frame would (a scroll box learns there what fits) and returns its scroll bar. */
	TSharedPtr<SCenizaScrollBar> TickTree(const TSharedRef<SWidget>& Widget, const FGeometry& Geometry)
	{
		TSharedPtr<SCenizaScrollBar> Found;
		Widget->Tick(Geometry, 0.0, 0.0f);
		FArrangedChildren Children(EVisibility::All);
		Widget->ArrangeChildren(Geometry, Children);
		for (int32 Index = 0; Index < Children.Num(); ++Index)
		{
			const FArrangedWidget& Child = Children[Index];
			const TSharedPtr<SCenizaScrollBar> Below = TickTree(Child.Widget, Child.Geometry);
			if (Child.Widget->GetType() == TEXT("SCenizaScrollBar"))
			{
				Found = StaticCastSharedRef<SCenizaScrollBar>(Child.Widget);
			}
			else if (Below.IsValid())
			{
				Found = Below;
			}
		}
		return Found;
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
	FCenizaUiContext Context;
	const TSharedRef<SCenizaSettingsScreen> Screen = SNew(SCenizaSettingsScreen, Context, FCenizaScreenActions(), false);
	// The graphics list at the canvas of 720p with extra large text, and on one with room to spare.
	TSharedPtr<SCenizaScrollBar> Bar;
	const auto Frame = [&Screen, &Bar](const FVector2f Size)
	{
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			LayOut(Screen, Size);
			Bar = TickTree(Screen, FGeometry::MakeRoot(Size, FSlateLayoutTransform()));
		}
	};
	Frame(FVector2f(1280.0f, 620.0f));
	if (!TestTrue(TEXT("The list has its bar"), Bar.IsValid()))
	{
		return false;
	}
	TestTrue(TEXT("Shown while the rows do not fit"), Bar->IsNeeded() && Bar->ShouldBeVisible() == EVisibility::Visible);

	// A click on it asks for no focus of its own: the keyboard and the gamepad stay where they were.
	const FPointerEvent Click(0, FVector2D::ZeroVector, FVector2D::ZeroVector, TSet<FKey>({EKeys::LeftMouseButton}), EKeys::LeftMouseButton,
		0.0f, FModifierKeysState());
	const FReply Reply = Bar->OnMouseButtonDown(Bar->GetCachedGeometry(), Click);
	TestTrue(TEXT("The click does not move the focus to the bar"), Reply.GetUserFocusRecepient() != Bar);

	Frame(FVector2f(1920.0f, 2400.0f));
	TestFalse(TEXT("Not needed when everything fits"), Bar->IsNeeded());

	TestTrue(TEXT("The thumb is seen on its track"),
		Ceniza::ContrastRatio(CenizaUi::ScrollThumbColor, CenizaUi::ScrollTrackColor) >= 3.0 &&
			Ceniza::ContrastRatio(CenizaUi::ScrollThumbHeldColor, CenizaUi::ScrollTrackColor) >= 3.0);
	TestTrue(TEXT("And on the panel around it"), Ceniza::ContrastRatio(CenizaUi::ScrollThumbColor, CenizaUi::PanelColor) >= 3.0);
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

	// Design sizes: 1080p, 1440p and 4K at normal text (all the same canvas), extra large text, and a narrow 5:4 window.
	const FVector2f Sizes[] = {FVector2f(1920.0f, 1080.0f), FVector2f(1280.0f, 720.0f), FVector2f(900.0f, 720.0f)};
	for (UCenizaTextSubsystem* const Table : {Texts, static_cast<UCenizaTextSubsystem*>(nullptr)})
	{
		FCenizaUiContext Context;
		Context.Texts = Table;
		FCenizaScreenActions Actions;
		Actions.ClearData = []() {};
		const TSharedRef<SCenizaSettingsScreen> Screen = SNew(SCenizaSettingsScreen, Context, Actions, false);
		for (const FVector2f& Size : Sizes)
		{
			CheckTabs(*this, Screen, Size, Table != nullptr && Size.X >= 1280.0f);
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
