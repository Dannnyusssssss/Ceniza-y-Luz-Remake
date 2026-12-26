#include "CenizaScreenHost.h"

#include "CenizaAdventureScreens.h"
#include "CenizaAdventureSubsystem.h"
#include "CenizaPlayerController.h"
#include "CenizaProgress.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "SCenizaScreen.h"

using namespace Ceniza;

/*
 * The screens of the adventure over the game: conversations, signs, the shop and the inventory. The host keeps which one
 * is open and where it is; CenizaAdventureScreens draws it. The controller keeps the game paused while one is up.
 */

namespace
{
	bool IsBoundTo(const FCenizaUiContext& Context, EGameAction Action, const FKey& Key)
	{
		if (!Context.Settings)
		{
			return false;
		}
		const FString Name = Key.GetFName().ToString();
		for (const FString& Slot : Context.Settings->GetSettings().Bindings.Get(Action).Slots)
		{
			if (!Slot.IsEmpty() && Slot == Name)
			{
				return true;
			}
		}
		return false;
	}

	FText Numbered(const FCenizaUiContext& Context, const TCHAR* Key, int32 First)
	{
		return FText::Format(Context.T(Key), FText::AsNumber(First));
	}

	FText Numbered(const FCenizaUiContext& Context, const TCHAR* Key, int32 First, int32 Second)
	{
		return FText::Format(Context.T(Key), FText::AsNumber(First), FText::AsNumber(Second));
	}

	const TCHAR* ShopReasonKey(EShopStatus Status)
	{
		switch (Status)
		{
			case EShopStatus::SoldOut:
				return TEXT("Shop.Reason.SoldOut");
			case EShopStatus::NotEnoughSparks:
				return TEXT("Shop.Reason.Sparks");
			default:
				return TEXT("Shop.Reason.Limit");
		}
	}
} // namespace

UCenizaZoneSubsystem* FCenizaScreenHost::GetZone() const
{
	const UWorld* World = Controller.GetWorld();
	UCenizaZoneSubsystem* Zone = World ? World->GetSubsystem<UCenizaZoneSubsystem>() : nullptr;
	return Zone && Zone->IsReady() ? Zone : nullptr;
}

UCenizaAdventureSubsystem* FCenizaScreenHost::GetAdventure() const
{
	const UGameInstance* Instance = Controller.GetGameInstance();
	return Instance ? Instance->GetSubsystem<UCenizaAdventureSubsystem>() : nullptr;
}

void FCenizaScreenHost::OpenPanel(const FCenizaZonePanelRequest& Request)
{
	if (!Flow.OpenPanel())
	{
		return;
	}
	Panel = Request;
	Talk.Start(Panel.Lines);
	switch (Panel.Kind)
	{
		case ECenizaZonePanel::Dialogue:
			PanelView = EPanelView::Dialogue;
			break;
		case ECenizaZonePanel::Shop:
			PanelView = EPanelView::Shop;
			break;
		default:
			PanelView = EPanelView::Sign;
			break;
	}
	PanelFeedback = FText::GetEmpty();
	PanelFocus = 0;
	Controller.OnPanelChanged();
	Show();
}

void FCenizaScreenHost::OpenInventory()
{
	if (!GetZone() || !Flow.OpenPanel())
	{
		return;
	}
	PanelView = EPanelView::Inventory;
	PanelFeedback = FText::GetEmpty();
	Controller.OnPanelChanged();
	Show();
}

void FCenizaScreenHost::ClosePanel()
{
	if (!Flow.ClosePanel())
	{
		return;
	}
	PanelView = EPanelView::None;
	Show();
	Controller.OnPanelChanged();
}

void FCenizaScreenHost::NextLine()
{
	if (Talk.Advance())
	{
		Show();
	}
	else if (Panel.bOpensShop)
	{
		PanelView = EPanelView::Shop;
		Show();
	}
	else
	{
		ClosePanel();
	}
}

bool FCenizaScreenHost::HandlePanelKey(const FKey& Key)
{
	const FCenizaUiContext Context = MakeContext();
	if (PanelView == EPanelView::Dialogue && IsBoundTo(Context, EGameAction::Interact, Key))
	{
		NextLine();
		return true;
	}
	if ((PanelView == EPanelView::Sign && IsBoundTo(Context, EGameAction::Interact, Key)) ||
		(PanelView == EPanelView::Inventory && IsBoundTo(Context, EGameAction::Inventory, Key)))
	{
		ClosePanel();
		return true;
	}
	return false;
}

void FCenizaScreenHost::BuyLine(int32 Index)
{
	UCenizaZoneSubsystem* Zone = GetZone();
	if (!Zone || !Offers.IsValidIndex(Index))
	{
		return;
	}
	const FCenizaUiContext Context = MakeContext();
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FItemDef* Item = Catalog ? Catalog->FindItem(Offers[Index].Item) : nullptr;
	const FText Name = Item && Context.Texts ? Context.Texts->Get(Item->NameKey) : FText::GetEmpty();
	const EShopStatus Status = Zone->BuyEntry(Offers[Index].Entry);
	PanelFeedback = Status == EShopStatus::Ok ? FText::Format(Context.T("Shop.Bought"), Name) : Context.T(ShopReasonKey(Status));
	PanelFocus = Index;
	Show();
}

void FCenizaScreenHost::SellPotion()
{
	UCenizaZoneSubsystem* Zone = GetZone();
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FItemDef* Potion = Catalog ? Catalog->FindItemOfType(EItemType::Potion) : nullptr;
	if (!Zone || !Potion)
	{
		return;
	}
	const bool bSold = Zone->SellOne(Potion->Id);
	PanelFeedback = MakeContext().T(bSold ? TEXT("Shop.Sold") : TEXT("Shop.NoSell"));
	PanelFocus = Offers.Num();
	Show();
}

void FCenizaScreenHost::Drink()
{
	UCenizaZoneSubsystem* Zone = GetZone();
	if (!Zone)
	{
		return;
	}
	const FName Said = Zone->DrinkPotion();
	const FCenizaUiContext Context = MakeContext();
	PanelFeedback = Context.Texts && !Said.IsNone() ? Context.Texts->Get(Said) : FText::GetEmpty();
	Show();
}

FCenizaShopView FCenizaScreenHost::MakeShopView(const FCenizaUiContext& Context)
{
	FCenizaShopView View;
	const UCenizaZoneSubsystem* Zone = GetZone();
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	if (!Zone || !Catalog || !Context.Texts)
	{
		return View;
	}
	Zone->GetOffers(Panel.Who, Offers);
	View.Sparks = Numbered(Context, TEXT("Shop.Sparks"), Zone->GetSparks());
	for (const FShopOffer& Offer : Offers)
	{
		const FItemDef* Item = Catalog->FindItem(Offer.Item);
		FCenizaShopLine& Line = View.Lines.AddDefaulted_GetRef();
		if (Item)
		{
			Line.Name = Context.Texts->Get(Item->NameKey);
			Line.Description = Context.Texts->Get(Item->DescriptionKey);
		}
		Line.Price = Numbered(Context, TEXT("Shop.Price"), Offer.Price);
		if (Offer.Status != EShopStatus::Ok)
		{
			Line.Reason = Context.T(ShopReasonKey(Offer.Status));
		}
	}
	const FItemDef* Potion = Catalog->FindItemOfType(EItemType::Potion);
	const bool bHasPotion = Potion && Adventure->GetProgress().Inventory.Count(Potion->Id) > 0;
	View.Sell = bHasPotion ? Numbered(Context, TEXT("Shop.Sell"), SellPrice(*Catalog, Potion->Id)) : Context.T("Shop.NoSell");
	View.Feedback = PanelFeedback;
	View.Focus = PanelFocus;
	return View;
}

FCenizaInventoryView FCenizaScreenHost::MakeInventoryView(const FCenizaUiContext& Context)
{
	FCenizaInventoryView View;
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	if (!Catalog || !Context.Texts)
	{
		return View;
	}
	const FProgress& Progress = Adventure->GetProgress();
	const auto Count = [&Progress, Catalog](EItemType Type)
	{
		const FItemDef* Item = Catalog->FindItemOfType(Type);
		return Item ? Progress.Inventory.Count(Item->Id) : 0;
	};
	View.Lines.Add(Numbered(Context, TEXT("Inventory.Sparks"), GetSparks(Progress, *Catalog)));
	View.Lines.Add(Numbered(Context, TEXT("Inventory.Hearts"), MaxHearts(Progress, *Catalog)));
	const int32 PerHeart = FMath::Max(Catalog->Economy.FragmentsPerHeart, 1);
	View.Lines.Add(Numbered(Context, TEXT("Inventory.Fragments"), Count(EItemType::HeartFragment) % PerHeart, PerHeart));
	View.Lines.Add(Progress.HasFlag(StoryFlags::BladeTaken) ? Numbered(Context, TEXT("Inventory.Temple"), TempleLevel(Progress, *Catalog),
																  Catalog->Economy.TempleDamageFactors.Num())
															: Context.T("Inventory.NoBlade"));
	const FItemDef* Potion = Catalog->FindItemOfType(EItemType::Potion);
	View.Lines.Add(Numbered(Context, TEXT("Inventory.Potions"), Count(EItemType::Potion), Potion ? Potion->MaxCount : 0));

	// A heading and what there is under it.
	const FText Heading = FText::FromString(TEXT("{0}: {1}"));
	TArray<FText> Keys;
	for (const FItemDef& Item : Catalog->Items)
	{
		if (Item.Type == EItemType::Key && Progress.Inventory.Count(Item.Id) > 0)
		{
			Keys.Add(Context.Texts->Get(Item.NameKey));
		}
	}
	View.Lines.Add(FText::Format(Heading, Context.T("Inventory.Keys"),
		Keys.IsEmpty() ? Context.T("Inventory.NoKeys") : FText::Join(FText::FromString(TEXT(", ")), Keys)));
	TArray<FText> Abilities;
	if (Progress.HasAbility(AbilityIds::Pulse))
	{
		Abilities.Add(Context.Texts->GetWithKeys(TEXT("Inventory.AbilityName.Pulse")));
	}
	if (Progress.HasAbility(AbilityIds::Dash))
	{
		Abilities.Add(Context.Texts->GetWithKeys(TEXT("Inventory.AbilityName.Dash")));
	}
	View.Lines.Add(FText::Format(Heading, Context.T("Inventory.Abilities"),
		Abilities.IsEmpty() ? Context.T("Inventory.NoAbilities") : FText::Join(FText::FromString(TEXT(", ")), Abilities)));
	View.Lines.Add(FText::Format(Heading, Context.T("Inventory.Specials"),
		Progress.Inventory.Count(ItemIds::Talisman) > 0 ? Context.T("Inventory.Talisman") : Context.T("Inventory.NoSpecials")));
	View.Feedback = PanelFeedback;
	return View;
}

TSharedPtr<SCenizaScreen> FCenizaScreenHost::MakePanel(const FCenizaUiContext& Context)
{
	if (!Context.Texts)
	{
		return nullptr;
	}
	const TFunction<void()> Close = [this]() { ClosePanel(); };
	const TFunction<bool(const FKey&)> OnKey = [this](const FKey& Key) { return HandlePanelKey(Key); };
	switch (PanelView)
	{
		case EPanelView::Dialogue:
		{
			const FSpokenLine* Line = Talk.GetCurrent();
			if (!Line)
			{
				break;
			}
			const FString Speaker = Line->Speaker == DialogueIds::Player
										? FString::Printf(TEXT("Character.%s.Name"), *Controller.GetChosenCharacter().ToString())
										: FString::Printf(TEXT("Npc.%s.Name"), *Line->Speaker.ToString());
			const bool bLast = Talk.GetIndex() + 1 >= Talk.Num() && !Panel.bOpensShop;
			return CenizaAdventureScreens::MakeDialogue(
				Context, Context.Texts->Get(FName(*Speaker)), Context.Texts->GetWithKeys(Line->TextKey),
				Context.T(bLast ? TEXT("Dialogue.Close") : TEXT("Dialogue.Next")), Context.Keys(TEXT("Dialogue.Hint")),
				[this]() { NextLine(); }, Close, OnKey);
		}
		case EPanelView::Sign:
			return CenizaAdventureScreens::MakeSign(Context, Context.Texts->GetWithKeys(Panel.TextKey), Close, OnKey);
		case EPanelView::Shop:
			return CenizaAdventureScreens::MakeShop(
				Context, MakeShopView(Context), [this](int32 Index) { BuyLine(Index); }, [this]() { SellPotion(); }, Close);
		case EPanelView::Inventory:
			return CenizaAdventureScreens::MakeInventory(Context, MakeInventoryView(Context), [this]() { Drink(); }, Close, OnKey);
		default:
			break;
	}
	return nullptr;
}
