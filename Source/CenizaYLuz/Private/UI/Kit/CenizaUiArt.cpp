#include "CenizaUiArt.h"

#include "Engine/Texture2D.h"
#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#if WITH_EDITOR
#include "TextureCompiler.h"
#endif

#include "../CenizaUiStyle.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaUiArt, Log, All);

namespace CenizaUiArt
{
	namespace
	{
		constexpr int32 ArtCount = static_cast<int32>(EArt::Count);
		/** The textures are drawn at twice the design size. */
		constexpr float TextureScale = 2.0f;

		struct FArtSource
		{
			const TCHAR* Name;
			/** Nine-slice margins as fractions of the image (left, top, right, bottom); all zero: a plain image. */
			FMargin Margin;
		};

		const FArtSource& SourceOf(EArt Art)
		{
			static const FMargin None(0.0f);
			static const FMargin Panel(0.25f, 0.5f, 0.5f, 0.25f);
			static const FMargin Plate(0.25f, 0.4167f, 0.4167f, 0.25f);
			static const FMargin Key(0.25f, 0.2917f, 0.2917f, 0.2917f);
			static const FMargin WideKey(0.125f, 0.2917f, 0.1458f, 0.2917f);
			static const FMargin Thread(0.332f, 0.0f, 0.332f, 0.0f);
			// In the order of EArt.
			static const FArtSource Sources[ArtCount] = {
				{TEXT("PanelRelleno"), Panel},
				{TEXT("PanelBorde"), Panel},
				{TEXT("PlacaRelleno"), Plate},
				{TEXT("PlacaContorno"), Plate},
				{TEXT("TeclaRelleno"), Key},
				{TEXT("TeclaBorde"), Key},
				{TEXT("TeclaAnchaRelleno"), WideKey},
				{TEXT("TeclaAnchaBorde"), WideKey},
				{TEXT("Hebra"), Thread},
				{TEXT("Chispa"), None},
				{TEXT("ChispaHueca"), None},
				{TEXT("IconoCandado"), None},
				{TEXT("IconoAviso"), None},
				{TEXT("IconoFlechaArriba"), None},
				{TEXT("IconoFlechaAbajo"), None},
				{TEXT("IconoFlechaIzquierda"), None},
				{TEXT("IconoFlechaDerecha"), None},
				{TEXT("RatonIzquierdo"), None},
				{TEXT("RatonDerecho"), None},
				{TEXT("RatonRueda"), None},
				{TEXT("MandoBotonRelleno"), None},
				{TEXT("MandoBotonBorde"), None},
				{TEXT("MandoHombroRelleno"), None},
				{TEXT("MandoHombroBorde"), None},
				{TEXT("MandoGatilloRelleno"), None},
				{TEXT("MandoGatilloBorde"), None},
				{TEXT("MandoStick"), None},
				{TEXT("MandoCrucetaArriba"), None},
				{TEXT("MandoCrucetaAbajo"), None},
				{TEXT("MandoCrucetaIzquierda"), None},
				{TEXT("MandoCrucetaDerecha"), None},
				{TEXT("MandoMenu"), None},
				{TEXT("Logo"), None},
				{TEXT("CorazonRelleno"), None},
				{TEXT("CorazonContorno"), None},
				{TEXT("ObjetoChispas"), None},
				{TEXT("ObjetoPulso"), None},
				{TEXT("ObjetoImpulso"), None},
				{TEXT("ObjetoPocion"), None},
				{TEXT("ObjetoTemple"), None},
				{TEXT("ObjetoTemple2"), None},
				{TEXT("ObjetoTemple3"), None},
				{TEXT("ObjetoTemple4"), None},
				{TEXT("ObjetoTemple5"), None},
				{TEXT("ObjetoTalisman"), None},
				{TEXT("ObjetoFragmentoCorazon"), None},
				{TEXT("ObjetoLlaveClaro"), None},
				{TEXT("ObjetoSelloLuz"), None},
				{TEXT("ObjetoHojaLuz"), None},
				{TEXT("ObjetoAmuletoChispa"), None},
				{TEXT("ObjetoPiedraFirmeza"), None},
				{TEXT("ObjetoColganteBuscador"), None},
				{TEXT("ObjetoSelloEco"), None},
				{TEXT("ObjetoFragmentoRuptura"), None},
				{TEXT("ObjetoContraataque"), None},
			};
			return Sources[FMath::Clamp(static_cast<int32>(Art), 0, ArtCount - 1)];
		}

		void Load(EArt Art, FSlateBrush& Out)
		{
			const FArtSource& Source = SourceOf(Art);
			const FString Path = FString::Printf(TEXT("/Game/UI/Textures/T_UI_%s.T_UI_%s"), Source.Name, Source.Name);
			UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path);
			if (!Texture)
			{
				UE_LOG(LogCenizaUiArt, Warning, TEXT("Interface drawing not found: %s."), Source.Name);
				Out.DrawAs = ESlateBrushDrawType::NoDrawType;
				return;
			}
#if WITH_EDITOR
			// Run from the editor's binaries a texture may still be compiling, and Slate would keep the size of the small
			// placeholder for good (the corners of the nine-slice pieces would shrink). Cooked games never see this.
			FTextureCompilingManager::Get().FinishCompilation({Texture});
#endif
			// Kept for the whole run: brushes do not hold on to their texture.
			Texture->AddToRoot();
			Out.SetResourceObject(Texture);
			Out.ImageSize = FVector2D(Texture->GetImportedSize()) / TextureScale;
			Out.Margin = Source.Margin;
			const bool bSliced = Source.Margin != FMargin(0.0f);
			Out.DrawAs = bSliced ? ESlateBrushDrawType::Box : ESlateBrushDrawType::Image;
		}
	} // namespace

	const FSlateBrush* Brush(EArt Art)
	{
		static FSlateBrush Brushes[ArtCount];
		static bool bLoaded[ArtCount] = {};
		const int32 Index = FMath::Clamp(static_cast<int32>(Art), 0, ArtCount - 1);
		if (!bLoaded[Index])
		{
			bLoaded[Index] = true;
			Load(Art, Brushes[Index]);
		}
		return &Brushes[Index];
	}

	void Paint(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry, const FVector2f& Offset, const FVector2f& Size,
		EArt Art, const FLinearColor& Tint)
	{
		const FSlateBrush* Drawing = Brush(Art);
		if (Drawing->DrawAs == ESlateBrushDrawType::NoDrawType)
		{
			return;
		}
		// Slate takes a nine-slice's corners from the texture's own pixels. Drawn twice as large and scaled by half, they come
		// out at their design size.
		const float Scale = Drawing->DrawAs == ESlateBrushDrawType::Box ? 1.0f / TextureScale : 1.0f;
		FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(Size / Scale, FSlateLayoutTransform(Scale, Offset)), Drawing,
			ESlateDrawEffect::None, Tint);
	}

	void PaintRinged(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry, const FVector2f& Offset,
		const FVector2f& Size, EArt Art, const FLinearColor& Tint, float Ring)
	{
		if (Ring > 0.0f)
		{
			// The drawing itself in Tinta, shifted every eighth of a turn.
			const FLinearColor Around = CenizaUi::Color::Ink(Tint.A);
			const float Diagonal = Ring * UE_INV_SQRT_2;
			const FVector2f Shifts[] = {{Ring, 0.0f}, {-Ring, 0.0f}, {0.0f, Ring}, {0.0f, -Ring}, {Diagonal, Diagonal},
				{-Diagonal, Diagonal}, {Diagonal, -Diagonal}, {-Diagonal, -Diagonal}};
			for (const FVector2f& Shift : Shifts)
			{
				Paint(Elements, Layer, Geometry, Offset + Shift, Size, Art, Around);
			}
		}
		Paint(Elements, Layer + 1, Geometry, Offset, Size, Art, Tint);
	}

	const TCHAR* TextureName(EArt Art)
	{
		return SourceOf(Art).Name;
	}

	void PaintSolid(FSlateWindowElementList& Elements, int32 Layer, const FGeometry& Geometry, const FVector2f& Offset,
		const FVector2f& Size, const FLinearColor& Tint)
	{
		FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Offset)), CenizaUi::Solid(),
			ESlateDrawEffect::None, Tint);
	}
} // namespace CenizaUiArt
