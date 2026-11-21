#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "CenizaSessionSubsystem.generated.h"

/**
 * What the player chose for this session, kept in the game instance. For now: the character (Alba by default).
 * The choice screen sets it with SetCharacterId. Non-Shipping builds also accept `-Character=Alba|Ciro` on the
 * command line, checked against DT_Characters (anything else is ignored with a warning); it also skips the menus.
 */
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

	/** True if a valid `-Character=` argument chose the character (non-Shipping builds only): the game then skips the menus. */
	bool WasCharacterForced() const { return bForcedByCommandLine; }

private:
	FName CharacterId;
	bool bForcedByCommandLine = false;
};
