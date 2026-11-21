#pragma once

#include "CoreMinimal.h"

// Development tool: it does not exist in Shipping builds.
#if !UE_BUILD_SHIPPING

class ACenizaPlayerController;
class SWidget;

/**
 * Small panel in the corner with what a developer needs to see while testing: frames per second, the character, what it is doing
 * (movement, roll, combo), whether it is invulnerable and the practice dummy's health. It is switched on and off with the
 * debug key (F3) or the console command Ceniza.Overlay. It only looks at the game: it never changes it.
 */
class FCenizaDebugOverlay
{
public:
	explicit FCenizaDebugOverlay(ACenizaPlayerController& InController);
	~FCenizaDebugOverlay();

	void Toggle();

	void Hide();

	bool IsVisible() const { return Panel.IsValid(); }

private:
	ACenizaPlayerController& Controller;
	TSharedPtr<SWidget> Panel;
};

#endif // !UE_BUILD_SHIPPING
