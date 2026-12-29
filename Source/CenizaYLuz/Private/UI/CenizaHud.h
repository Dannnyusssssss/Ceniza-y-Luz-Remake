#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

#include "CenizaBossSubsystem.h"
#include "CenizaHudRules.h"
#include "CenizaLogicEvent.h"
#include "CenizaNoticeQueue.h"
#include "CenizaZoneSubsystem.h"

#include "Kit/CenizaKit.h"

class ACenizaPlayerCharacter;
class ACenizaPlayerController;
class SBox;
class SCenizaHudRoot;
class UCenizaArenaSubsystem;
class UCenizaTextSubsystem;

/**
 * What the player sees while playing, straight over the scene: the life in heart pieces, the Sparks, what to do next, what the
 * interaction key would do, the messages of what happens, the abilities with their waits, the boss's lines and bar, the wave
 * of the arena and the target lock. Each part is there when it matters (Ceniza::FHudVisibility), unless "HUD always visible"
 * is on. Words go on veils, never in boxes; it reads without sound and nothing flashes. A widget asks once a frame
 * (Refresh); the words are written again only when what they say changes.
 */
class FCenizaHud : public TSharedFromThis<FCenizaHud>
{
public:
	FCenizaHud(ACenizaPlayerController& InController, const TSharedRef<FCenizaUiDevice>& InDevice);
	~FCenizaHud();

	/** Puts the HUD in the game window. False if there is no window. */
	bool Install();
	void Remove();

private:
	const ACenizaPlayerCharacter* GetHero() const;
	UCenizaArenaSubsystem* GetArena() const;
	UCenizaZoneSubsystem* GetZone() const;
	const UCenizaTextSubsystem* GetTexts() const;
	const Ceniza::FSettings* GetSettings() const;
	bool IsShown() const;
	class UCenizaTravelSubsystem* GetJourneys() const;
	/** The name of a zone (or the way to it) has the screen: the objective and the messages wait. */
	bool IsHeldByJourney() const;
	/** The whole HUD goes and comes back with a journey between zones (CenizaHudTravel.cpp). */
	TSharedRef<SWidget> WrapForJourney(const TSharedRef<SWidget>& Content);
	/** A wave is on, a boss is up or an enemy is close. */
	bool IsFightOn() const;
	bool IsWaveOn() const;

	/** One look at the game: what shows, how strongly and with which words. Size is the screen, in design pixels. */
	void Refresh(const FVector2f& Size, float DeltaSeconds);
	void RefreshVitals(double Now);
	/** The words that carry the player's keys are written again. */
	void RefreshKeyTexts();
	FText MakeHeartsLabel() const;
	void RefreshWave();

	/** CenizaHudLayout.cpp: the widgets, built again when the text size changes. */
	void Build();
	TSharedRef<SWidget> MakeVitals();
	TSharedRef<SWidget> MakeTopRight();
	TSharedRef<SWidget> MakeNotices();
	TSharedRef<SWidget> MakePrompt();
	TSharedRef<SWidget> MakeAbilities();
	TSharedRef<SWidget> MakeLock();

	/** CenizaHudCombat.cpp: the charges of Light and the counter-attack. */
	void RefreshCombat(double Now);
	TSharedRef<SWidget> MakeCharges();
	TSharedRef<SWidget> MakeCounter();

	/** CenizaHudAdventure.cpp: what a zone shows. */
	void RefreshZone();
	void RefreshPrompt();
	void RefreshObjective(FName Key);
	void RefreshAbilities();
	/** Messages of the zone waiting to be shown become notices. */
	void TakeZoneMessages();

	/** CenizaHudBoss.cpp. */
	FCenizaBossHud GetBoss() const;
	void RefreshBossTexts();
	TSharedRef<SWidget> MakeBossPanel();
	/** Where the boss's block and the messages start, so that nothing lands on anything else. */
	float GetBossTop() const;
	float GetNoticeTop() const;

	void OnArenaEvent(const Ceniza::FLogicEvent& Event);
	void AddNotice(const FText& Text, double Seconds);
	void BindArena();

	/** An ability on the HUD: what was last written about it. */
	struct FAbilityLine
	{
		FName Id;
		const TCHAR* NameKey = TEXT("");
		FText Name;
		FText Wait;
		float Fraction = 0.0f;
		/** Seconds written, 0 when ready. */
		int32 Seconds = INDEX_NONE;
		bool bShown = false;
	};

	ACenizaPlayerController& Controller;
	FCenizaKit Kit;
	TSharedPtr<SCenizaHudRoot> Root;
	TSharedPtr<SWidget> Vitals;
	TSharedPtr<SWidget> SparksBox;
	TSharedPtr<SWidget> ObjectiveBox;
	TSharedPtr<SBox> PromptIcon;
	TWeakObjectPtr<UCenizaArenaSubsystem> BoundArena;
	Ceniza::FNoticeQueue Notices;
	Ceniza::FHudVisibility Visibility;
	FVector2f Screen = FVector2f(1920.0f, 1080.0f);

	FText HeartsLabel;
	float LastPieceScale = 1.0f;
	bool bLowLife = false;
	int32 ShownQuarters = INDEX_NONE;
	int32 ShownMaxQuarters = INDEX_NONE;
	FText SparksText;
	FText SparksLabel;
	int32 ShownSparks = INDEX_NONE;
	FText ObjectiveText;
	FName ShownObjective;
	FText WaveText;
	int32 ShownWave = INDEX_NONE;
	int32 ShownEnemies = INDEX_NONE;
	/** The prompt's line, composed again only when what it says changes. */
	FCenizaZonePrompt ShownPrompt;
	FText PromptText;
	FText PromptLabel;
	FAbilityLine Abilities[2];
	/** The diamonds beside the dial of the Pulse, and the pulse of a shot with no charge. */
	Ceniza::FChargePips Pips;
	Ceniza::FDryShotCue DryCue;
	float DryStrength = 0.0f;
	/** Time left to the counter-attack, 1 to 0; 0 with none. */
	float CounterShare = 0.0f;
	FText ChargesLabel;
	FText LockName;
	FName ShownLock;
	FText LockHint;
	bool bLockHint = false;
	/** The lines of the boss's block, composed again only when what they say changes. */
	FCenizaBossHud Boss;
	FCenizaBossHud ShownBoss;
	FText BossLife;
	FText BossUnderBar;
	FLinearColor BossLineColor = FLinearColor::White;

	Ceniza::EUiDevice ShownDevice = Ceniza::EUiDevice::Keyboard;
	/** The player's keys may have changed (a menu was up, or the device): their words are written again. */
	bool bKeysStale = true;
	bool bWasPaused = false;
	bool bInstalled = false;
};
