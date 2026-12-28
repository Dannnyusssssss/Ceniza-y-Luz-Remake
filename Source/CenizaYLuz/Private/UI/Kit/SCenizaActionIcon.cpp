#include "SCenizaActionIcon.h"

#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"
#include "CenizaUiGlyph.h"

#include "CenizaUiArt.h"
#include "SCenizaArt.h"

using namespace CenizaUi;
using Ceniza::EUiDevice;
using Ceniza::EUiGlyph;

namespace
{
	/** Room around the name inside a key cap, and how much taller than its text a drawing is. */
	constexpr float CapPadding = 12.0f;
	constexpr float HeightOverText = 18.0f;
	/** A cap wider than this share of its height uses the wide piece. */
	constexpr float WideCapShare = 1.3f;
	constexpr float PairGap = 6.0f;
	const TCHAR* const UnboundTextKey = TEXT("Settings.Rebind.Unbound");

	/** A key cap: its two nine-slice pieces behind the key's name. */
	class SKeyCap : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SKeyCap) : _Wide(false) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ARGUMENT(bool, Wide)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			bWide = InArgs._Wide;
			ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Center)[InArgs._Content.Widget];
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			const FVector2f Size(AllottedGeometry.GetLocalSize());
			const float Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
			CenizaUiArt::Paint(OutDrawElements, LayerId, AllottedGeometry, FVector2f::ZeroVector, Size,
				bWide ? CenizaUiArt::EArt::WideKeyFill : CenizaUiArt::EArt::KeyFill, Color::Ink(Opacity));
			CenizaUiArt::Paint(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f::ZeroVector, Size,
				bWide ? CenizaUiArt::EArt::WideKeyLine : CenizaUiArt::EArt::KeyLine, Color::Cream(Opacity));
			return SCompoundWidget::OnPaint(
				Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
		}

	private:
		bool bWide = false;
	};

	bool IsMouseKey(const FString& KeyName)
	{
		return KeyName.EndsWith(TEXT("MouseButton"));
	}
} // namespace

void SCenizaActionIcon::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	Kit = InKit;
	Prompt = InArgs._Prompt;
	Action = InArgs._Action;
	bOverScene = InArgs._OverScene;

	const float Reserved = FMath::Max3(GetWidth(EUiDevice::Keyboard), GetWidth(EUiDevice::Mouse), GetWidth(EUiDevice::Gamepad));
	ChildSlot[SAssignNew(Holder, SBox).MinDesiredWidth(Reserved).HeightOverride(GetHeight()).HAlign(HAlign_Right)];
	if (Kit.Device.IsValid())
	{
		Kit.Device->OnChanged.AddSP(this, &SCenizaActionIcon::Rebuild);
	}
	Rebuild();
}

TArray<FString, TInlineAllocator<2>> SCenizaActionIcon::GetKeys(EUiDevice Device) const
{
	const bool bPad = Device == EUiDevice::Gamepad;
	switch (Prompt)
	{
		case ECenizaPrompt::Confirm:
			return {bPad ? TEXT("Gamepad_FaceButton_Bottom") : (Device == EUiDevice::Mouse ? TEXT("LeftMouseButton") : TEXT("Enter"))};
		case ECenizaPrompt::Secondary:
			return {bPad ? TEXT("Gamepad_FaceButton_Left") : TEXT("F")};
		case ECenizaPrompt::Back:
			return {bPad ? TEXT("Gamepad_FaceButton_Right") : TEXT("Escape")};
		case ECenizaPrompt::Tabs:
			if (bPad)
			{
				return {TEXT("Gamepad_LeftShoulder"), TEXT("Gamepad_RightShoulder")};
			}
			return {TEXT("Q"), TEXT("E")};
		case ECenizaPrompt::Turn:
			if (bPad)
			{
				return {TEXT("Gamepad_RightThumbstick")};
			}
			return {TEXT("Q"), TEXT("E")};
		default:
			break;
	}

	const UCenizaSettingsSubsystem* Settings = Kit.Settings.Get();
	static const Ceniza::FInputBindings Defaults = Ceniza::MakeDefaultBindings();
	const Ceniza::FActionBinding& Binding = (Settings ? Settings->GetSettings().Bindings : Defaults).Get(Action);
	const int32 First = bPad ? Ceniza::KeyboardSlotCount : 0;
	const int32 Last = bPad ? Ceniza::BindingSlotCount : Ceniza::KeyboardSlotCount;
	FString Chosen;
	for (int32 Slot = First; Slot < Last; ++Slot)
	{
		const FString& Key = Binding.Slots[Slot];
		// With the mouse in hand its button is the better hint; otherwise the first key.
		if (!Key.IsEmpty() && (Chosen.IsEmpty() || (Device == EUiDevice::Mouse && IsMouseKey(Key) && !IsMouseKey(Chosen))))
		{
			Chosen = Key;
		}
	}
	// Moving has no buttons on a gamepad: it is the left stick.
	if (Chosen.IsEmpty() && bPad && !Ceniza::IsSlotAvailable(Action, Ceniza::KeyboardSlotCount))
	{
		Chosen = TEXT("Gamepad_LeftThumbstick");
	}
	return {Chosen};
}

float SCenizaActionIcon::GetHeight() const
{
	return TextPx(ETextStyle::Label, Kit.TextSize) + HeightOverText;
}

float SCenizaActionIcon::GetDrawingWidth(const FString& KeyName) const
{
	const float Height = GetHeight();
	if (!KeyName.IsEmpty() && Ceniza::GetUiGlyph(KeyName).Shape != EUiGlyph::KeyCap)
	{
		return Height;
	}
	const UCenizaTextSubsystem* Texts = Kit.Texts.Get();
	const FString Name =
		KeyName.IsEmpty() ? (Texts ? Texts->GetString(UnboundTextKey) : FString()) : (Texts ? Texts->GetKeyLabel(KeyName) : KeyName);
	return FMath::Max(Height, CenizaKit::MeasureWidth(Kit, ETextStyle::Label, FText::FromString(Name)) + 2.0f * CapPadding);
}

float SCenizaActionIcon::GetWidth(EUiDevice Device) const
{
	float Width = 0.0f;
	for (const FString& Key : GetKeys(Device))
	{
		Width += (Width > 0.0f ? PairGap : 0.0f) + GetDrawingWidth(Key);
	}
	return Width;
}

TSharedRef<SWidget> SCenizaActionIcon::MakeDrawing(const FString& KeyName) const
{
	const float Height = GetHeight();
	const float Width = GetDrawingWidth(KeyName);
	const Ceniza::FUiGlyph Glyph = KeyName.IsEmpty() ? Ceniza::FUiGlyph() : Ceniza::GetUiGlyph(KeyName);

	const auto Words = [this](const FString& Content)
	{
		const TSharedRef<STextBlock> Block = CenizaKit::Text(Kit, ETextStyle::Label, FText::FromString(Content), Color::Cream());
		Block->SetAutoWrapText(false);
		return Block;
	};
	const auto Picture = [](CenizaUiArt::EArt Art, const FLinearColor& Tint)
	{ return SNew(SImage).Image(CenizaUiArt::Brush(Art)).ColorAndOpacity(Tint); };

	if (Glyph.Shape == EUiGlyph::KeyCap)
	{
		const UCenizaTextSubsystem* Texts = Kit.Texts.Get();
		const FString Name =
			KeyName.IsEmpty() ? (Texts ? Texts->GetString(UnboundTextKey) : FString()) : (Texts ? Texts->GetKeyLabel(KeyName) : KeyName);
		return SNew(SBox).WidthOverride(Width).HeightOverride(Height)[SNew(SKeyCap).Wide(Width > Height * WideCapShare)[Words(Name)]];
	}

	CenizaUiArt::EArt Fill = CenizaUiArt::EArt::Count;
	CenizaUiArt::EArt Line = CenizaUiArt::EArt::MouseLeft;
	switch (Glyph.Shape)
	{
		case EUiGlyph::MouseLeft:
			Line = CenizaUiArt::EArt::MouseLeft;
			break;
		case EUiGlyph::MouseRight:
			Line = CenizaUiArt::EArt::MouseRight;
			break;
		case EUiGlyph::MouseWheel:
			Line = CenizaUiArt::EArt::MouseWheel;
			break;
		case EUiGlyph::PadButton:
			Fill = CenizaUiArt::EArt::PadButtonFill;
			Line = CenizaUiArt::EArt::PadButtonLine;
			break;
		case EUiGlyph::PadShoulder:
			Fill = CenizaUiArt::EArt::PadShoulderFill;
			Line = CenizaUiArt::EArt::PadShoulderLine;
			break;
		case EUiGlyph::PadTrigger:
			Fill = CenizaUiArt::EArt::PadTriggerFill;
			Line = CenizaUiArt::EArt::PadTriggerLine;
			break;
		case EUiGlyph::PadStick:
			Line = CenizaUiArt::EArt::PadStick;
			break;
		case EUiGlyph::PadDpadUp:
			Line = CenizaUiArt::EArt::PadDpadUp;
			break;
		case EUiGlyph::PadDpadDown:
			Line = CenizaUiArt::EArt::PadDpadDown;
			break;
		case EUiGlyph::PadDpadLeft:
			Line = CenizaUiArt::EArt::PadDpadLeft;
			break;
		case EUiGlyph::PadDpadRight:
			Line = CenizaUiArt::EArt::PadDpadRight;
			break;
		default:
			Line = CenizaUiArt::EArt::PadMenu;
			break;
	}

	const TSharedRef<SOverlay> Layers = SNew(SOverlay);
	if (Fill != CenizaUiArt::EArt::Count)
	{
		Layers->AddSlot()[Picture(Fill, Color::Ink())];
	}
	if (bOverScene && Fill == CenizaUiArt::EArt::Count)
	{
		Layers->AddSlot()[SNew(SCenizaArt).Art(Line).Side(Height).Tint(Color::Cream()).Ring(Metric::MinOutline)];
	}
	else
	{
		Layers->AddSlot()[Picture(Line, Color::Cream())];
	}
	// The stick drawing says which stick by its place; only buttons carry letters.
	if (Glyph.Letters && Glyph.Shape != EUiGlyph::PadStick)
	{
		Layers->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Words(Glyph.Letters)];
	}
	return SNew(SBox).WidthOverride(Width).HeightOverride(Height)[Layers];
}

void SCenizaActionIcon::Rebuild()
{
	const EUiDevice Device = Kit.Device.IsValid() ? Kit.Device->Get() : EUiDevice::Keyboard;
	const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
	bool bFirst = true;
	for (const FString& Key : GetKeys(Device))
	{
		Line->AddSlot().AutoWidth().Padding(bFirst ? 0.0f : PairGap, 0.0f, 0.0f, 0.0f)[MakeDrawing(Key)];
		bFirst = false;
	}
	Holder->SetContent(Line);
}
