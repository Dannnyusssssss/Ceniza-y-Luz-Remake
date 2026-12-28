#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "CenizaSessionSubsystem.generated.h"

/**
 * What the player chose for this session, kept in the game instance. For now: the character (Alba by default).
 * The choice screen sets it with SetCharacterId. Non-Shipping builds also accept `-Character=Alba|Ciro` on the
 * command line, checked against DT_Characters (anything else is ignored with a warning); it also skips the menus.
 */
/** How the level that is loading should start. Set before a level change; read by the game mode and the controller there. */
enum class ECenizaEntry : uint8
{
	/** Normal: the notice, the start screen, the choice. */
	Menus,
	/** Back from the arena: the start screen (the notice was already read). */
	StartScreen,
	/** Into the arena: the character is chosen, the game starts at once. */
	Arena,
	/** Into a zone of the adventure (new game, continued, through an exit): the game starts at once. */
	Adventure,
};

UCLASS()
class CENIZAYLUZ_API UCenizaSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Row name of the chosen character in DT_Characters. */
	FName GetCharacterId() const { return CharacterId; }

	/** Chooses a character. False (and no change) if the id is not in DT_Characters. */
	bool SetCharacterId(FName NewCharacterId);

	ECenizaEntry GetEntry() const { return Entry; }

	/** What the next level should do at its start (the arena from the menu, the start screen when leaving it). */
	void SetEntry(ECenizaEntry NewEntry) { Entry = NewEntry; }

	/** True the first time it is asked in this run of the game: the short opening with the logotype plays once per start. */
	bool TakeBootIntro() { return !bBootIntroTaken && (bBootIntroTaken = true); }

	/** True if a valid `-Character=` argument chose the character (non-Shipping builds only): the game then skips the menus. */
	bool WasCharacterForced() const { return bForcedByCommandLine; }

private:
	FName CharacterId;
	ECenizaEntry Entry = ECenizaEntry::Menus;
	bool bForcedByCommandLine = false;
	bool bBootIntroTaken = false;
};
