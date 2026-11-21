#pragma once

#include "CoreMinimal.h"

class SCenizaScreen;
class UCenizaSettingsSubsystem;
class UCenizaTextSubsystem;

/** What every screen needs: where the texts and the settings are. */
struct FCenizaUiContext
{
	UCenizaTextSubsystem* Texts = nullptr;
	UCenizaSettingsSubsystem* Settings = nullptr;

	/** A text of ST_Texts. */
	FText T(const TCHAR* Key) const;
	FText T(const char* Key) const { return T(ANSI_TO_TCHAR(Key)); }

	/** A text of ST_Texts with the player's keys put in. */
	FText Keys(const TCHAR* Key) const;
};

/** What the screens ask the host to do. Each one is set before a screen is built. */
struct FCenizaScreenActions
{
	TFunction<void()> NoticeAccepted;
	TFunction<void()> StartPressed;
	/** The practice arena entry of the start screen: next comes the choice of character. */
	TFunction<void()> ArenaPressed;
	/** The death screen's retry. */
	TFunction<void()> RetryPressed;
	TFunction<void()> OpenSettings;
	/** Asks for confirmation first. */
	TFunction<void()> QuitRequested;
	TFunction<void(FName)> CharacterChosen;
	TFunction<void()> SelectBack;
	TFunction<void()> Resume;
	/** Asks for confirmation first. */
	TFunction<void()> ToStartRequested;
	TFunction<void()> SettingsClosed;
	/** A yes/no question over the current screen. */
	TFunction<void(const FText& Message, const FText& Yes, const FText& No, TFunction<void()> OnYes)> Confirm;
	/** The text size changed: the host rescales the interface. */
	TFunction<void()> TextScaleChanged;
};

namespace CenizaScreens
{
	TSharedRef<SCenizaScreen> MakeNotice(const FCenizaUiContext& Context, const FCenizaScreenActions& Actions);

	/** bShowCorruptNotice: the settings file was damaged and the player has not been told yet. */
	TSharedRef<SCenizaScreen> MakeStart(const FCenizaUiContext& Context, const FCenizaScreenActions& Actions, bool bShowCorruptNotice);

	TSharedRef<SCenizaScreen> MakeSelect(const FCenizaUiContext& Context, const FCenizaScreenActions& Actions, FName CurrentCharacter);

	/** bByFocusLoss: the window lost the focus, so the pause explains it. */
	TSharedRef<SCenizaScreen> MakePause(const FCenizaUiContext& Context, const FCenizaScreenActions& Actions, bool bByFocusLoss);

	/** The defeat: the text says what happens next (bArena: the wave starts over) and Retry has the focus. */
	TSharedRef<SCenizaScreen> MakeDeath(const FCenizaUiContext& Context, const FCenizaScreenActions& Actions, bool bArena);

	/** A yes/no dialog. "No" has the focus and is also what Back does. */
	TSharedRef<SCenizaScreen> MakeConfirm(
		const FText& Message, const FText& Yes, const FText& No, TFunction<void()> OnYes, TFunction<void()> OnNo);
} // namespace CenizaScreens
