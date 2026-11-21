#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

#include "CenizaLogicEvent.h"

class ACenizaPlayerCharacter;
class ACenizaPlayerController;
class UCenizaArenaSubsystem;

/**
 * What the player sees while playing: the hearts (by quarters, also written in words), the wave and the enemies left, the notices of
 * the arena (a wave starts, a wave is cleared, the arena is done) and the target lock (the key to press and who is held). Slate,
 * in the style of the menus. Everything is plain text on solid panels: it reads without sound and nothing flashes or fades (a
 * notice just appears and goes away after a few seconds). The widgets read the state each frame; nothing ticks by itself.
 */
class FCenizaHud : public TSharedFromThis<FCenizaHud>
{
public:
	explicit FCenizaHud(ACenizaPlayerController& InController);
	~FCenizaHud();

	/** Puts the HUD in the game window. False if there is no window. */
	bool Install();
	void Remove();

private:
	const ACenizaPlayerCharacter* GetHero() const;
	UCenizaArenaSubsystem* GetArena() const;
	bool IsShown() const;
	bool IsArenaOn() const;
	float GetScale() const;

	FText GetHeartsLabel() const;
	FText GetWaveText() const;
	FText GetNoticeText(int32 Index) const;
	EVisibility GetNoticeVisibility(int32 Index);
	FText GetLockHint() const;
	FText GetLockName() const;
	EVisibility GetLockNameVisibility() const;

	void OnArenaEvent(const Ceniza::FLogicEvent& Event);
	void AddNotice(const FText& Text, double Seconds);
	void BindArena();

	struct FNotice
	{
		FText Text;
		double Expires = 0.0;
	};

	ACenizaPlayerController& Controller;
	TSharedPtr<SWidget> Root;
	TWeakObjectPtr<UCenizaArenaSubsystem> BoundArena;
	TArray<FNotice> Notices;
	bool bInstalled = false;
};
