#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingCommon.h"

struct FGeometry;
class FSlateWindowElementList;

/**
 * A diamond drawn by hand: the charges of Light and the marks of the talismans. Whole or only its outline, so the two are
 * told apart without colour; both ringed in solid Tinta, to read straight over the scene.
 */
struct FCenizaDiamond
{
	FVector2f Centre = FVector2f::ZeroVector;
	/** Half its width and half its height, in design pixels. */
	FVector2f Half = FVector2f::ZeroVector;
	/** Whole (Luz) or only the outline, with a dark inside so a bright scene never makes it look whole. */
	bool bWhole = false;
	/** Thickness of the light outline of one that is not whole. */
	float Line = 2.0f;
	/** Thickness of the Tinta ring around it. */
	float Ring = 2.0f;
	float Opacity = 1.0f;
};

/** Draws diamonds with arrays of its own, kept from one frame to the next. */
class FCenizaDiamondPainter
{
public:
	/** Uses Layer to Layer + 2. */
	void Paint(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry, const FCenizaDiamond& Diamond) const;

private:
	mutable TArray<FVector2f> Points;
	mutable TArray<FSlateVertex> Vertices;
	mutable TArray<SlateIndex> Indexes;
};
