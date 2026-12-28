#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"

#include "../UI/Kit/CenizaKit.h"

/**
 * In front of everything while a journey has the control: no press reaches the game or a menu, and confirming skips the card.
 * Releases and the camera (mouse movement, right stick) pass, so nothing stays held and the player may still look.
 */
class FCenizaTravelInput : public IInputProcessor
{
public:
	explicit FCenizaTravelInput(const TSharedRef<FCenizaUiDevice>& InDevice) : Device(InDevice) {}

	TFunction<void()> OnConfirm;

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& Event) override;
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& Event) override;
	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& Event) override;
	virtual bool HandleMouseWheelOrGestureEvent(
		FSlateApplication& SlateApp, const FPointerEvent& Wheel, const FPointerEvent* Gesture) override;
	virtual const TCHAR* GetDebugName() const override { return TEXT("CenizaTravelInput"); }

private:
	void Note(bool bGamepad, bool bMouse);

	TSharedRef<FCenizaUiDevice> Device;
};
