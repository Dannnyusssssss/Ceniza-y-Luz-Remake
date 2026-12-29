#include "CenizaPanelParts.h"

#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaTextSubsystem.h"

#include "../Kit/SCenizaActionIcon.h"
#include "../Kit/SCenizaArt.h"
#include "../Kit/SCenizaPanel.h"
#include "../Kit/SCenizaVeil.h"

using namespace CenizaUi;

namespace
{
	/** The line under the open tab. */
	constexpr float TabLine = 4.0f;
	/** Seconds the balance takes to reach its new value. */
	constexpr double CountSeconds = 0.3;

	/** One tab: its name, and the line under it while it is the open one. */
	class SCenizaTab : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SCenizaTab) : _Open(false) {}
		SLATE_ARGUMENT(FText, Label)
		SLATE_ARGUMENT(bool, Open)
		SLATE_EVENT(FSimpleDelegate, OnPressed)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs, const FCenizaKit& Kit)
		{
			bOpen = InArgs._Open;
			OnPressed = InArgs._OnPressed;
			ChildSlot.Padding(Metric::Gap,
				Metric::SmallGap)[CenizaPanelParts::Line(Kit, ETextStyle::Button, InArgs._Label, bOpen ? Color::Light() : Color::Mist())];
			SetCursor(EMouseCursor::Hand);
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			if (bOpen)
			{
				const FVector2f Size(AllottedGeometry.GetLocalSize());
				FLinearColor Tint = Color::Light();
				Tint.A *= InWidgetStyle.GetColorAndOpacityTint().A;
				CenizaUiArt::PaintSolid(
					OutDrawElements, LayerId, AllottedGeometry, FVector2f(0.0f, Size.Y - TabLine), FVector2f(Size.X, TabLine), Tint);
			}
			return SCompoundWidget::OnPaint(
				Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
		}

		virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
			{
				return FReply::Handled();
			}
			// The tab is built again by what it opens: keep the delegate alive until it returns.
			const FSimpleDelegate Action = OnPressed;
			Action.ExecuteIfBound();
			return FReply::Handled();
		}

	private:
		FSimpleDelegate OnPressed;
		bool bOpen = false;
	};
} // namespace

namespace CenizaPanelParts
{
	TSharedRef<STextBlock> Line(const FCenizaKit& Kit, ETextStyle Style, const FText& Content, const FLinearColor& Color)
	{
		const TSharedRef<STextBlock> Block = CenizaKit::Text(Kit, Style, Content, Color);
		Block->SetAutoWrapText(false);
		return Block;
	}

	TSharedRef<SWidget> ConfirmHint(const FCenizaKit& Kit, const FText& Label)
	{
		return SNew(SHorizontalBox) +
			   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SCenizaActionIcon, Kit).Prompt(ECenizaPrompt::Confirm)] +
			   SHorizontalBox::Slot()
				   .AutoWidth()
				   .VAlign(VAlign_Center)
				   .Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[Line(Kit, ETextStyle::Label, Label, Color::Cream())];
	}

	FText HintText(const FCenizaKit& Kit, Ceniza::EConfirmHint Hint)
	{
		const UCenizaTextSubsystem* Texts = Kit.Texts.Get();
		const TCHAR* Key = nullptr;
		switch (Hint)
		{
			case Ceniza::EConfirmHint::Confirm:
				Key = TEXT("ActionBar.Confirm");
				break;
			case Ceniza::EConfirmHint::Buy:
				Key = TEXT("Shop.Buy");
				break;
			case Ceniza::EConfirmHint::Sell:
				Key = TEXT("Shop.Sell");
				break;
			case Ceniza::EConfirmHint::Drink:
				Key = TEXT("Inventory.Use");
				break;
			case Ceniza::EConfirmHint::Equip:
				Key = TEXT("Inventory.Equip");
				break;
			case Ceniza::EConfirmHint::Unequip:
				Key = TEXT("Inventory.Unequip");
				break;
			case Ceniza::EConfirmHint::Replace:
				Key = TEXT("Inventory.Replace");
				break;
			case Ceniza::EConfirmHint::None:
				break;
		}
		return Key && Texts ? Texts->Get(FName(Key)) : FText::GetEmpty();
	}

	TSharedRef<SWidget> Warning(const FCenizaKit& Kit, ETextStyle Style, const FText& Content, const FLinearColor& Color)
	{
		const float Side = TextPx(Style, Kit.TextSize);
		return SNew(SHorizontalBox) +
			   SHorizontalBox::Slot().AutoWidth().VAlign(
				   VAlign_Center)[SNew(SCenizaArt).Art(CenizaUiArt::EArt::Warning).Side(Side).Tint(Color)] +
			   SHorizontalBox::Slot()
				   .AutoWidth()
				   .VAlign(VAlign_Center)
				   .Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[Line(Kit, Style, Content, Color)];
	}

	CenizaUiArt::EArt TalismanArt(FName Item)
	{
		using CenizaUiArt::EArt;
		// The identifiers of Data/Items.csv; one without a drawing of its own gets the Ember one.
		static const TPair<FName, EArt> Drawings[] = {{TEXT("SparkAmulet"), EArt::SparkAmulet}, {TEXT("FirmStone"), EArt::FirmStone},
			{TEXT("SeekerPendant"), EArt::SeekerPendant}, {TEXT("EchoSeal"), EArt::EchoSeal}, {TEXT("BreakShard"), EArt::BreakShard}};
		for (const TPair<FName, EArt>& Drawing : Drawings)
		{
			if (Drawing.Key == Item)
			{
				return Drawing.Value;
			}
		}
		return EArt::Talisman;
	}

	CenizaUiArt::EArt ItemArt(Ceniza::EItemType Type, FName Item, int32 TempleLevel)
	{
		using CenizaUiArt::EArt;
		static const FName SealLight(TEXT("SealLight"));
		switch (Type)
		{
			case Ceniza::EItemType::Potion:
				return EArt::Potion;
			case Ceniza::EItemType::Temple:
			{
				const int32 Last = static_cast<int32>(EArt::Temple5) - static_cast<int32>(EArt::Temple);
				return static_cast<EArt>(static_cast<int32>(EArt::Temple) + FMath::Clamp(TempleLevel - 1, 0, Last));
			}
			case Ceniza::EItemType::HeartFragment:
				return EArt::Fragment;
			case Ceniza::EItemType::Key:
				return Item == SealLight ? EArt::SealLight : EArt::KeyClaro;
			case Ceniza::EItemType::Special:
				return TalismanArt(Item);
			default:
				return EArt::Sparks;
		}
	}

	TSharedRef<SWidget> Frame(const TSharedRef<SWidget>& Header, const TSharedRef<SWidget>& List, const TSharedRef<SWidget>& Detail,
		const TSharedRef<SWidget>& ActionBar)
	{
		constexpr float Width = ListWidth + Metric::Gap + DetailWidth;
		const TSharedRef<SHorizontalBox> Body = SNew(SHorizontalBox);
		Body->AddSlot().AutoWidth()[SNew(SBox).WidthOverride(ListWidth)[SNew(SCenizaPanel)[List]]];
		// With nothing to describe there is no empty panel, and the list stands in the middle.
		if (Detail != SNullWidget::NullWidget)
		{
			Body->AddSlot()
				.AutoWidth()
				.VAlign(VAlign_Top)
				.Padding(Metric::Gap, 0.0f, 0.0f, 0.0f)[SNew(SBox).WidthOverride(DetailWidth)[SNew(SCenizaPanel)[Detail]]];
		}
		// Its box goes with the bar, which hides while a question is on top.
		const TSharedRef<SWidget> Bar = SNew(SCenizaPanel).Padding(FMargin(Metric::Gap, Metric::SmallGap))[ActionBar];
		const TWeakPtr<SWidget> Weak = ActionBar;
		Bar->SetVisibility(TAttribute<EVisibility>::CreateLambda(
			[Weak]()
			{
				const TSharedPtr<SWidget> Pinned = Weak.Pin();
				const bool bGone = Pinned.IsValid() && Pinned->GetVisibility() == EVisibility::Hidden;
				return bGone ? EVisibility::Hidden : EVisibility::SelfHitTestInvisible;
			}));
		// A veil with no fades dims the whole scene.
		return SNew(SOverlay) + SOverlay::Slot()[SNew(SCenizaVeil).Opacity(SceneDim)] +
			   SOverlay::Slot()
				   .Padding(Metric::SafeSide, Metric::SafeTop)
				   .HAlign(HAlign_Center)[SNew(SBox).WidthOverride(
					   Width)[SNew(SVerticalBox) +
							  SVerticalBox::Slot()
								  .AutoHeight()[SNew(SCenizaPanel).Padding(FMargin(Metric::PanelPadding, Metric::SmallGap))[Header]] +
							  SVerticalBox::Slot()
								  .FillHeight(1.0f)
								  .HAlign(HAlign_Center)
								  .Padding(0.0f, Metric::Gap, 0.0f, Metric::SmallGap)[Body] +
							  SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[Bar]]];
	}
} // namespace CenizaPanelParts

void SCenizaTabStrip::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	const TSharedRef<SHorizontalBox> Box = SNew(SHorizontalBox);
	const TSharedRef<SWrapBox> Wrapped = SNew(SWrapBox).UseAllottedSize(true);
	const FOnTab OnChosen = InArgs._OnChosen;
	for (int32 Index = 0; Index < InArgs._Tabs.Num(); ++Index)
	{
		const TSharedRef<SCenizaTab> Tab =
			SNew(SCenizaTab, InKit)
				.Label(InArgs._Tabs[Index])
				.Open(Index == InArgs._Index)
				.OnPressed(FSimpleDelegate::CreateLambda([OnChosen, Index]() { OnChosen.ExecuteIfBound(Index); }));
		if (InArgs._Wrap)
		{
			Wrapped->AddSlot()[Tab];
		}
		else
		{
			Box->AddSlot().AutoWidth()[Tab];
		}
	}
	ChildSlot[InArgs._Wrap ? TSharedRef<SWidget>(Wrapped) : TSharedRef<SWidget>(Box)];
}

void SCenizaBalance::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	Kit = InKit;
	Value = InArgs._Value;
	From = InKit.bReduceMotion ? Value : InArgs._From;
	Shown = From;

	const TSharedRef<STextBlock> Number = CenizaPanelParts::Line(Kit, ETextStyle::Button, FText::GetEmpty(), Color::Cream());
	Number->SetText(TAttribute<FText>(this, &SCenizaBalance::GetNumber));
	const float Side = TextPx(ETextStyle::Button, Kit.TextSize) * Metric::RowTextFactor;
	ChildSlot[SNew(SHorizontalBox) +
			  SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SCenizaArt).Art(CenizaUiArt::EArt::Sparks).Side(Side)] +
			  SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[Number]];
	if (From != Value)
	{
		RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateSP(this, &SCenizaBalance::Count));
	}
}

FText SCenizaBalance::GetNumber() const
{
	const UCenizaTextSubsystem* Texts = Kit.Texts.Get();
	return Texts ? Texts->Number(Shown) : FText::GetEmpty();
}

EActiveTimerReturnType SCenizaBalance::Count(double CurrentTime, float DeltaTime)
{
	const double Now = FSlateApplication::Get().GetCurrentTime();
	if (StartedAt < 0.0)
	{
		StartedAt = Now;
	}
	const double Share = FMath::Clamp((Now - StartedAt) / CountSeconds, 0.0, 1.0);
	Shown = From + FMath::RoundToInt64(static_cast<double>(Value - From) * Share);
	return Share < 1.0 ? EActiveTimerReturnType::Continue : EActiveTimerReturnType::Stop;
}
