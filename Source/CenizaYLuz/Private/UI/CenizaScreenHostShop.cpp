#include "CenizaScreenHost.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaProgress.h"
#include "CenizaTextSubsystem.h"

#include "Kit/CenizaUiStack.h"
#include "Kit/SCenizaModal.h"
#include "Kit/SCenizaSelector.h"
#include "Panels/CenizaPanelParts.h"
#include "Panels/SCenizaShopPage.h"

using namespace Ceniza;

/* The shop: what its rows say and what a confirmed one does. The rules and prices are those of the economy. */

namespace
{
	enum class EShopTab : int32
	{
		Buy,
		Sell,
	};

	/** The row of one thing on sale: what it costs or why it cannot be had. */
	FCenizaShopRowView MakeOfferRow(
		const FCenizaUiContext& Context, const FProgress& Progress, const FGameCatalog& Catalog, const FShopOffer& Offer, int32 Sparks)
	{
		FCenizaShopRowView Row;
		const FItemDef* Item = Catalog.FindItem(Offer.Item);
		if (!Item)
		{
			return Row;
		}
		const int32 Level = TempleLevel(Progress, Catalog);
		const bool bTemple = Item->Type == EItemType::Temple;
		// The drawing of the temple is the level that would be bought.
		Row.Art = CenizaPanelParts::ItemArt(Item->Type, Item->Id, Offer.Status == EShopStatus::SoldOut ? Level : Level + 1);
		// The level of the temple is always written, not only drawn.
		Row.Name = Context.Texts->Get(Item->NameKey);
		if (bTemple && Offer.Status != EShopStatus::SoldOut)
		{
			Row.Name = FText::Format(Context.T("Shop.TempleName"), Row.Name, Context.Number(Level + 1));
		}
		Row.Description = Context.Texts->Get(Item->DescriptionKey);
		Row.Have = bTemple ? FText::Format(Context.T("Inventory.Temple"), Context.Number(Level),
								 Context.Number(Catalog.Economy.TempleDamageFactors.Num()))
						   : FText::Format(Context.T("Shop.Have"), Context.Number(Progress.Inventory.Count(Item->Id)));
		switch (Offer.Status)
		{
			case EShopStatus::Ok:
				Row.Tag = Context.Number(Offer.Price);
				Row.After = FText::Format(Context.T("Shop.Left"), Context.Number(Sparks - Offer.Price));
				break;
			case EShopStatus::NotEnoughSparks:
				Row.bShortOfSparks = true;
				Row.Tag = FText::Format(Context.T("Shop.Missing"), Context.Number(Offer.Price - Sparks));
				Row.After = FText::Format(Context.T("Shop.MissingSparks"), Context.Number(Offer.Price - Sparks));
				break;
			case EShopStatus::SoldOut:
				Row.bUnavailable = true;
				Row.Tag = Context.T("Shop.SoldOut");
				Row.Reason = Context.T(bTemple		  ? TEXT("Shop.Reason.TempleMax")
									   : Offer.bOwned ? TEXT("Shop.Reason.Owned")
													  : TEXT("Shop.Reason.SoldOut"));
				break;
			default:
			{
				// No room for more: of a thing there is only one of, it is already the player's.
				Row.bUnavailable = true;
				const bool bOwned = Item->Type == EItemType::Special;
				Row.Tag = Context.T(bOwned ? TEXT("Shop.Owned") : TEXT("Shop.Full"));
				Row.Reason = Context.T(bOwned ? TEXT("Shop.Reason.Owned") : TEXT("Shop.Reason.Limit"));
				break;
			}
		}
		return Row;
	}
} // namespace

void FCenizaScreenHost::ResetShop()
{
	ShopTab = static_cast<int32>(EShopTab::Buy);
	ShopFocus = 0;
	const UCenizaZoneSubsystem* Zone = GetZone();
	SparksShown = Zone ? Zone->GetSparks() : 0;
	// The press that opened the shop must not buy.
	DealGuard.Arm(GetUiTime());
}

void FCenizaScreenHost::ShowShop()
{
	const TSharedRef<SCenizaShopPage> Page = SNew(SCenizaShopPage, MakeKit())
												 .OnRow(FCenizaPanelIndex::CreateSP(this, &FCenizaScreenHost::PressShopRow))
												 .OnFocusRow(FCenizaPanelIndex::CreateSP(this, &FCenizaScreenHost::FocusShopRow))
												 .OnTab(FCenizaPanelIndex::CreateSP(this, &FCenizaScreenHost::SetShopTab))
												 .OnBack(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::ClosePanel));
	ShopPage = Page;
	Stack->Push(Page);
	RefreshShop();
}

void FCenizaScreenHost::RefreshShop()
{
	const TSharedPtr<SCenizaShopPage> Page = ShopPage.Pin();
	const UCenizaZoneSubsystem* Zone = GetZone();
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FCenizaUiContext Context = MakeContext();
	if (!Page.IsValid() || !Zone || !Catalog || !Context.Texts)
	{
		return;
	}
	const FProgress& Progress = Adventure->GetProgress();
	FCenizaShopPageView View;
	View.Tab = ShopTab;
	View.SparksBefore = SparksShown;
	View.Sparks = Zone->GetSparks();
	SparksShown = View.Sparks;
	View.Feedback = PanelFeedback;

	Zone->GetOffers(Panel.Who, Offers);
	if (ShopTab == static_cast<int32>(EShopTab::Buy))
	{
		for (const FShopOffer& Offer : Offers)
		{
			View.Rows.Add(MakeOfferRow(Context, Progress, *Catalog, Offer, Zone->GetSparks()));
		}
	}
	else
	{
		View.Empty = Context.T("Shop.NoSell");
		View.Note = Context.T("Shop.OnlyPotions");
		const FItemDef* Potion = Catalog->FindItemOfType(EItemType::Potion);
		const int32 Count = Potion ? Progress.Inventory.Count(Potion->Id) : 0;
		if (Count > 0)
		{
			const int32 Price = SellPrice(*Catalog, Potion->Id);
			FCenizaShopRowView& Row = View.Rows.AddDefaulted_GetRef();
			Row.Art = CenizaPanelParts::ItemArt(Potion->Type, Potion->Id, 0);
			Row.Name = Context.Texts->Get(Potion->NameKey);
			Row.Description = Context.Texts->Get(Potion->DescriptionKey);
			Row.Tag = FText::Format(Context.T("Shop.Gain"), Context.Number(Price));
			Row.Have = FText::Format(Context.T("Shop.Have"), Context.Number(Count));
			Row.After = FText::Format(Context.T("Shop.Receive"), Context.Number(Price));
		}
	}
	ShopFocus = FMath::Clamp(ShopFocus, 0, View.Rows.Num());
	View.Focus = ShopFocus;
	Page->Refresh(View);
}

void FCenizaScreenHost::FocusShopRow(int32 Index)
{
	ShopFocus = Index;
}

void FCenizaScreenHost::SetShopTab(int32 Tab)
{
	if (Tab == ShopTab)
	{
		return;
	}
	ShopTab = Tab;
	ShopFocus = 0;
	PanelFeedback = FText::GetEmpty();
	RefreshShop();
}

void FCenizaScreenHost::PressShopRow(int32 Index)
{
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FCenizaUiContext Context = MakeContext();
	const double Now = GetUiTime();
	if (!Catalog || !Context.Texts || !DealGuard.IsReady(Now))
	{
		return;
	}
	const bool bBuying = ShopTab == static_cast<int32>(EShopTab::Buy);
	const FProgress& Progress = Adventure->GetProgress();
	const FItemDef* Item = nullptr;
	FName Entry;
	int32 Price = 0;
	int32 Most = 0;
	if (bBuying)
	{
		if (!Offers.IsValidIndex(Index) || Offers[Index].Status != EShopStatus::Ok)
		{
			return;
		}
		Entry = Offers[Index].Entry;
		Price = Offers[Index].Price;
		Item = Catalog->FindItem(Offers[Index].Item);
		Most = CountBuyable(Progress, *Catalog, Entry);
	}
	else
	{
		Item = Catalog->FindItemOfType(EItemType::Potion);
		if (Item)
		{
			Price = SellPrice(*Catalog, Item->Id);
			Most = Progress.Inventory.Count(Item->Id);
		}
	}
	if (!Item || Most <= 0)
	{
		return;
	}

	const FCenizaKit Kit = MakeKit();
	// Only potions are dealt in numbers.
	TSharedPtr<SCenizaSelector> Selector;
	if (Item->Type == EItemType::Potion)
	{
		TArray<FText> Values;
		for (int32 Quantity = 1; Quantity <= Most; ++Quantity)
		{
			Values.Add(Context.Number(Quantity));
		}
		Selector = SNew(SCenizaSelector, Kit).Label(Context.T("Shop.Quantity")).Values(Values).Card(true);
	}
	const TWeakPtr<SCenizaSelector> Chosen = Selector;
	const int32 Sparks = GetZone() ? GetZone()->GetSparks() : 0;
	const TWeakObjectPtr<UCenizaTextSubsystem> Texts = Context.Texts;
	const FText Total = Context.T(bBuying ? TEXT("Shop.TotalBuy") : TEXT("Shop.TotalSell"));
	const auto Note = [Chosen, Texts, Total, Price, Sparks]()
	{
		const TSharedPtr<SCenizaSelector> Pinned = Chosen.Pin();
		const UCenizaTextSubsystem* Table = Texts.Get();
		const int32 Sum = Price * (Pinned.IsValid() ? Pinned->GetIndex() + 1 : 1);
		return Table ? FText::Format(Total, Table->Number(Sum), Table->Number(Sparks - Sum)) : FText::GetEmpty();
	};

	const FText Name = Context.Texts->Get(Item->NameKey);
	const FSimpleDelegate Close = FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::CloseDeal);
	TArray<FCenizaModalChoice> Choices;
	Choices.Add({Context.T(bBuying ? TEXT("Shop.Buy") : TEXT("Shop.Sell")), false,
		FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::MakeDeal, Index, Chosen)});
	Choices.Add({Context.T("Shop.Cancel"), false, Close});
	DealGuard.Arm(Now);
	Stack->Push(SNew(SCenizaModal, Kit)
			.Title(FText::Format(Context.T(bBuying ? TEXT("Shop.Confirm.Buy") : TEXT("Shop.Confirm.Sell")), Name))
			.Note_Lambda(Note)
			.Selector(Selector)
			.Choices(Choices)
			.InitialChoice(0)
			.ConfirmHint(Context.T("ActionBar.Confirm"))
			.BackHint(Context.T("Select.Back"))
			.OnBack(Close));
}

void FCenizaScreenHost::CloseDeal()
{
	Stack->Pop();
}

void FCenizaScreenHost::MakeDeal(int32 Index, TWeakPtr<SCenizaSelector> Selector)
{
	UCenizaZoneSubsystem* Zone = GetZone();
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FCenizaUiContext Context = MakeContext();
	// A quick second press does not count, neither to open the question and answer it nor to deal twice.
	if (!Zone || !Catalog || !Context.Texts || !DealGuard.TryAccept(GetUiTime()))
	{
		return;
	}
	const TSharedPtr<SCenizaSelector> Pinned = Selector.Pin();
	const int32 Quantity = Pinned.IsValid() ? Pinned->GetIndex() + 1 : 1;
	const bool bBuying = ShopTab == static_cast<int32>(EShopTab::Buy);
	const FItemDef* Item = bBuying ? (Offers.IsValidIndex(Index) ? Catalog->FindItem(Offers[Index].Item) : nullptr)
								   : Catalog->FindItemOfType(EItemType::Potion);
	if (Item)
	{
		const FText Name = Context.Texts->Get(Item->NameKey);
		if (bBuying)
		{
			const int32 Bought = Zone->BuyEntry(Offers[Index].Entry, Quantity);
			PanelFeedback = Bought > 1 ? FText::Format(Context.T("Shop.BoughtMany"), Name, Context.Number(Bought))
									   : (Bought == 1 ? FText::Format(Context.T("Shop.Bought"), Name) : FText::GetEmpty());
		}
		else
		{
			const int32 Sold = Zone->SellItem(Item->Id, Quantity);
			PanelFeedback = Sold > 0 ? FText::Format(Context.T("Shop.Sold"), Name, Context.Number(Sold)) : FText::GetEmpty();
		}
	}
	Stack->Pop();
	RefreshShop();
}
