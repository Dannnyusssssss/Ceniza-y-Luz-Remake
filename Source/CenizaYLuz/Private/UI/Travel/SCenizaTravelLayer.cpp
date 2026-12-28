#include "SCenizaTravelLayer.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaTextSubsystem.h"

#include "../Kit/CenizaUiArt.h"
#include "../Kit/SCenizaActionIcon.h"
#include "SCenizaZoneThread.h"

using namespace CenizaUi;

namespace
{
	/** Widest a zone's name gets before wrapping, and the thread between the two. */
	constexpr float NameWrap = 620.0f;
	constexpr float WayThread = 320.0f;
	constexpr float ArrivalThread = 420.0f;
	constexpr float ObjectiveWrap = 900.0f;

	/** The thread of the journey: a faint line that the accent crosses once; the spark in its middle lights as it passes. */
	class SCenizaJourneyThread : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SCenizaJourneyThread) : _Progress(1.0f), _Width(WayThread) {}
		SLATE_ATTRIBUTE(float, Progress)
		SLATE_ARGUMENT(FLinearColor, Accent)
		SLATE_ARGUMENT(float, Width)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Progress = InArgs._Progress;
			Accent = InArgs._Accent;
			Width = InArgs._Width;
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Width, Metric::MarkSize); }

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			const FVector2f Size(AllottedGeometry.GetLocalSize());
			const float Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
			const float Share = FMath::Clamp(Progress.Get(), 0.0f, 1.0f);
			const float Middle = Size.Y * 0.5f;
			FLinearColor Track = Color::Line(0.45f * Opacity);
			CenizaUiArt::PaintSolid(
				OutDrawElements, LayerId, AllottedGeometry, FVector2f(0.0f, Middle - 1.0f), FVector2f(Size.X, 2.0f), Track);
			FLinearColor Trace = Accent;
			Trace.A *= Opacity;
			CenizaUiArt::PaintSolid(
				OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f(0.0f, Middle - 1.5f), FVector2f(Size.X * Share, 3.0f), Trace);
			const FVector2f Mark(Metric::MarkSize, Metric::MarkSize);
			CenizaUiArt::Paint(OutDrawElements, LayerId + 2, AllottedGeometry, (Size - Mark) * 0.5f, Mark,
				Share >= 0.5f ? CenizaUiArt::EArt::Spark : CenizaUiArt::EArt::SparkHollow, Trace);
			return LayerId + 2;
		}

	private:
		TAttribute<float> Progress;
		FLinearColor Accent = FLinearColor::White;
		float Width = WayThread;
	};

	TSharedRef<STextBlock> Words(
		const FCenizaKit& Kit, ETextStyle Style, const FText& Content, const FLinearColor& Tone, float Wrap, ETextJustify::Type Justify)
	{
		return SNew(STextBlock)
			.Text(Content)
			.Font(TextFont(Style, Kit.TextSize))
			.ColorAndOpacity(Tone)
			.Justification(Justify)
			.WrapTextAt(Wrap);
	}

	FText TextOf(const FCenizaKit& Kit, const TCHAR* Key)
	{
		const UCenizaTextSubsystem* Texts = Kit.Texts.Get();
		return Texts ? Texts->Get(Key) : FText::GetEmpty();
	}
} // namespace

void SCenizaTravelLayer::Construct(const FArguments& InArgs, const FCenizaKit& Kit, const FCenizaTravelCardText& Card)
{
	Cover = InArgs._Cover;
	CardAlpha = InArgs._CardAlpha;
	Thread = InArgs._Thread;
	CanSkip = InArgs._CanSkip;
	Failed = InArgs._Failed;
	SetVisibility(EVisibility::HitTestInvisible);

	const auto Shown = [this](bool bWithFailure)
	{ return Failed.Get() == bWithFailure ? EVisibility::HitTestInvisible : EVisibility::Collapsed; };

	const TSharedRef<SWidget> Way = MakeWay(Kit, Card);
	Way->SetVisibility(TAttribute<EVisibility>::CreateLambda([Shown]() { return Shown(false); }));
	SAssignNew(Failure, STextBlock)
		.Font(TextFont(ETextStyle::Body, Kit.TextSize))
		.ColorAndOpacity(Color::Cream())
		.Justification(ETextJustify::Center)
		.WrapTextAt(ObjectiveWrap)
		.Visibility_Lambda([Shown]() { return Shown(true); });

	ChildSlot[SNew(SOverlay) +
			  SOverlay::Slot()[SNew(SImage).Image(Solid()).ColorAndOpacity_Lambda(
				  [this]() { return FSlateColor(Color::Ink(Cover.Get())); })] +
			  SOverlay::Slot()[SNew(SBorder)
					  .BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
					  .Padding(0.0f)
					  .ColorAndOpacity_Lambda([this]() { return FLinearColor(1.0f, 1.0f, 1.0f, CardAlpha.Get()); })
						  [SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Way] +
							  SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Failure.ToSharedRef()] +
							  SOverlay::Slot()
								  .VAlign(VAlign_Bottom)
								  .Padding(Metric::SafeSide, 0.0f, Metric::SafeSide, Metric::SafeTop)[MakeFooter(Kit)]]]];
}

TSharedRef<SWidget> SCenizaTravelLayer::MakeWay(const FCenizaKit& Kit, const FCenizaTravelCardText& Card)
{
	const FLinearColor Accent = CenizaTravelUi::LookOf(Card.Zone).Accent;
	const TAttribute<float> Progress = TAttribute<float>::CreateLambda([this]() { return Thread.Get(); });
	const TSharedRef<SVerticalBox> Way = SNew(SVerticalBox);

	if (!Card.Origin.IsEmpty())
	{
		Way->AddSlot().AutoHeight().HAlign(
			HAlign_Center)[SNew(SHorizontalBox) +
						   SHorizontalBox::Slot().AutoWidth().VAlign(
							   VAlign_Center)[Words(Kit, ETextStyle::Title, Card.Origin, Color::Mist(), NameWrap, ETextJustify::Right)] +
						   SHorizontalBox::Slot()
							   .AutoWidth()
							   .VAlign(VAlign_Center)
							   .Padding(Metric::PanelPadding, 0.0f)[SNew(SCenizaJourneyThread).Accent(Accent).Progress(Progress)] +
						   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(
							   Kit, ETextStyle::Title, Card.Destination, Color::Cream(), NameWrap, ETextJustify::Left)]];
	}
	else
	{
		if (!Card.Destination.IsEmpty())
		{
			Way->AddSlot().AutoHeight().HAlign(
				HAlign_Center)[Words(Kit, ETextStyle::Title, Card.Destination, Color::Cream(), ObjectiveWrap, ETextJustify::Center)];
		}
		Way->AddSlot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, Metric::Gap)[SNew(SCenizaJourneyThread).Accent(Accent).Progress(Progress).Width(ArrivalThread)];
	}
	if (!Card.Objective.IsEmpty())
	{
		Way->AddSlot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(0.0f, Metric::PanelPadding, 0.0f,
				0.0f)[Words(Kit, ETextStyle::Body, Card.Objective, Color::Cream(), ObjectiveWrap, ETextJustify::Center)];
	}
	return Way;
}

TSharedRef<SWidget> SCenizaTravelLayer::MakeFooter(const FCenizaKit& Kit)
{
	// Both keep their place from the start: nothing moves when the way can be skipped.
	return SNew(SHorizontalBox) +
		   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(
			   Kit, ETextStyle::Label, TextOf(Kit, TEXT("Travel.Preparing")), Color::Mist(), ObjectiveWrap, ETextJustify::Left)] +
		   SHorizontalBox::Slot().FillWidth(1.0f) +
		   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			   [SNew(SHorizontalBox)
					   .Visibility_Lambda([this]() { return CanSkip.Get() ? EVisibility::HitTestInvisible : EVisibility::Hidden; }) +
				   SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SCenizaActionIcon, Kit).Prompt(ECenizaPrompt::Confirm)] +
				   SHorizontalBox::Slot()
					   .AutoWidth()
					   .VAlign(VAlign_Center)
					   .Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[Words(
						   Kit, ETextStyle::Label, TextOf(Kit, TEXT("Dialogue.Next")), Color::Cream(), NameWrap, ETextJustify::Left)]];
}

void SCenizaTravelLayer::SetFailureMessage(const FText& Message)
{
	if (Failure.IsValid())
	{
		Failure->SetText(Message);
	}
}
