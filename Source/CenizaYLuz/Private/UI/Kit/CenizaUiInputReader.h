#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"

#include "CenizaKit.h"

class FCenizaUiStack;

/**
 * Sees every input before the widgets. It keeps track of the device in use and, while a screen of the kit is open, turns
 * keys, buttons and sticks into its menu commands, repeats held directions with the game's own timing and makes sure the
 * focus is never lost. With no screen of the kit open it only watches, and offers each key to OnKeyDown first.
 */
class FCenizaUiInputReader : public IInputProcessor
{
public:
	FCenizaUiInputReader(const TSharedRef<FCenizaUiDevice>& InDevice, const TSharedRef<FCenizaUiStack>& InStack,
		UCenizaTextSubsystem* InTexts, UCenizaSettingsSubsystem* InSettings);

	/** Returns true to keep a key from the widgets (the screens not built with the kit). */
	TFunction<bool(const FKeyEvent&)> OnKeyDown;

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override;
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override;
	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual bool HandleMouseWheelOrGestureEvent(
		FSlateApplication& SlateApp, const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent) override;
	virtual const TCHAR* GetDebugName() const override { return TEXT("CenizaUiInputReader"); }

private:
	Ceniza::EUiCommand GetCommand(const FKeyEvent& Event) const;
	/** A stick moved into or out of a direction: the command fires and starts repeating. */
	void SetStick(Ceniza::EUiCommand& Held, Ceniza::EUiCommand Command, double Now);
	void Send(Ceniza::EUiCommand Command);
	void Report(bool bChanged);

	TSharedRef<FCenizaUiDevice> Device;
	TSharedRef<FCenizaUiStack> Stack;
	TWeakObjectPtr<UCenizaTextSubsystem> Texts;
	TWeakObjectPtr<UCenizaSettingsSubsystem> Settings;
	Ceniza::FUiRepeat Repeat;
	Ceniza::EUiCommand LeftStick = Ceniza::EUiCommand::None;
	Ceniza::EUiCommand RightStick = Ceniza::EUiCommand::None;
	float LeftX = 0.0f;
	float LeftY = 0.0f;
};
