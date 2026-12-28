#pragma once

#include "CoreMinimal.h"

#include "CenizaInputBindings.h"

/*
 * The rules of the menus' input: which device the player is using, what a key means in a menu and how a held direction repeats.
 * One focus for mouse, keyboard and gamepad; the game layer only feeds these with what arrives and with the clock.
 */
namespace Ceniza
{
	/** Smallest movement, in screen pixels, that counts as "the player is using the mouse". */
	inline constexpr float UiMouseMoveThreshold = 4.0f;
	/** A stick or trigger counts from this value on. */
	inline constexpr float UiAnalogThreshold = 0.25f;
	/** Seconds a direction is held before it repeats, and between repeats. */
	inline constexpr double UiRepeatDelay = 0.40;
	inline constexpr double UiRepeatInterval = 0.12;

	enum class EUiDevice : uint8
	{
		Keyboard,
		Mouse,
		Gamepad,
	};

	/** What a key asks of a menu. */
	enum class EUiCommand : uint8
	{
		None,
		Up,
		Down,
		Left,
		Right,
		/** Tab and Shift+Tab: through every item, one after another. */
		Next,
		Previous,
		Confirm,
		Back,
		Secondary,
		TabPrevious,
		TabNext,
		PageUp,
		PageDown,
	};

	/** True for the commands that repeat while the key or the stick is held. */
	CENIZALOGIC_API bool IsRepeatingCommand(EUiCommand Command);

	/**
	 * What an engine key means in a menu. Arrows, Tab, the d-pad, Enter, Space, Escape and the gamepad's buttons are fixed; the
	 * player's own movement keys move the focus too, whatever they are bound to.
	 */
	CENIZALOGIC_API EUiCommand GetUiCommand(const FString& KeyName, const FInputBindings& Bindings, bool bShift);

	/**
	 * The direction of a stick: the axis pushed further, once it passes the threshold; None below it. Y grows upwards, as the
	 * engine reports it.
	 */
	CENIZALOGIC_API EUiCommand GetStickCommand(float X, float Y);

	/**
	 * The active device and whether the mouse cursor shows. The cursor hides with the gamepad and with the keys that move the
	 * focus, and comes back when the mouse moves at least UiMouseMoveThreshold from where it was left.
	 */
	class CENIZALOGIC_API FUiDeviceState
	{
	public:
		EUiDevice Get() const { return Device; }

		bool IsCursorShown() const { return bCursorShown; }

		/** Every method returns true if the device or the cursor changed. Cursor is where the mouse pointer is now. */
		bool OnKey(bool bGamepadKey, bool bMovesFocus, const FVector2D& Cursor);
		bool OnAnalog(float Value, const FVector2D& Cursor);
		bool OnMouseMoved(const FVector2D& Cursor);
		bool OnMouseButton(const FVector2D& Cursor);

	private:
		bool Set(EUiDevice NewDevice, bool bNewCursorShown, const FVector2D& Cursor);

		EUiDevice Device = EUiDevice::Keyboard;
		bool bCursorShown = true;
		bool bHasAnchor = false;
		/** Where the pointer was when the mouse was last used, or left alone. */
		FVector2D Anchor = FVector2D::ZeroVector;
	};

	/** A held direction: it fires when pressed (the caller does that), then again after UiRepeatDelay, every UiRepeatInterval. */
	class CENIZALOGIC_API FUiRepeat
	{
	public:
		void Press(EUiCommand Command, double Now);
		/** Stops if Command is the one being held. */
		void Release(EUiCommand Command);
		void Reset() { Held = EUiCommand::None; }

		EUiCommand GetHeld() const { return Held; }

		/** The command to fire now, or None. At most one per call: a long frame never causes a burst. */
		EUiCommand Poll(double Now);

	private:
		EUiCommand Held = EUiCommand::None;
		double NextAt = 0.0;
	};
} // namespace Ceniza
