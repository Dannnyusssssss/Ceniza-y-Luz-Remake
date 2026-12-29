#pragma once

#include "CoreMinimal.h"

struct FGeometry;
struct FSlateBrush;
class FSlateWindowElementList;

/**
 * The interface's drawings (/Game/UI/Textures, see docs/ART.md): white shapes that the screens tint, at twice their design
 * size. Brushes are made once; the nine-slice pieces keep their corners at any size.
 */
namespace CenizaUiArt
{
	enum class EArt : uint8
	{
		PanelFill,
		PanelLine,
		PlateFill,
		PlateLine,
		KeyFill,
		KeyLine,
		WideKeyFill,
		WideKeyLine,
		Thread,
		Spark,
		SparkHollow,
		Lock,
		Warning,
		ArrowUp,
		ArrowDown,
		ArrowLeft,
		ArrowRight,
		MouseLeft,
		MouseRight,
		MouseWheel,
		PadButtonFill,
		PadButtonLine,
		PadShoulderFill,
		PadShoulderLine,
		PadTriggerFill,
		PadTriggerLine,
		PadStick,
		PadDpadUp,
		PadDpadDown,
		PadDpadLeft,
		PadDpadRight,
		PadMenu,
		/** The title's logotype: the one image with letters, drawn untinted. */
		Logo,
		/** A piece of life: the white fill, tinted by the game, and its outline, untinted. Both share one canvas. */
		HeartFill,
		HeartLine,
		/** Drawings in colour: tinted white, or grey to dim them. */
		Sparks,
		Pulse,
		Dash,
		Potion,
		/** The Blade's temple, one drawing per level, in order. */
		Temple,
		Temple2,
		Temple3,
		Temple4,
		Temple5,
		Talisman,
		Fragment,
		KeyClaro,
		SealLight,
		Blade,
		/** The talismans that are not the Ember one (Talisman), in the order of the data. */
		SparkAmulet,
		FirmStone,
		SeekerPendant,
		EchoSeal,
		BreakShard,
		/** The counter-attack a perfect dodge gives. */
		Counter,
		Count
	};

	/** The brush of a drawing, sized in design pixels. Never null; draws nothing if the texture is missing. */
	const FSlateBrush* Brush(EArt Art);

	/** Draws a brush filling a rectangle (design pixels, local to Geometry). Nine-slice pieces keep their corners. */
	void Paint(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry, const FVector2f& Offset, const FVector2f& Size,
		EArt Art, const FLinearColor& Tint);

	/** Paint over a ring of solid Tinta of this thickness, for a drawing straight over the scene. Uses Layer and Layer + 1. */
	void PaintRinged(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry, const FVector2f& Offset,
		const FVector2f& Size, EArt Art, const FLinearColor& Tint, float Ring);

	/** The name of a drawing's texture, after T_UI_. */
	const TCHAR* TextureName(EArt Art);

	/** A plain rectangle of one colour. */
	void PaintSolid(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry, const FVector2f& Offset,
		const FVector2f& Size, const FLinearColor& Tint);
} // namespace CenizaUiArt
