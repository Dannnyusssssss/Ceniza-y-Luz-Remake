#include "SCenizaTwinItem.h"

#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "../Kit/CenizaUiArt.h"
#include "../Kit/SCenizaVeil.h"

using namespace CenizaUi;

namespace
{
	/** The veil behind the words fades over these, to each side, upwards and downwards. */
	constexpr float WordsFadeSide = 120.0f;
	constexpr float WordsFadeTop = 40.0f;
	constexpr float WordsFadeBottom = 64.0f;
	/** A little lighter than a veil over text set in a column: it lies on the ground, around the feet. */
	constexpr float WordsVeilOpacity = 0.72f;
	/** How wide the twin is, for the pointer: the sword sticks out of the body. */
	constexpr float ModelWidth = 360.0f;
	/** A press that moves further than this is a drag, not a click. */
	constexpr float DragThreshold = 6.0f;
	constexpr float PlatePaddingX = 32.0f;
	constexpr float PlatePaddingY = 6.0f;

	/** The name, on the light plate with the spark while its item has the focus. */
	class SNamePlate : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SNamePlate) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ATTRIBUTE(bool, Lit)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Lit = InArgs._Lit;
			// The mark's room is kept on both sides, so the name stays centred under its twin.
			ChildSlot.Padding(FMargin(Metric::MarkGutter + PlatePaddingX, PlatePaddingY, Metric::MarkGutter + PlatePaddingX,
				PlatePaddingY))[InArgs._Content.Widget];
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			if (Lit.Get(false))
			{
				const FVector2f Size(AllottedGeometry.GetLocalSize());
				const float Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
				const FVector2f PlateAt(Metric::MarkGutter, 0.0f);
				const FVector2f PlateSize(Size.X - 2.0f * Metric::MarkGutter, Size.Y);
				CenizaUiArt::Paint(
					OutDrawElements, LayerId, AllottedGeometry, PlateAt, PlateSize, CenizaUiArt::EArt::PlateFill, Color::Light(Opacity));
				CenizaUiArt::Paint(
					OutDrawElements, LayerId + 1, AllottedGeometry, PlateAt, PlateSize, CenizaUiArt::EArt::PlateLine, Color::Ink(Opacity));
				CenizaUiArt::Paint(OutDrawElements, LayerId + 1, AllottedGeometry,
					FVector2f((Metric::MarkGutter - Metric::MarkSize) * 0.5f, (Size.Y - Metric::MarkSize) * 0.5f),
					FVector2f(Metric::MarkSize, Metric::MarkSize), CenizaUiArt::EArt::Spark, Color::Light(Opacity));
			}
			return SCompoundWidget::OnPaint(
				Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
		}

	private:
		TAttribute<bool> Lit;
	};
} // namespace

float SCenizaTwinItem::GetWordsInset()
{
	return WordsFadeTop + Metric::VeilPadding;
}

float SCenizaTwinItem::GetWordsOutset()
{
	return WordsFadeBottom + Metric::VeilPadding;
}

float SCenizaTwinItem::GetWordsMargin()
{
	return 2.0f * (WordsFadeSide + Metric::VeilPadding);
}

void SCenizaTwinItem::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	Kit = InKit;
	OnPressed = InArgs._OnPressed;
	OnDragged = InArgs._OnDragged;
	Current = InArgs._Current;

	const TAttribute<bool> Lit = TAttribute<bool>::CreateLambda([this]() { return IsCurrent(); });
	const TAttribute<EVisibility> WithFocus =
		TAttribute<EVisibility>::CreateLambda([this]() { return IsCurrent() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; });
	const float TextWidth = InArgs._Width - GetWordsMargin();

	const TSharedRef<STextBlock> Name = CenizaKit::Text(Kit, ETextStyle::Character, InArgs._Name, Color::Cream());
	Name->SetAutoWrapText(false);
	Name->SetColorAndOpacity(
		TAttribute<FSlateColor>::CreateLambda([this]() { return FSlateColor(IsCurrent() ? Color::Ink() : Color::Cream()); }));
	Name->SetShadowOffset(FVector2D(0.0, Metric::TextShadowOffset));
	// The shadow only makes sense over the scene, not on the light plate of the focus.
	Name->SetShadowColorAndOpacity(
		TAttribute<FLinearColor>::CreateLambda([this]() { return IsCurrent() ? Clear : Color::Ink(Metric::TextShadowOpacity); }));

	const auto Line = [this, TextWidth, &WithFocus](ETextStyle Style, const FText& Content, const FLinearColor& Tint)
	{
		const TSharedRef<STextBlock> Block = CenizaKit::Text(Kit, Style, Content, Tint, true);
		Block->SetAutoWrapText(false);
		Block->SetWrapTextAt(TextWidth);
		Block->SetJustification(ETextJustify::Center);
		Block->SetVisibility(WithFocus);
		return Block;
	};
	const TSharedRef<STextBlock> Epithet = Line(ETextStyle::Label, InArgs._Epithet, Color::Light());
	const TSharedRef<STextBlock> Tagline = Line(ETextStyle::Body, InArgs._Tagline, Color::Cream());
	Written = {Name, Epithet, Tagline};

	const TSharedRef<SWidget> Built =
		SNew(SCenizaVeil)
			.Fade(FMargin(WordsFadeSide, WordsFadeTop, WordsFadeSide, WordsFadeBottom))
			.Opacity(WordsVeilOpacity)
				[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SNamePlate).Lit(Lit)[Name]] +
					SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, Metric::SmallGap * 0.5f, 0.0f, 0.0f)[Epithet] +
					SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Tagline]];
	Words = Built;

	// Only the twin and its words answer to the pointer, not the whole room of the item.
	SetVisibility(EVisibility::SelfHitTestInvisible);
	const TSharedRef<SBox> Model = SNew(SBox).WidthOverride(ModelWidth)[SNew(SImage).Image(FStyleDefaults::GetNoBrush())];
	Model->SetHeightOverride(InArgs._ModelHeight.IsBound() ? TAttribute<FOptionalSize>::CreateLambda([Height = InArgs._ModelHeight]()
																 { return FOptionalSize(FMath::Max(0.0f, Height.Get())); })
														   : TAttribute<FOptionalSize>(FOptionalSize(InArgs._ModelHeight.Get())));

	ChildSlot[SNew(SBox).WidthOverride(InArgs._Width)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Model] +
													  SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Built]]];
}

bool SCenizaTwinItem::IsCurrent() const
{
	return Current.IsSet() ? Current.Get() : HasKeyboardFocus();
}

float SCenizaTwinItem::GetWordsHeight() const
{
	return Words.IsValid() ? static_cast<float>(Words->GetDesiredSize().Y) : 0.0f;
}

void SCenizaTwinItem::Activate()
{
	const FSimpleDelegate Action = OnPressed;
	Action.ExecuteIfBound();
}

FReply SCenizaTwinItem::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	PressedAt = DraggedFrom = static_cast<float>(MouseEvent.GetScreenSpacePosition().X);
	bDragged = false;
	return SCenizaFocusable::OnMouseButtonDown(MyGeometry, MouseEvent);
}

FReply SCenizaTwinItem::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (HasMouseCapture())
	{
		const float At = static_cast<float>(MouseEvent.GetScreenSpacePosition().X);
		const float Scale = FMath::Max(MyGeometry.GetAccumulatedLayoutTransform().GetScale(), UE_KINDA_SMALL_NUMBER);
		bDragged |= FMath::Abs(At - PressedAt) > DragThreshold * Scale;
		if (bDragged)
		{
			OnDragged.ExecuteIfBound((At - DraggedFrom) / Scale);
			DraggedFrom = At;
		}
	}
	return SCenizaFocusable::OnMouseMove(MyGeometry, MouseEvent);
}

void SCenizaTwinItem::Click(const FPointerEvent& MouseEvent)
{
	if (!bDragged)
	{
		Activate();
	}
}

#if !UE_BUILD_SHIPPING
void SCenizaTwinItem::DebugHideWords()
{
	for (const TSharedPtr<SWidget>& Text : Written)
	{
		Text->SetRenderOpacity(0.0f);
	}
}
#endif
