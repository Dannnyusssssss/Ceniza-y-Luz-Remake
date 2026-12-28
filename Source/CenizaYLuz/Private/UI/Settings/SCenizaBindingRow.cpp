#include "SCenizaBindingRow.h"

#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "CenizaTextSubsystem.h"

#include "../Kit/CenizaUiArt.h"

using namespace CenizaUi;
using namespace Ceniza;

namespace
{
	constexpr float BoxPaddingX = 6.0f;
	constexpr float BoxPaddingY = 4.0f;

	/** A box with a key: filled when it is the chosen one of the focused row, outlined when not. */
	class SCenizaKeyBox : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SCenizaKeyBox) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ATTRIBUTE(bool, OnPlate)
		SLATE_ATTRIBUTE(bool, Chosen)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			OnPlate = InArgs._OnPlate;
			Chosen = InArgs._Chosen;
			ChildSlot.Padding(BoxPaddingX, BoxPaddingY).VAlign(VAlign_Center)[InArgs._Content.Widget];
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			const FVector2f Size(AllottedGeometry.GetLocalSize());
			const float Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
			const auto Draw = [&](int32 Layer, CenizaUiArt::EArt Art, FLinearColor Tint)
			{
				Tint.A *= Opacity;
				CenizaUiArt::Paint(OutDrawElements, Layer, AllottedGeometry, FVector2f::ZeroVector, Size, Art, Tint);
			};
			const bool bPlate = OnPlate.Get();
			if (!bPlate)
			{
				Draw(LayerId, CenizaUiArt::EArt::PlateFill, Color::Panel());
				// Full strength: the outline is what says that this is a box to choose, so it needs 3:1.
				Draw(LayerId + 1, CenizaUiArt::EArt::PlateLine, Color::Line());
			}
			else if (Chosen.Get())
			{
				Draw(LayerId, CenizaUiArt::EArt::PlateFill, Color::Ink());
			}
			else
			{
				Draw(LayerId + 1, CenizaUiArt::EArt::PlateLine, Color::Ink());
			}
			return SCompoundWidget::OnPaint(
				Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
		}

	private:
		TAttribute<bool> OnPlate;
		TAttribute<bool> Chosen;
	};
} // namespace

void SCenizaBindingRow::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	Kit = InKit;
	Action = InArgs._Action;
	const TSharedRef<SWidget> Row = MakeBoxes();
	SCenizaRowButton::Construct(
		SCenizaRowButton::FArguments().Label(InArgs._Label).Card(true).OnPressed(InArgs._OnCapture).Below()[Row], InKit);
}

TSharedRef<SWidget> SCenizaBindingRow::MakeBoxes()
{
	// Keyboard and mouse above, the gamepad below: four in a line leave no room for a key's name in a narrow window.
	constexpr int32 PerLine = KeyboardSlotCount;
	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
	TSharedPtr<SHorizontalBox> Line;
	for (int32 Index = 0; Index < BindingSlotCount; ++Index)
	{
		if (Index % PerLine == 0)
		{
			Line = SNew(SHorizontalBox);
			Lines->AddSlot().AutoHeight().Padding(0.0f, Index == 0 ? 0.0f : Metric::SmallGap, 0.0f, 0.0f)[Line.ToSharedRef()];
		}
		// A box the action cannot use keeps its room, so the columns stay in line.
		TSharedRef<SWidget> Content = SNullWidget::NullWidget;
		if (IsSlotAvailable(Action, Index))
		{
			const TSharedRef<STextBlock> Text = CenizaKit::Text(Kit, ETextStyle::Label, FText::GetEmpty(), Color::Cream());
			Text->SetJustification(ETextJustify::Center);
			Text->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda(
				[this, Index]()
				{
					const bool bDark = HasKeyboardFocus() && Slot != Index;
					return FSlateColor(bDark ? Color::Ink() : Color::Cream());
				}));
			Words[Index] = Text;
			Content = SNew(SCenizaKeyBox)
						  .OnPlate_Lambda([this]() { return HasKeyboardFocus(); })
						  .Chosen_Lambda([this, Index]() { return Slot == Index; })[Text];
			Boxes[Index] = Content;
		}
		Line->AddSlot().FillWidth(1.0f).Padding(0.0f, 0.0f, (Index + 1) % PerLine == 0 ? 0.0f : Metric::SmallGap, 0.0f)[Content];
	}
	return Lines;
}

void SCenizaBindingRow::Refresh(const FInputBindings& Bindings, int32 Capturing)
{
	bCapturing = Capturing != INDEX_NONE;
	const UCenizaTextSubsystem* Texts = Kit.Texts.Get();
	for (int32 Index = 0; Index < BindingSlotCount; ++Index)
	{
		if (!Words[Index].IsValid())
		{
			continue;
		}
		const FString& Name = Bindings.Get(Action).Slots[Index];
		FText Shown = FText::FromString(Texts ? Texts->GetKeyLabel(Name) : Name);
		if (Index == Capturing && Texts)
		{
			Shown = Texts->Get(TEXT("Settings.Rebind.Prompt"));
		}
		else if (Name.IsEmpty() && Texts)
		{
			Shown = Texts->Get(TEXT("Settings.Rebind.Unbound"));
		}
		Words[Index]->SetText(Shown);
	}
}

bool SCenizaBindingRow::HandleSide(int32 Step)
{
	for (int32 Index = Slot + Step; Index >= 0 && Index < BindingSlotCount; Index += Step)
	{
		if (IsSlotAvailable(Action, Index))
		{
			Slot = Index;
			break;
		}
	}
	return true;
}

TOptional<FText> SCenizaBindingRow::GetConfirmHint() const
{
	const UCenizaTextSubsystem* Texts = Kit.Texts.Get();
	return !bCapturing && Texts ? Texts->Get(TEXT("Settings.Rebind")) : FText::GetEmpty();
}

int32 SCenizaBindingRow::FindBox(const FVector2D& At) const
{
	for (int32 Index = 0; Index < BindingSlotCount; ++Index)
	{
		if (Boxes[Index].IsValid() && Boxes[Index]->GetCachedGeometry().IsUnderLocation(At))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

FReply SCenizaBindingRow::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// Only a pointer that really moved chooses, as with the focus.
	const int32 Under = FindBox(MouseEvent.GetScreenSpacePosition());
	if (Under != INDEX_NONE && Kit.Device.IsValid() && Kit.Device->Get() == EUiDevice::Mouse)
	{
		Slot = Under;
	}
	return SCenizaRowButton::OnMouseMove(MyGeometry, MouseEvent);
}

void SCenizaBindingRow::Click(const FPointerEvent& MouseEvent)
{
	const int32 Under = FindBox(MouseEvent.GetScreenSpacePosition());
	if (Under != INDEX_NONE)
	{
		Slot = Under;
	}
	Activate();
}

void SCenizaBindingRow::OnFocusChanged(bool bFocused)
{
	SCenizaRowButton::OnFocusChanged(bFocused);
	// The pad starts on its own boxes.
	if (bFocused && Kit.Device.IsValid() && Kit.Device->Get() == EUiDevice::Gamepad && IsSlotAvailable(Action, KeyboardSlotCount))
	{
		Slot = FMath::Max(Slot, KeyboardSlotCount);
	}
}
