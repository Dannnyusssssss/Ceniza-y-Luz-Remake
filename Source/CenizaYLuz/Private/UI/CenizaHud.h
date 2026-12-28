#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

#include "CenizaBossSubsystem.h"
#include "CenizaLogicEvent.h"
#include "CenizaZoneSubsystem.h"

class ACenizaPlayerCharacter;
class ACenizaPlayerController;
class UCenizaArenaSubsystem;

/**
 * What the player sees while playing: the hearts (by quarters, also written in words), in a zone the sparks, what the interaction
 * key would do, the messages of what happens, what to do next and the abilities with their waits; in the arena the wave and the enemies
 * left and its notices; and with enemies about, the target lock (the key to press and who is held). Slate, in the style of the menus.
 * Everything is plain text on solid panels: it reads without sound and nothing flashes or fades (a notice just appears and goes away after
 * a few seconds). The widgets read the state each frame; nothing ticks by itself.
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
	UCenizaZoneSubsystem* GetZone() const;
	bool IsShown() const;
	class UCenizaTravelSubsystem* GetJourneys() const;
	/** The name of a zone (or the way to it) has the screen: the objective and the messages wait. */
	bool IsHeldByJourney() const;
	/** The whole HUD goes and comes back with a journey between zones (CenizaHudTravel.cpp). */
	TSharedRef<SWidget> WrapForJourney(const TSharedRef<SWidget>& Content);
	/** Enemies are about (arena or zone). */
	bool IsArenaOn() const;
	bool IsWaveOn() const;
	bool IsZoneOn() const;
	float GetScale() const;

	FText GetHeartsLabel() const;
	FText GetWaveText() const;
	FText GetSparksText() const;
	FText GetPromptText();
	EVisibility GetPromptVisibility() const;
	/** What to do next and the abilities (CenizaHudAdventure.cpp, like the rest of what a zone shows). */
	TSharedRef<SWidget> MakeObjectivePanel();
	TSharedRef<SWidget> MakeAbilityPanel();
	FText GetObjectiveText() const;
	FText GetAbilityWaitText(FName Ability) const;
	/** The boss's panel (CenizaHudBoss.cpp). */
	FCenizaBossHud GetBoss() const;
	float GetBossTop() const;
	void RefreshBossTexts();
	TSharedRef<SWidget> MakeBossPanel();
	TSharedRef<SWidget> MakeTopCentre(const TSharedRef<SWidget>& NoticeBox);
	/** Messages of the zone waiting to be shown become notices. */
	void TakeZoneMessages();
	FText GetNoticeText(int32 Index) const;
	EVisibility GetNoticeVisibility(int32 Index);
	/** The waves are on, or in a zone an enemy is close. */
	bool IsLockHintOn() const;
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
	/** The prompt's line, composed again only when what it says changes. */
	FCenizaZonePrompt ShownPrompt;
	FString ShownPromptKeys;
	bool bShownGamepad = false;
	FText PromptText;
	/** The lines of the boss's panel, composed again only when what they say changes. */
	FCenizaBossHud ShownBoss;
	FText BossLife;
	FText BossStage;
	FText BossState;
	FText BossWarning;
	bool bInstalled = false;
};
