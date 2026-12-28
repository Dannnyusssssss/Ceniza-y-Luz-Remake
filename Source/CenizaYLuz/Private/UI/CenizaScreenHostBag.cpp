#include "CenizaScreenHost.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaProgress.h"
#include "CenizaTextSubsystem.h"

#include "Kit/CenizaUiStack.h"
#include "Panels/CenizaPanelParts.h"
#include "Panels/SCenizaInventoryPage.h"

using namespace Ceniza;

/* The inventory: what its cells say and drinking a potion from it. */

namespace
{
	FCenizaBagItemView MakeCell(const FCenizaUiContext& Context, const FGameCatalog& Catalog, const FBagCell& Cell)
	{
		FCenizaBagItemView View;
		if (const FItemDef* Item = Catalog.FindItem(Cell.Item))
		{
			View.Art = CenizaPanelParts::ItemArt(Item->Type, Item->Id, Cell.Count);
			View.Name = Context.Texts->Get(Item->NameKey);
			View.Description = Context.Texts->Get(Item->DescriptionKey);
		}
		switch (Cell.Kind)
		{
			case EBagKind::Blade:
				View.Art = CenizaUiArt::EArt::Blade;
				View.Name = Context.T("Inventory.Blade");
				View.Description = Context.T("Inventory.BladeText");
				View.Caption = FText::Format(Context.T("Inventory.TempleShort"), Context.Number(Cell.Count));
				View.Extra = FText::Format(Context.T("Inventory.Temple"), Context.Number(Cell.Count), Context.Number(Cell.Max));
				break;
			case EBagKind::Pulse:
				View.Art = CenizaUiArt::EArt::Pulse;
				View.Name = Context.Texts->GetWithKeys(TEXT("Inventory.AbilityName.Pulse"));
				View.Description = Context.T("Inventory.AbilityText.Pulse");
				break;
			case EBagKind::Dash:
				View.Art = CenizaUiArt::EArt::Dash;
				View.Name = Context.Texts->GetWithKeys(TEXT("Inventory.AbilityName.Dash"));
				View.Description = Context.T("Inventory.AbilityText.Dash");
				break;
			case EBagKind::Potion:
				View.Caption = Context.Number(Cell.Count);
				View.Extra = FText::Format(Context.T("Inventory.Potions"), Context.Number(Cell.Count), Context.Number(Cell.Max));
				View.bCanDrink = true;
				break;
			case EBagKind::Fragment:
				View.Caption = FText::Format(Context.T("Inventory.Share"), Context.Number(Cell.Count), Context.Number(Cell.Max));
				View.Extra = FText::Format(Context.T("Inventory.Fragments"), Context.Number(Cell.Count), Context.Number(Cell.Max));
				break;
			default:
				break;
		}
		return View;
	}

	const TCHAR* EmptyKey(EBagTab Tab)
	{
		switch (Tab)
		{
			case EBagTab::Gear:
				return TEXT("Inventory.Empty.Gear");
			case EBagTab::Things:
				return TEXT("Inventory.Empty.Things");
			default:
				return TEXT("Inventory.Empty.Keys");
		}
	}
} // namespace

void FCenizaScreenHost::ShowBag()
{
	const TSharedRef<SCenizaInventoryPage> Page = SNew(SCenizaInventoryPage, MakeKit())
													  .OnCell(FCenizaPanelIndex::CreateSP(this, &FCenizaScreenHost::PressBagCell))
													  .OnFocusCell(FCenizaPanelIndex::CreateSP(this, &FCenizaScreenHost::FocusBagCell))
													  .OnTab(FCenizaPanelIndex::CreateSP(this, &FCenizaScreenHost::SetBagTab))
													  .OnBack(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::ClosePanel))
													  .OnKey(FCenizaPanelKey::CreateSP(this, &FCenizaScreenHost::HandlePanelKey));
	BagPage = Page;
	Stack->Push(Page);
	RefreshBag();
}

void FCenizaScreenHost::RefreshBag()
{
	const TSharedPtr<SCenizaInventoryPage> Page = BagPage.Pin();
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FCenizaUiContext Context = MakeContext();
	if (!Page.IsValid() || !Catalog || !Context.Texts)
	{
		return;
	}
	const FProgress& Progress = Adventure->GetProgress();
	const EBagTab Tab = static_cast<EBagTab>(BagTab);
	ListBag(Progress, *Catalog, Tab, Bag);

	FCenizaBagPageView View;
	View.Tab = BagTab;
	View.Sparks = GetSparks(Progress, *Catalog);
	View.Hearts = FText::Format(Context.T("Inventory.Hearts"), Context.Number(MaxHearts(Progress, *Catalog)));
	View.Feedback = PanelFeedback;
	View.Empty = Context.T(EmptyKey(Tab));
	for (const FBagCell& Cell : Bag)
	{
		View.Items.Add(MakeCell(Context, *Catalog, Cell));
	}
	BagFocus = FMath::Clamp(BagFocus, 0, View.Items.Num());
	View.Focus = BagFocus;
	Page->Refresh(View);
}

void FCenizaScreenHost::FocusBagCell(int32 Index)
{
	BagFocus = Index;
}

void FCenizaScreenHost::SetBagTab(int32 Tab)
{
	if (Tab == BagTab)
	{
		return;
	}
	BagTab = Tab;
	BagFocus = 0;
	PanelFeedback = FText::GetEmpty();
	RefreshBag();
}

void FCenizaScreenHost::PressBagCell(int32 Index)
{
	UCenizaZoneSubsystem* Zone = GetZone();
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FCenizaUiContext Context = MakeContext();
	if (!Zone || !Catalog || !Context.Texts || !Bag.IsValidIndex(Index) || Bag[Index].Kind != EBagKind::Potion ||
		!DealGuard.TryAccept(GetUiTime()))
	{
		return;
	}
	const FName Said = Zone->DrinkPotion();
	PanelFeedback = Said.IsNone() ? FText::GetEmpty() : Context.Texts->Get(Said);
	// The last one drunk takes its cell away: the focus goes to the neighbour, not to the way out.
	ListBag(Adventure->GetProgress(), *Catalog, static_cast<EBagTab>(BagTab), Bag);
	BagFocus = FMath::Clamp(Index, 0, FMath::Max(Bag.Num() - 1, 0));
	RefreshBag();
}
