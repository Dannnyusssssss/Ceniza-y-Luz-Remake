#pragma once

#include "CoreMinimal.h"

#include "CenizaPlayerController.h"
#include "CenizaTextSubsystem.h"
#include "CenizaUiStyle.h"
#include "Engine/GameInstance.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

/* The pieces the files of the HUD share: the solid panel, the plain line of text and the texts. */
namespace CenizaHudParts
{
	/** Panel colour: dark and mostly solid, so the text keeps its contrast over any scene. */
	inline const FLinearColor HudPanel = FLinearColor(0.055f, 0.043f, 0.070f, 0.82f);

	/** The boss's panel: more solid, so its text keeps 4.5:1 even over a white scene. Its bar's empty part is near black. */
	inline const FLinearColor BossPanel = FLinearColor(0.055f, 0.043f, 0.070f, 0.94f);
	inline const FLinearColor BossTrack = FLinearColor(0.015f, 0.012f, 0.022f, 1.0f);

	inline TSharedRef<SWidget> Panel(const TSharedRef<SWidget>& Content, float PadX = 16.0f, float PadY = 10.0f)
	{
		return SNew(SBorder).BorderImage(CenizaUi::Solid()).BorderBackgroundColor(HudPanel).Padding(FMargin(PadX, PadY))[Content];
	}

	inline TSharedRef<SWidget> Label(TAttribute<FText> Text, int32 Size = CenizaUi::SmallSize, bool bBold = false)
	{
		return SNew(STextBlock).Text(Text).Font(CenizaUi::Font(Size, bBold)).ColorAndOpacity(CenizaUi::TextColor);
	}

	inline const UCenizaTextSubsystem* TextsOf(const ACenizaPlayerController& Controller)
	{
		const UGameInstance* Instance = Controller.GetGameInstance();
		return Instance ? Instance->GetSubsystem<UCenizaTextSubsystem>() : nullptr;
	}
} // namespace CenizaHudParts
