#include "CenizaTravelSubsystem.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaArenaSubsystem.h"
#include "CenizaBossSubsystem.h"
#include "CenizaEnemyActor.h"
#include "CenizaObjectives.h"
#include "CenizaPlayerController.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"

#include "../UI/Travel/SCenizaTravelLayer.h"
#include "../UI/Travel/SCenizaZoneBanner.h"

using namespace Ceniza;

/* What a journey puts on screen: the card under the ink, and the name of the zone once the player is back. */

namespace
{
	/** Draw order: the name of the zone over the HUD and under the menus; the journey over everything of the game. */
	constexpr int32 BannerZOrder = 6;
	constexpr int32 LayerZOrder = 100;
	/** An objective longer than this is not put on the card. */
	constexpr int32 CardObjectiveLength = 40;

	UGameViewportClient* Viewport()
	{
		return GEngine && FSlateApplication::IsInitialized() ? GEngine->GameViewport.Get() : nullptr;
	}
} // namespace

void UCenizaTravelSubsystem::WatchBanner()
{
	if (!Timeline.IsBannerUp())
	{
		RemoveBanner();
		return;
	}
	if (!Banner.IsValid())
	{
		ShowBanner();
	}
	const ACenizaPlayerController* Controller = GetController();
	UWorld* World = Controller ? Controller->GetWorld() : nullptr;
	bool bBusy = Controller && !Controller->IsGameplayActive();
	if (World && !bBusy)
	{
		const UCenizaBossSubsystem* Boss = World->GetSubsystem<UCenizaBossSubsystem>();
		bBusy = Boss && Boss->GetHud().bShown;
		if (const UCenizaArenaSubsystem* Arena = World->GetSubsystem<UCenizaArenaSubsystem>())
		{
			Arena->ForEachActiveEnemy([&bBusy](ACenizaEnemy& Enemy) { bBusy |= Enemy.GetLogic().IsAlerted(); });
		}
	}
	if (bBusy)
	{
		Timeline.DismissBanner();
	}
}

FCenizaKit UCenizaTravelSubsystem::MakeKit() const
{
	FCenizaKit Kit;
	UGameInstance* Instance = GetGameInstance();
	Kit.Texts = Instance->GetSubsystem<UCenizaTextSubsystem>();
	Kit.Settings = Instance->GetSubsystem<UCenizaSettingsSubsystem>();
	Kit.Device = Device;
	if (const UCenizaSettingsSubsystem* Settings = Kit.Settings.Get())
	{
		Kit.TextSize = Settings->GetSettings().TextSize;
		Kit.bReduceMotion = Settings->IsReduceMotion();
	}
#if !UE_BUILD_SHIPPING
	if (DebugTextSize != INDEX_NONE)
	{
		Kit.TextSize = static_cast<ETextSize>(FMath::Clamp(DebugTextSize, 0, 2));
	}
#endif
	return Kit;
}

FText UCenizaTravelSubsystem::ZoneName(FName Zone) const
{
	const UCenizaTextSubsystem* Texts = GetGameInstance()->GetSubsystem<UCenizaTextSubsystem>();
	UCenizaAdventureSubsystem* Adventure = GetGameInstance()->GetSubsystem<UCenizaAdventureSubsystem>();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FZoneDef* Def = Catalog ? Catalog->FindZone(Zone) : nullptr;
	return Texts && Def ? Texts->Get(Def->NameKey) : FText::FromName(Zone);
}

FText UCenizaTravelSubsystem::ZonePhrase(FName Zone, EPlaceForm Form) const
{
	const UCenizaTextSubsystem* Texts = GetGameInstance()->GetSubsystem<UCenizaTextSubsystem>();
	UCenizaAdventureSubsystem* Adventure = GetGameInstance()->GetSubsystem<UCenizaAdventureSubsystem>();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FZoneDef* Def = Catalog ? Catalog->FindZone(Zone) : nullptr;
	return Texts && Def ? Texts->Get(PlaceFormKey(Def->NameKey, Form)) : FText::FromName(Zone);
}

FCenizaTravelCardText UCenizaTravelSubsystem::MakeCard(ETravelKind Kind, const FTrip& ForTrip) const
{
	FCenizaTravelCardText Card;
	Card.Zone = ForTrip.ToZone;
	if (ForTrip.Target != ETarget::Zone)
	{
		return Card;
	}
	Card.Destination = ZoneName(ForTrip.ToZone);
	if (!ForTrip.FromZone.IsNone() && ForTrip.FromZone != ForTrip.ToZone)
	{
		Card.Origin = ZoneName(ForTrip.FromZone);
	}
	const UCenizaTextSubsystem* Texts = GetGameInstance()->GetSubsystem<UCenizaTextSubsystem>();
	UCenizaAdventureSubsystem* Adventure = GetGameInstance()->GetSubsystem<UCenizaAdventureSubsystem>();
	if (Texts && Adventure && Adventure->IsActive())
	{
		const FName Key = CurrentObjective(Adventure->GetProgress());
		const FName Short(*(Key.ToString() + TEXT(".Short")));
		if (!Key.IsNone() && Texts->Has(Short))
		{
			Card.Objective = Texts->GetWithKeys(Short);
		}
		else if (!Key.IsNone() && Texts->GetWithKeys(Key).ToString().Len() <= CardObjectiveLength)
		{
			Card.Objective = Texts->GetWithKeys(Key);
		}
	}
	return Card;
}

void UCenizaTravelSubsystem::ShowLayer(const FCenizaTravelCardText& Card)
{
	RemoveLayer();
	UGameViewportClient* Window = Viewport();
	if (!Window)
	{
		return;
	}
	Device = MakeShared<FCenizaUiDevice>();
	const UCenizaTextSubsystem* Texts = GetGameInstance()->GetSubsystem<UCenizaTextSubsystem>();
	if (Texts && Texts->IsUsingGamepad())
	{
		Device->State.OnKey(true, true, FVector2D::ZeroVector);
	}
	const TWeakObjectPtr<UCenizaTravelSubsystem> Self(this);
	const auto Read = [Self](double (FTravelTimeline::*Value)() const)
	{
		return TAttribute<float>::CreateLambda(
			[Self, Value]() { return Self.IsValid() ? static_cast<float>((Self->Timeline.*Value)()) : 0.0f; });
	};
	Layer = SNew(SCenizaTravelLayer, MakeKit(), Card)
				.Cover(Read(&FTravelTimeline::GetCoverAlpha))
				.CardAlpha(Read(&FTravelTimeline::GetCardAlpha))
				.Thread(Read(&FTravelTimeline::GetThreadProgress))
				.CanSkip_Lambda([Self]() { return Self.IsValid() && Self->Timeline.CanSkip(); })
				.Failed_Lambda([Self]() { return Self.IsValid() && Self->Timeline.HasFailed(); });
	Window->AddViewportWidgetContent(Layer.ToSharedRef(), LayerZOrder);
}

void UCenizaTravelSubsystem::RemoveLayer()
{
	if (!Layer.IsValid())
	{
		return;
	}
	if (UGameViewportClient* Window = Viewport())
	{
		Window->RemoveViewportWidgetContent(Layer.ToSharedRef());
	}
	Layer.Reset();
}

void UCenizaTravelSubsystem::ShowBanner(bool bHeld)
{
	UGameViewportClient* Window = Viewport();
	const UCenizaTextSubsystem* Texts = GetGameInstance()->GetSubsystem<UCenizaTextSubsystem>();
	if (!Window || !Texts)
	{
		return;
	}
	const TWeakObjectPtr<UCenizaTravelSubsystem> Self(this);
	const FName Subtitle(*FString::Printf(TEXT("Zone.%s.Subtitle"), *Trip.ToZone.ToString()));
	Banner = SNew(SCenizaZoneBanner, MakeKit())
				 .Zone(Trip.ToZone)
				 .Name(ZoneName(Trip.ToZone))
				 .Subtitle(Texts->Has(Subtitle) ? Texts->Get(Subtitle) : FText::GetEmpty())
				 .Alpha_Lambda([Self, bHeld]()
					 { return bHeld ? 1.0f : (Self.IsValid() ? static_cast<float>(Self->Timeline.GetBannerAlpha()) : 0.0f); })
				 .Growth_Lambda(
					 [Self, bHeld]() { return bHeld || !Self.IsValid() ? 1.0f : static_cast<float>(Self->Timeline.GetBannerGrowth()); });
	Window->AddViewportWidgetContent(Banner.ToSharedRef(), BannerZOrder);
}

void UCenizaTravelSubsystem::RemoveBanner()
{
	if (!Banner.IsValid())
	{
		return;
	}
	if (UGameViewportClient* Window = Viewport())
	{
		Window->RemoveViewportWidgetContent(Banner.ToSharedRef());
	}
	Banner.Reset();
}
