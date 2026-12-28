#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "CenizaInputBindings.h"

#include "CenizaKit.h"

class SBox;

/** What the menus themselves ask for, with fixed keys. The order is the order of the action bar. */
enum class ECenizaPrompt : uint8
{
	Confirm,
	Secondary,
	Tabs,
	/** Turning a model: Q and E, or the right stick. */
	Turn,
	Back,
	/** Not a menu action: the player's key for something in the game. */
	Game,
};

/**
 * The key or button for an action, drawn for the device in use: a key cap, a mouse or a gamepad button (generic drawings,
 * the letters written by the game). It redraws when the device changes, and always takes the room of its widest drawing so
 * nothing around it moves.
 */
class SCenizaActionIcon : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaActionIcon) : _Prompt(ECenizaPrompt::Confirm), _Action(Ceniza::EGameAction::Interact), _OverScene(false) {}
	SLATE_ARGUMENT(ECenizaPrompt, Prompt)
	/** With ECenizaPrompt::Game: whose key, as the player has bound it. */
	SLATE_ARGUMENT(Ceniza::EGameAction, Action)
	/** Straight over the scene: a drawing with no fill of its own gets a Tinta ring. */
	SLATE_ARGUMENT(bool, OverScene)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

private:
	/** The engine key names shown for a device: one, or two for the pair of tab buttons. */
	TArray<FString, TInlineAllocator<2>> GetKeys(Ceniza::EUiDevice Device) const;
	TSharedRef<SWidget> MakeDrawing(const FString& KeyName) const;
	float GetWidth(Ceniza::EUiDevice Device) const;
	float GetHeight() const;
	float GetDrawingWidth(const FString& KeyName) const;
	void Rebuild();

	FCenizaKit Kit;
	ECenizaPrompt Prompt = ECenizaPrompt::Confirm;
	Ceniza::EGameAction Action = Ceniza::EGameAction::Interact;
	bool bOverScene = false;
	TSharedPtr<SBox> Holder;
};
