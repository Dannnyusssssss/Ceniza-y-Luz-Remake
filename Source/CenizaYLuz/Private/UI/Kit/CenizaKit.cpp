#include "CenizaKit.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Widgets/Text/STextBlock.h"

namespace CenizaKit
{
	TSharedRef<STextBlock> Text(
		const FCenizaKit& Kit, CenizaUi::ETextStyle Style, const FText& Content, const FLinearColor& Color, bool bShadow)
	{
		using namespace CenizaUi;
		return SNew(STextBlock)
			.Text(Content)
			.Font(TextFont(Style, Kit.TextSize))
			.ColorAndOpacity(Color)
			.ShadowOffset(FVector2D(0.0, bShadow ? Metric::TextShadowOffset : 0.0))
			.ShadowColorAndOpacity(bShadow ? Color::Ink(Metric::TextShadowOpacity) : Color::Ink(0.0f))
			.AutoWrapText(true)
			.WrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
	}

	TSharedRef<STextBlock> Paragraph(const FCenizaKit& Kit, CenizaUi::ETextStyle Style, const FText& Content, const FLinearColor& Color)
	{
		TSharedRef<STextBlock> Block = Text(Kit, Style, Content, Color);
		if (FSlateApplication::IsInitialized())
		{
			const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			const float Natural = Measure->GetMaxCharacterHeight(CenizaUi::TextFont(Style, Kit.TextSize), 1.0f);
			if (Natural > 0.0f)
			{
				Block->SetLineHeightPercentage(CenizaUi::TextPx(Style, Kit.TextSize) * CenizaUi::Metric::LineHeight / Natural);
			}
		}
		return Block;
	}

	float MeasureWidth(const FCenizaKit& Kit, CenizaUi::ETextStyle Style, const FText& Content)
	{
		if (!FSlateApplication::IsInitialized())
		{
			return 0.0f;
		}
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		return static_cast<float>(Measure->Measure(Content, CenizaUi::TextFont(Style, Kit.TextSize)).X);
	}
} // namespace CenizaKit
