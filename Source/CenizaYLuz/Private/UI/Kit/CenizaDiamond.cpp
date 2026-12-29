#include "CenizaDiamond.h"

#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"

#include "../CenizaUiStyle.h"

namespace
{
	/** How solid the inside of an outlined diamond is. */
	constexpr float HollowOpacity = 0.85f;
} // namespace

void FCenizaDiamondPainter::Paint(
	FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry, const FCenizaDiamond& Diamond) const
{
	const FVector2f Top = Diamond.Centre - FVector2f(0.0f, Diamond.Half.Y);
	const FVector2f Right = Diamond.Centre + FVector2f(Diamond.Half.X, 0.0f);
	const FVector2f Bottom = Diamond.Centre + FVector2f(0.0f, Diamond.Half.Y);
	const FVector2f Left = Diamond.Centre - FVector2f(Diamond.Half.X, 0.0f);

	const FLinearColor Inside =
		Diamond.bWhole ? CenizaUi::Color::Light(Diamond.Opacity) : CenizaUi::Color::Ink(Diamond.Opacity * HollowOpacity);
	const FColor Tone = CenizaUi::Color::Vertex(Inside);
	const FSlateRenderTransform Transform = Geometry.ToPaintGeometry().GetAccumulatedRenderTransform();
	Vertices.Reset();
	for (const FVector2f& Corner : {Top, Right, Bottom, Left})
	{
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Corner, FVector2f::ZeroVector, Tone));
	}
	Indexes.Reset();
	Indexes.Append({0, 1, 2, 0, 2, 3});
	const FSlateResourceHandle Plain = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*CenizaUi::Solid());
	FSlateDrawElement::MakeCustomVerts(Elements, Layer, Plain, Vertices, Indexes, nullptr, 0, 0);

	// The edges, closed and one side further so the top corner joins like the others.
	Points.Reset();
	Points.Append({Top, Right, Bottom, Left, Top, Right});
	const FPaintGeometry Paint = Geometry.ToPaintGeometry();
	const float Line = Diamond.bWhole ? 0.0f : Diamond.Line;
	FSlateDrawElement::MakeLines(Elements, Layer + 1, Paint, Points, ESlateDrawEffect::None, CenizaUi::Color::Ink(Diamond.Opacity), true,
		Line + 2.0f * Diamond.Ring);
	if (Line > 0.0f)
	{
		FSlateDrawElement::MakeLines(
			Elements, Layer + 2, Paint, Points, ESlateDrawEffect::None, CenizaUi::Color::Cream(Diamond.Opacity), true, Line);
	}
}
