#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "CenizaInputBindings.h"

#include "CenizaTextSubsystem.generated.h"

class UStringTable;

/**
 * The game's texts: reads ST_Texts (the String Table imported from Data/Texts.csv) and puts the player's current keys into
 * the texts that show them (`{Key}`, `{Key2}`...). It is the one place screens ask for text, so a missing key is logged once
 * and shown as its name instead of as an empty line.
 */
UCLASS()
class CENIZAYLUZ_API UCenizaTextSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** The text for a key of ST_Texts, as it is in the table (markers untouched). */
	FText Get(const FName Key) const;

	/** Same, as a plain string; empty (with a warning) if the key does not exist. */
	FString GetString(const FName Key) const;

	/** True if ST_Texts has the key. */
	bool Has(const FName Key) const;

	/** The text with the player's keys put in (see Ceniza::FormatKeyHint). Texts with no markers come back as they are. */
	FText GetWithKeys(const FName Key) const;

	/** What the player sees for an engine key name: a `Key.<Name>` text if the table has one, else the engine's own name. */
	FString GetKeyLabel(const FString& EngineKeyName) const;

	/** The text with `{Name}` markers replaced (for example `{Action}`). */
	FText GetWithMarkers(const FName Key, const FString& MarkerName, const FString& MarkerValue) const;

	/** Whether key hints name gamepad buttons (true) or keyboard and mouse keys (false). Screens set it from the last input they saw. */
	void SetUsingGamepad(bool bInUsingGamepad) { bUsingGamepad = bInUsingGamepad; }

	bool IsUsingGamepad() const { return bUsingGamepad; }

	/** Table asset path (also used by the data tests). */
	static const TCHAR* GetTablePath();

private:
	const Ceniza::FInputBindings& CurrentBindings() const;

	UPROPERTY(Transient)
	TObjectPtr<UStringTable> Table;

	bool bUsingGamepad = false;
};
