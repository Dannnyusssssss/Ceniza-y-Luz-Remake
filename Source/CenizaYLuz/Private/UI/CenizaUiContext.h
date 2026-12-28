#pragma once

#include "CoreMinimal.h"

class UCenizaSettingsSubsystem;
class UCenizaTextSubsystem;

/** What the host of the screens needs to fill them: where the texts and the settings are. */
struct FCenizaUiContext
{
	UCenizaTextSubsystem* Texts = nullptr;
	UCenizaSettingsSubsystem* Settings = nullptr;

	/** A text of ST_Texts. */
	FText T(const TCHAR* Key) const;
	FText T(const char* Key) const { return T(ANSI_TO_TCHAR(Key)); }

	/** A text of ST_Texts with the player's keys put in. */
	FText Keys(const TCHAR* Key) const;

	/** A whole number as the texts write it. */
	FText Number(int64 Value) const;

	/** The line that says when the file was saved; empty if its date makes no sense. */
	FText SaveDate(const FString& SavePath) const;
};
