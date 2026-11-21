#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "CenizaGameMode.generated.h"

class ACenizaDummy;

/**
 * Game mode of Ceniza y Luz: the player's character and controller (set in the project's GameMapsSettings).
 *
 * The character does not appear when the level loads: the screens come first and the character appears when the player
 * has chosen one (BeginSession), and goes away when the player leaves for the start screen (EndSession). A development
 * shortcut (-Character=Alba) starts the session at once. While a session runs, the practice dummy stands in front of the
 * character. In the combat arena map (L_Arena) the arena director runs the waves instead of the dummy.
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

	/** The player chose a character: spawns it and the practice dummy. */
	void BeginSession(APlayerController* Player);

	/** The player left the game: removes the character and the dummy. */
	void EndSession(APlayerController* Player);

	bool IsSessionActive() const { return bSessionActive; }

	/** True in the combat arena level (L_Arena). */
	bool IsArenaMap() const;

private:
	void StartArena(APawn& Hero);
	void PlaceDummy(const APawn& Hero);
	void RemoveDummy();

	TWeakObjectPtr<ACenizaDummy> Dummy;
	bool bSessionActive = false;
};
