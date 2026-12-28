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

	/** Asked before the screens: true if it used the key (the pause key over a menu). */
	TFunction<bool(const FKeyEvent&)> OnKeyDown;

	/**
	 * Asked before anything else, with true for a new press (a key, a button or a click) and false for the rest (a repeat, a
	 * stick, the wheel). Returning true swallows the input.
	 */
	TFunction<bool(bool bPress)> Gate;

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override;
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override;
	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual bool HandleMouseWheelOrGestureEvent(
		FSlateApplication& SlateApp, const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent) override;
	virtual const TCHAR* GetDebugName() const override { return TEXT("CenizaUiInputReader"); }

private:
	Ceniza::EUiCommand GetCommand(const FKeyEvent& Event) const;
	/** A stick moved into or out of a direction: the command fires and starts repeating. */
	void SetStick(Ceniza::EUiCommand& Held, Ceniza::EUiCommand Command, double Now);
	void Send(Ceniza::EUiCommand Command);
	void Report(bool bChanged);
	bool UseMouseButton(const FKey& Button) const;

	TSharedRef<FCenizaUiDevice> Device;
	TSharedRef<FCenizaUiStack> Stack;
	TWeakObjectPtr<UCenizaTextSubsystem> Texts;
	TWeakObjectPtr<UCenizaSettingsSubsystem> Settings;
	Ceniza::FUiRepeat Repeat;
	/** Keys whose press was used here: their system repeats reach nobody, even once that screen is gone. */
	TArray<FKey, TInlineAllocator<4>> Used;
	Ceniza::EUiCommand LeftStick = Ceniza::EUiCommand::None;
	Ceniza::EUiCommand RightStick = Ceniza::EUiCommand::None;
	float LeftX = 0.0f;
	float LeftY = 0.0f;
};
