#include "CenizaDebugOverlay.h"

#if !UE_BUILD_SHIPPING

#include "CenizaCombatSubsystem.h"
#include "CenizaDummy.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaPlayerController.h"
#include "CenizaTextSubsystem.h"
#include "CenizaUiStyle.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

using namespace Ceniza;

namespace
{
	/** Draw order: above the screens. */
	constexpr int32 OverlayZOrder = 100;
	/** How often the text is refreshed, in seconds: the panel does not rebuild its text every frame. */
	constexpr float RefreshSeconds = 0.25f;
	constexpr int32 OverlayFontSize = 16;

	const TCHAR* LocomotionName(ELocomotion Locomotion)
	{
		switch (Locomotion)
		{
			case ELocomotion::Idle:
				return TEXT("Idle");
			case ELocomotion::Walk:
				return TEXT("Walk");
			case ELocomotion::Run:
				return TEXT("Run");
			case ELocomotion::Dodge:
				return TEXT("Dodge");
			case ELocomotion::Attack1:
				return TEXT("Attack 1");
			case ELocomotion::Attack2:
				return TEXT("Attack 2");
			case ELocomotion::Attack3:
				return TEXT("Attack 3");
		}
		return TEXT("?");
	}

	const TCHAR* ComboPhaseName(EComboPhase Phase)
	{
		switch (Phase)
		{
			case EComboPhase::Idle:
				return TEXT("idle");
			case EComboPhase::Attacking:
				return TEXT("attacking");
			case EComboPhase::Recovery:
				return TEXT("recovery");
		}
		return TEXT("?");
	}

	const TCHAR* DodgePhaseName(EDodgePhase Phase)
	{
		switch (Phase)
		{
			case EDodgePhase::Ready:
				return TEXT("ready");
			case EDodgePhase::Dodging:
				return TEXT("rolling");
			case EDodgePhase::Cooldown:
				return TEXT("cooldown");
		}
		return TEXT("?");
	}
} // namespace

class SCenizaDebugPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaDebugPanel) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, ACenizaPlayerController* InController)
	{
		Controller = InController;
		ChildSlot[SNew(SBorder)
				.BorderImage(CenizaUi::Solid())
				.BorderBackgroundColor(CenizaUi::Color::Ink(0.82f))
				.Padding(FMargin(12.0f, 8.0f))[SAssignNew(Text, STextBlock)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", OverlayFontSize))
						.ColorAndOpacity(CenizaUi::Color::Cream())]];
		Refresh(0.0, 0.0f);
		RegisterActiveTimer(RefreshSeconds, FWidgetActiveTimerDelegate::CreateSP(this, &SCenizaDebugPanel::Refresh));
	}

private:
	EActiveTimerReturnType Refresh(double CurrentTime, float DeltaTime)
	{
		Text->SetText(FText::FromString(Compose()));
		return EActiveTimerReturnType::Continue;
	}

	FString Compose() const
	{
		FString Out;
		const UCenizaTextSubsystem* Texts = nullptr;
		if (const ACenizaPlayerController* PC = Controller.Get())
		{
			if (const UGameInstance* Instance = PC->GetGameInstance())
			{
				Texts = Instance->GetSubsystem<UCenizaTextSubsystem>();
			}
		}
		const auto Label = [Texts](const TCHAR* Key, const TCHAR* Fallback)
		{ return Texts && Texts->Has(FName(Key)) ? Texts->GetString(FName(Key)) : FString(Fallback); };
		const FString Yes = Label(TEXT("Settings.On"), TEXT("Yes"));
		const FString No = Label(TEXT("Settings.Off"), TEXT("No"));

		Out += Label(TEXT("Debug.Title"), TEXT("Debug")) + TEXT("\n");
		Out += FString::Printf(TEXT("%s: %.0f\n"), *Label(TEXT("Debug.Fps"), TEXT("FPS")), 1.0 / FMath::Max(FApp::GetDeltaTime(), 0.0001));

		const ACenizaPlayerController* PC = Controller.Get();
		const ACenizaPlayerCharacter* Hero = PC ? Cast<ACenizaPlayerCharacter>(PC->GetPawn()) : nullptr;
		if (Hero)
		{
			const FPlayerMotion& Motion = Hero->GetMotion();
			// Debug-only labels: this panel is not compiled into Shipping builds, so they are not in the String Table.
			Out += FString::Printf(TEXT("Character: %s\n"), *Hero->GetCharacterId().ToString());
			Out += FString::Printf(TEXT("State: %s\n"), LocomotionName(Hero->GetCurrentLocomotion()));
			Out += FString::Printf(TEXT("Dodge: %s   Combo: %s (swing %d)\n"), DodgePhaseName(Motion.GetDodge().GetPhase()),
				ComboPhaseName(Motion.GetCombo().GetPhase()), Motion.GetCombo().GetSwingId());
			Out += FString::Printf(TEXT("Invulnerable: %s\n"), Hero->IsInvulnerable() ? *Yes : *No);
		}
		else
		{
			Out += TEXT("Character: -\n");
		}

		const UWorld* World = PC ? PC->GetWorld() : nullptr;
		const UCenizaCombatSubsystem* Combat = World ? World->GetSubsystem<UCenizaCombatSubsystem>() : nullptr;
		if (const ACenizaDummy* Dummy = Combat ? Combat->GetFirstDummy() : nullptr)
		{
			Out += FString::Printf(TEXT("%s: %s %.0f / %.0f%s"), *Label(TEXT("Hud.DummyName"), TEXT("Dummy")),
				*Label(TEXT("Hud.Health"), TEXT("Health")), Dummy->GetLogic().GetHealth(), Dummy->GetParams().MaxHealth,
				Dummy->GetLogic().IsDown() ? TEXT(" (down)") : TEXT(""));
		}
		return Out;
	}

	TWeakObjectPtr<ACenizaPlayerController> Controller;
	TSharedPtr<STextBlock> Text;
};

FCenizaDebugOverlay::FCenizaDebugOverlay(ACenizaPlayerController& InController) : Controller(InController) {}

FCenizaDebugOverlay::~FCenizaDebugOverlay()
{
	Hide();
}

void FCenizaDebugOverlay::Toggle()
{
	if (IsVisible())
	{
		Hide();
		return;
	}
	if (!GEngine || !GEngine->GameViewport)
	{
		return;
	}
	// Top left, over everything; it never takes a click or the focus.
	TSharedRef<SWidget> Content = SNew(SBorder)
									  .BorderImage(CenizaUi::Solid())
									  .BorderBackgroundColor(FLinearColor::Transparent)
									  .HAlign(HAlign_Left)
									  .VAlign(VAlign_Top)
									  .Padding(FMargin(16.0f))
									  .Visibility(EVisibility::HitTestInvisible)[SNew(SCenizaDebugPanel, &Controller)];
	Panel = Content;
	GEngine->GameViewport->AddViewportWidgetContent(Content, OverlayZOrder);
}

void FCenizaDebugOverlay::Hide()
{
	if (Panel.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
	}
	Panel.Reset();
}

#endif // !UE_BUILD_SHIPPING
