#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "UnrealClient.h"

#include "CenizaPlayerController.h"

#include "../CenizaScreenHost.h"
#include "../Kit/CenizaUiStack.h"
#include "SCenizaTestPage.h"

/*
 * Development only: the sample screen of the interface kit, opened from the console (or by the capture script).
 *   Ceniza.UiTest <Pieces|Modal|Close> [0|1|2 text size] [Keyboard|Mouse|Gamepad]
 *   Ceniza.UiShot <file.png>     a picture of the window with the interface on it
 */

void FCenizaScreenHost::ShowUiTest(bool bModal, Ceniza::ETextSize TextSize, TOptional<Ceniza::EUiDevice> ForcedDevice)
{
	if (!bInstalled || Flow.IsMenuUp())
	{
		return;
	}
	Stack->Clear();
	if (ForcedDevice.IsSet())
	{
		const FVector2D Nowhere = FVector2D::ZeroVector;
		if (ForcedDevice.GetValue() == Ceniza::EUiDevice::Mouse)
		{
			Device->State.OnMouseButton(Nowhere);
		}
		else
		{
			Device->State.OnKey(ForcedDevice.GetValue() == Ceniza::EUiDevice::Gamepad, true, Nowhere);
		}
	}
	// The sample's text size is its own: the player's setting is not touched.
	FCenizaKit Kit = MakeKit();
	Kit.TextSize = TextSize;

	Controller.SetPause(true);
	Root->SetVisibility(EVisibility::SelfHitTestInvisible);
	Controller.SetInputMode(FInputModeUIOnly());
	Controller.SetShowMouseCursor(true);

	const auto CloseModal = [this]() { Stack->Pop(); };
	const auto OpenModal = [this, Kit, CloseModal]()
	{ Stack->Push(SCenizaTestPage::MakeSampleModal(Kit, FSimpleDelegate::CreateSPLambda(this, CloseModal))); };
	Stack->Push(SNew(SCenizaTestPage, Kit)
			.OnBack(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::HideUiTest))
			.OnOpenModal(FSimpleDelegate::CreateSPLambda(this, OpenModal)));
	if (bModal)
	{
		OpenModal();
	}
}

void FCenizaScreenHost::HideUiTest()
{
	if (!IsKitScreenUp())
	{
		return;
	}
	Stack->Clear();
	Controller.SetPause(false);
	Root->SetVisibility(EVisibility::Collapsed);
	ApplyInputMode(nullptr);
}

namespace
{
	FCenizaScreenHost* FindScreens(const UWorld* World)
	{
		const ACenizaPlayerController* Controller = World ? Cast<ACenizaPlayerController>(World->GetFirstPlayerController()) : nullptr;
		return Controller ? Controller->DebugGetScreens() : nullptr;
	}

	void RunUiTest(const TArray<FString>& Args, UWorld* World)
	{
		FCenizaScreenHost* Screens = FindScreens(World);
		if (!Screens || Args.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("Ceniza.UiTest <Pieces|Modal|Close> [0|1|2] [Keyboard|Mouse|Gamepad]"));
			return;
		}
		if (Args[0] == TEXT("Close"))
		{
			Screens->HideUiTest();
			return;
		}
		if (Args[0] != TEXT("Pieces") && Args[0] != TEXT("Modal"))
		{
			UE_LOG(LogTemp, Warning, TEXT("Unknown screen: %s."), *Args[0]);
			return;
		}
		const int32 Size = Args.IsValidIndex(1) ? FMath::Clamp(FCString::Atoi(*Args[1]), 0, 2) : 0;
		TOptional<Ceniza::EUiDevice> Device;
		if (Args.IsValidIndex(2))
		{
			Device = Args[2] == TEXT("Gamepad") ? Ceniza::EUiDevice::Gamepad
												: (Args[2] == TEXT("Mouse") ? Ceniza::EUiDevice::Mouse : Ceniza::EUiDevice::Keyboard);
		}
		Screens->ShowUiTest(Args[0] == TEXT("Modal"), static_cast<Ceniza::ETextSize>(Size), Device);
		UE_LOG(LogTemp, Log, TEXT("Interface sample: %s, text size %d."), *Args[0], Size);
	}

	void RunUiShot(const TArray<FString>& Args, UWorld* World)
	{
		if (Args.IsEmpty() || !Args[0].EndsWith(TEXT(".png")))
		{
			UE_LOG(LogTemp, Warning, TEXT("Ceniza.UiShot <file.png>"));
			return;
		}
		// With the interface on it, which the engine's high resolution screenshot leaves out.
		FScreenshotRequest::RequestScreenshot(Args[0], true, false);
	}

	FAutoConsoleCommandWithWorldAndArgs UiTestCommand(TEXT("Ceniza.UiTest"),
		TEXT("Sample screen of the interface. Usage: Ceniza.UiTest <Pieces|Modal|Close> [0|1|2] [Keyboard|Mouse|Gamepad]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunUiTest));
	FAutoConsoleCommandWithWorldAndArgs UiShotCommand(TEXT("Ceniza.UiShot"),
		TEXT("Screenshot with the interface. Usage: Ceniza.UiShot <file.png>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RunUiShot));
} // namespace

#endif
