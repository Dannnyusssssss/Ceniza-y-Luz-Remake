#include "CenizaSettingsChoices.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"
#include "CenizaUiStyle.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "SCenizaButton.h"
#include "SCenizaChoice.h"
#include "SCenizaSettingsScreen.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

using namespace Ceniza;

namespace
{
	constexpr float ControlsRowGap = 10.0f;
	constexpr float SlotGap = 8.0f;
	/** Width of the column with the action's name, counted in key buttons: the five share the row. */
	constexpr float ActionLabelShare = 1.6f;
	/** Font size of the key buttons: smaller than the rows, so four of them fit next to the action's name. */
	constexpr int32 SlotFontSize = 20;

	/** Text key of the name of each action, in the order of EGameAction. */
	constexpr const TCHAR* ActionTexts[GameActionCount] = {
		TEXT("Action.Forward"),
		TEXT("Action.Back"),
		TEXT("Action.Left"),
		TEXT("Action.Right"),
		TEXT("Action.Walk"),
		TEXT("Action.Attack"),
		TEXT("Action.Dodge"),
		TEXT("Action.Pulse"),
		TEXT("Action.Dash"),
		TEXT("Action.Interact"),
		TEXT("Action.Inventory"),
		TEXT("Action.Pause"),
		TEXT("Action.Mute"),
		TEXT("Action.LockOn"),
		TEXT("Action.CamLeft"),
		TEXT("Action.CamRight"),
		TEXT("Action.CamUp"),
		TEXT("Action.CamDown"),
	};

	/** The order the actions are listed in: movement, then fighting, then the rest, then the camera keys. */
	constexpr EGameAction ListOrder[] = {EGameAction::MoveForward, EGameAction::MoveBack, EGameAction::MoveLeft, EGameAction::MoveRight,
		EGameAction::Walk, EGameAction::Attack, EGameAction::Dodge, EGameAction::Interact, EGameAction::LockOn, EGameAction::Pulse,
		EGameAction::Dash, EGameAction::Inventory, EGameAction::Pause, EGameAction::Mute, EGameAction::CameraLeft, EGameAction::CameraRight,
		EGameAction::CameraUp, EGameAction::CameraDown};

	static_assert(UE_ARRAY_COUNT(ListOrder) == GameActionCount, "Every action must be in the list.");

	int32 ButtonIndex(EGameAction Action, int32 Slot)
	{
		return static_cast<int32>(Action) * BindingSlotCount + Slot;
	}
} // namespace

FText SCenizaSettingsScreen::GetSlotLabel(EGameAction Action, int32 Slot) const
{
	if (bCapturing && CaptureAction == Action && CaptureSlot == Slot)
	{
		return Context.T("Settings.Rebind.Prompt");
	}
	const FString& Name = Draft.Bindings.Get(Action).Slots[Slot];
	if (Name.IsEmpty())
	{
		return Context.T("Settings.Rebind.Unbound");
	}
	return FText::FromString(Context.Texts ? Context.Texts->GetKeyLabel(Name) : Name);
}

void SCenizaSettingsScreen::RefreshBindingButtons()
{
	for (int32 Index = 0; Index < GameActionCount; ++Index)
	{
		for (int32 Slot = 0; Slot < BindingSlotCount; ++Slot)
		{
			const TSharedPtr<SCenizaButton>& Button = BindingButtons[ButtonIndex(static_cast<EGameAction>(Index), Slot)];
			if (Button.IsValid())
			{
				Button->SetLabel(GetSlotLabel(static_cast<EGameAction>(Index), Slot));
			}
		}
	}
}

void SCenizaSettingsScreen::BuildControlsTab()
{
	for (TSharedPtr<SCenizaButton>& Button : BindingButtons)
	{
		Button.Reset();
	}

	// Camera sensitivity in steps of a tenth, and the two inversions.
	const TArray<float> Steps = MakeStepValues(SettingsLimits::Sensitivity.Min, SettingsLimits::Sensitivity.Max, SensitivityStep);
	TArray<FText> Labels;
	for (const float Value : Steps)
	{
		Labels.Add(FText::FromString(FString::Printf(TEXT("%.1f"), Value)));
	}
	AddRow(MakeChoice(
		Context.T("Settings.Sensitivity"), MoveTemp(Labels), FMath::Max(0, FindNearestIndex(Steps, Draft.Sensitivity)),
		[this, Steps](int32 Index)
		{
			if (Steps.IsValidIndex(Index))
			{
				Draft.Sensitivity = Steps[Index];
			}
		},
		false));
	AddRow(MakeToggle(Context.T("Settings.InvertX"), Draft.bInvertX, [this](bool bValue) { Draft.bInvertX = bValue; }));
	AddRow(MakeToggle(Context.T("Settings.InvertY"), Draft.bInvertY, [this](bool bValue) { Draft.bInvertY = bValue; }));

	AddRow(SNew(SCenizaButton)
			.Label(Context.T("Settings.ResetControls"))
			.OnPressed(FSimpleDelegate::CreateLambda(
				[this]()
				{
					CancelCapture();
					RestoreDefaults(Draft.Bindings);
					RefreshBindingButtons();
				}))
			.OnFocused(FSimpleDelegate::CreateLambda([this]() { SetHelp(nullptr); })));

	// One row per action: its name and four buttons (two keyboard or mouse, two gamepad).
	for (const EGameAction Action : ListOrder)
	{
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		Row->AddSlot()
			.FillWidth(ActionLabelShare)
			.VAlign(VAlign_Center)
			.Padding(16.0f, 0.0f, 16.0f, 0.0f)[SNew(STextBlock)
					.Text(Context.T(ActionTexts[static_cast<int32>(Action)]))
					.Font(CenizaUi::Font(CenizaUi::BodySize))
					.ColorAndOpacity(CenizaUi::TextColor)
					.AutoWrapText(true)];
		for (int32 Slot = 0; Slot < BindingSlotCount; ++Slot)
		{
			const bool bAvailable = IsSlotAvailable(Action, Slot);
			TSharedRef<SCenizaButton> Button =
				SNew(SCenizaButton)
					.Label(bAvailable ? GetSlotLabel(Action, Slot) : FText::FromString(TEXT("-")))
					.FontSize(SlotFontSize)
					.bEnabled(bAvailable)
					.OnPressed(FSimpleDelegate::CreateLambda([this, Action, Slot]() { StartCapture(Action, Slot); }))
					.OnFocused(FSimpleDelegate::CreateLambda([this]() { SetHelp(nullptr); }));
			BindingButtons[ButtonIndex(Action, Slot)] = Button;
			Row->AddSlot().FillWidth(1.0f).Padding(0.0f, 0.0f, Slot + 1 < BindingSlotCount ? SlotGap : 0.0f, 0.0f)[Button];
		}
		AddRow(Row);
	}
}

void SCenizaSettingsScreen::StartCapture(EGameAction Action, int32 Slot)
{
	CancelCapture();
	bCapturing = true;
	CaptureAction = Action;
	CaptureSlot = Slot;
	RefreshBindingButtons();
}

void SCenizaSettingsScreen::CancelCapture()
{
	if (!bCapturing)
	{
		return;
	}
	bCapturing = false;
	CaptureAction = EGameAction::Count;
	CaptureSlot = INDEX_NONE;
	RefreshBindingButtons();
}

bool SCenizaSettingsScreen::HandleCapturedKey(const FKey& Key)
{
	if (!bCapturing)
	{
		return false;
	}
	if (Key == EKeys::Escape)
	{
		CancelCapture();
		return true;
	}

	const EGameAction Action = CaptureAction;
	const int32 Slot = CaptureSlot;
	const FString Name = Key.GetFName().ToString();
	FBindingConflict Conflict;
	switch (CheckBinding(Draft.Bindings, Action, Slot, Name, &Conflict))
	{
		case EBindResult::Ok:
			SetBinding(Draft.Bindings, Action, Slot, Name);
			CancelCapture();
			break;

		case EBindResult::Conflict:
		{
			// Another action has the key: ask before taking it (it gets this slot's old key in exchange).
			CancelCapture();
			if (Actions.Confirm && Context.Texts && Conflict.Action < EGameAction::Count)
			{
				const FText Other = Context.T(ActionTexts[static_cast<int32>(Conflict.Action)]);
				const FText Message = Context.Texts->GetWithMarkers(TEXT("Settings.Rebind.Conflict"), TEXT("Action"), Other.ToString());
				Actions.Confirm(Message, Context.T("Settings.Rebind.Replace"), Context.T("Settings.Rebind.Cancel"),
					[this, Action, Slot, Name]()
					{
						FBindingConflict Taken;
						SetBinding(Draft.Bindings, Action, Slot, Name, EConflictPolicy::Swap, &Taken);
						RefreshBindingButtons();
					});
			}
			break;
		}

		case EBindResult::AlreadyBound:
			// The same action already has that key in its other slot: nothing to change.
			CancelCapture();
			break;

		default:
			// Not a key the game accepts here (a gamepad button on a keyboard slot, an unknown key): keep waiting.
			break;
	}
	return true;
}

FReply SCenizaSettingsScreen::OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent)
{
	if (bCapturing)
	{
		if (!KeyEvent.IsRepeat())
		{
			HandleCapturedKey(KeyEvent.GetKey());
		}
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SCenizaSettingsScreen::OnPreviewMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bCapturing)
	{
		// A click on the screen binds the mouse button; anything else (the wheel) is ignored.
		const FKey Button = MouseEvent.GetEffectingButton();
		if (Button.IsMouseButton())
		{
			HandleCapturedKey(Button);
		}
		return FReply::Handled();
	}
	return FReply::Unhandled();
}
