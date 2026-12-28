#include "SCenizaSettingsPage.h"

#include "CenizaInputBindings.h"
#include "CenizaSettingsChoices.h"
#include "CenizaTextFormat.h"
#include "CenizaTextSubsystem.h"

#include "../Kit/SCenizaList.h"
#include "SCenizaBindingRow.h"

using namespace CenizaUi;
using namespace Ceniza;

namespace
{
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
} // namespace

void SCenizaSettingsPage::BuildControls()
{
	// Camera sensitivity in steps of a tenth, and the two inversions.
	const TArray<float> Steps = MakeStepValues(SettingsLimits::Sensitivity.Min, SettingsLimits::Sensitivity.Max, SensitivityStep);
	const FString Separator = Kit.Texts.IsValid() ? Kit.Texts->GetString(TEXT("Format.DecimalSeparator")) : FString(TEXT("."));
	TArray<FText> Labels;
	for (const float Value : Steps)
	{
		Labels.Add(FText::AsCultureInvariant(FormatDecimal(Value, 1, Separator)));
	}
	AddChoice(TEXT("Settings.Sensitivity"), TEXT("Settings.Help.Sensitivity"), Labels,
		FMath::Max(0, FindNearestIndex(Steps, Current().Sensitivity)),
		[Steps](FSettings& Settings, int32 Index)
		{
			if (Steps.IsValidIndex(Index))
			{
				Settings.Sensitivity = Steps[Index];
			}
		});
	AddSwitch(TEXT("Settings.InvertX"), TEXT("Settings.Help.InvertX"), Current().bInvertX,
		[](FSettings& Settings, bool bValue) { Settings.bInvertX = bValue; });
	AddSwitch(TEXT("Settings.InvertY"), TEXT("Settings.Help.InvertY"), Current().bInvertY,
		[](FSettings& Settings, bool bValue) { Settings.bInvertY = bValue; });
	AddButton(TEXT("Settings.ResetControls"), TEXT("Settings.Help.ResetControls"),
		FSimpleDelegate::CreateSP(this, &SCenizaSettingsPage::AskResetControls));

	for (const EGameAction Action : ListOrder)
	{
		const FText Name = Said(ActionTexts[static_cast<int32>(Action)]);
		const int32 Index = BindingRows.Num();
		const TSharedRef<SCenizaBindingRow> Row =
			SNew(SCenizaBindingRow, Kit)
				.Label(Name)
				.Action(Action)
				.OnCapture(FSimpleDelegate::CreateSPLambda(this, [this, Index]() { StartCapture(BindingRows[Index].Get()); }));
		BindingRows.Add(Row);
		AddRow(Row, Name, TEXT("Settings.Help.Binding"));
	}
	RefreshBindings();
}

void SCenizaSettingsPage::RefreshBindings()
{
	for (const TSharedPtr<SCenizaBindingRow>& Row : BindingRows)
	{
		Row->Refresh(Current().Bindings, Row.Get() == CaptureRow ? CaptureSlot : INDEX_NONE);
	}
}

void SCenizaSettingsPage::StartCapture(SCenizaBindingRow* Row)
{
	CaptureRow = Row;
	CaptureSlot = Row->GetSlot();
	RefreshBindings();
	// The invitation to press a key can make the box, and the row, taller.
	List->BringIntoView(StaticCastSharedRef<SCenizaBindingRow>(Row->AsShared()));
}

void SCenizaSettingsPage::EndCapture()
{
	if (CaptureRow)
	{
		CaptureRow = nullptr;
		CaptureSlot = INDEX_NONE;
		RefreshBindings();
	}
}

bool SCenizaSettingsPage::HandleKey(const FKeyEvent& Event)
{
	if (!IsCapturing())
	{
		return false;
	}
	// The window's own shortcuts are never taken.
	const FKey Key = Event.GetKey();
	if (Event.IsAltDown() && (Key == EKeys::F4 || Key == EKeys::Enter))
	{
		return false;
	}
	if (!Event.IsRepeat())
	{
		Capture(Key.GetFName().ToString());
	}
	return true;
}

bool SCenizaSettingsPage::HandleMouseButton(const FKey& Button)
{
	if (!IsCapturing())
	{
		return false;
	}
	Capture(Button.GetFName().ToString());
	return true;
}

void SCenizaSettingsPage::Capture(const FString& KeyName)
{
	const EGameAction Action = CaptureRow->GetAction();
	const int32 Slot = CaptureSlot;
	if (IsCaptureCancel(Slot, KeyName))
	{
		EndCapture();
		return;
	}

	FInputBindings Bindings = Current().Bindings;
	FBindingConflict Conflict;
	switch (CheckBinding(Bindings, Action, Slot, KeyName, &Conflict))
	{
		case EBindResult::Ok:
			SetBinding(Bindings, Action, Slot, KeyName);
			EndCapture();
			Change([&Bindings](FSettings& Settings) { Settings.Bindings = Bindings; });
			RefreshBindings();
			break;

		case EBindResult::Conflict:
		{
			// Another action has the key: ask before taking it (it gets this box's old key in exchange).
			EndCapture();
			const UCenizaTextSubsystem* Texts = Kit.Texts.Get();
			if (!Texts || Conflict.Action >= EGameAction::Count)
			{
				break;
			}
			const FText Other = Said(ActionTexts[static_cast<int32>(Conflict.Action)]);
			OnAsk.ExecuteIfBound(Said(ActionTexts[static_cast<int32>(Action)]),
				Texts->GetWithMarkers(TEXT("Settings.Rebind.Conflict"), TEXT("Action"), Other.ToString()),
				Said(TEXT("Settings.Rebind.Replace")), Said(TEXT("Settings.Rebind.Cancel")), false,
				[Weak = TWeakPtr<SCenizaSettingsPage>(SharedThis(this)), Action, Slot, KeyName]()
				{
					if (const TSharedPtr<SCenizaSettingsPage> Page = Weak.Pin())
					{
						Page->Change(
							[Action, Slot, &KeyName](FSettings& Settings)
							{
								FBindingConflict Taken;
								SetBinding(Settings.Bindings, Action, Slot, KeyName, EConflictPolicy::Swap, &Taken);
							});
						Page->RefreshBindings();
					}
				});
			break;
		}

		case EBindResult::AlreadyBound:
			// The same action already has that key in another box: nothing to change.
			EndCapture();
			break;

		default:
			// Not a key the game accepts here (a gamepad button on a keyboard box, an unknown key): keep waiting.
			break;
	}
}

void SCenizaSettingsPage::AskResetControls()
{
	OnAsk.ExecuteIfBound(Said(TEXT("Settings.ResetControls")), Said(TEXT("Settings.ResetControlsConfirm")), Said(TEXT("Settings.ResetYes")),
		Said(TEXT("Settings.ClearNo")), true,
		[Weak = TWeakPtr<SCenizaSettingsPage>(SharedThis(this))]()
		{
			if (const TSharedPtr<SCenizaSettingsPage> Page = Weak.Pin())
			{
				Page->Change([](FSettings& Settings) { RestoreDefaults(Settings.Bindings); });
				Page->RefreshBindings();
			}
		});
}
