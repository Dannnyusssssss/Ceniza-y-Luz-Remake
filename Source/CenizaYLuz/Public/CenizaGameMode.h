#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "CenizaGameMode.generated.h"

class ACenizaDummy;

/**
 * Game mode of Ceniza y Luz: the player's character and controller (set in the project's GameMapsSettings).
 *
 * The character does not appear in a level opened for the menus: the screens come first, and choosing what to play opens
 * a level where the character appears at once (the session entry says so). A development shortcut (-Character=Alba) does
 * the same. In a zone of the adventure the zone subsystem gives behaviour to the map, and the practice dummy stands on
 * its point; in the look test map the dummy stands in front of the character; in the combat arena map (L_Arena) the arena
 * director runs the waves instead.
 */
UCLASS()
class CENIZAYLUZ_API ACenizaGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACenizaGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;
	virtual void RestartPlayer(AController* NewPlayer) override;

	bool IsSessionActive() const { return bSessionActive; }

	/** True in the combat arena level (L_Arena). */
	bool IsArenaMap() const;

private:
	void StartArena(APawn& Hero);
	void PlaceDummy(const APawn& Hero);
	/** In a zone: the dummy stands on the map's point for it, if the zone has one. */
	void PlaceZoneDummy();
	void SpawnDummy(const FTransform& Place);

	TWeakObjectPtr<ACenizaDummy> Dummy;
	bool bSessionActive = false;
};
