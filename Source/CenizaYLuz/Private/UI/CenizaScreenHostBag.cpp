#include "CenizaScreenHost.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaProgress.h"
#include "CenizaTextSubsystem.h"

#include "Kit/CenizaUiStack.h"
#include "Kit/SCenizaModal.h"
#include "Panels/CenizaPanelParts.h"
#include "Panels/SCenizaInventoryPage.h"

using namespace Ceniza;

/* The inventory: what its cells and slots say, drinking a potion from it and wearing the talismans. */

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
			case EBagKind::Talisman:
				View.bEquipped = Cell.bEquipped;
				View.Caption = Cell.bEquipped ? Context.T("Inventory.Equipped") : FText::GetEmpty();
				View.Extra = View.Caption;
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

	FCenizaBagSlotView MakeSlot(const FCenizaUiContext& Context, const FGameCatalog& Catalog, TConstArrayView<FName> Worn, int32 Index)
	{
		FCenizaBagSlotView Slot;
		Slot.Heading = FText::Format(Context.T("Inventory.Slot"), Context.Number(Index + 1));
		Slot.Item.Action = GetSlotAction(Index, Worn.Num());
		const FItemDef* Item = Worn.IsValidIndex(Index) ? Catalog.FindItem(Worn[Index]) : nullptr;
		Slot.bEmpty = !Item;
		if (Item)
		{
			Slot.Holds = Context.Texts->Get(Item->NameKey);
			Slot.Item.Art = CenizaPanelParts::ItemArt(Item->Type, Item->Id, 0);
			Slot.Item.Name = Slot.Holds;
			Slot.Item.Description = Context.Texts->Get(Item->DescriptionKey);
			Slot.Item.Extra = Slot.Heading;
		}
		else
		{
			Slot.Holds = Context.T("Inventory.SlotEmpty");
			Slot.Item.Name = Slot.Heading;
			Slot.Item.Description = Slot.Holds;
		}
		return Slot;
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
	const UCenizaZoneSubsystem* Zone = GetZone();
	// A copy: the list of the worn ones changes under the view it gives.
	const TArray<FName> Worn(Zone ? Zone->GetEquippedTalismans() : TConstArrayView<FName>());
	const int32 Slots = Zone && Tab == EBagTab::Gear ? Zone->GetTalismanSlots() : 0;
	for (int32 Index = 0; Index < Slots; ++Index)
	{
		View.Slots.Add(MakeSlot(Context, *Catalog, Worn, Index));
	}
	if (Slots > 0)
	{
		View.SlotsHeading = FText::Format(Context.T("Inventory.SlotsUsed"), Context.Number(Worn.Num()), Context.Number(Slots));
	}
	for (const FBagCell& Cell : Bag)
	{
		FCenizaBagItemView Item = MakeCell(Context, *Catalog, Cell);
		if (Cell.Kind == EBagKind::Talisman)
		{
			Item.Action = GetTalismanAction(Cell.bEquipped, Worn.Num(), Slots);
		}
		View.Items.Add(Item);
	}
	BagSlots = View.Slots.Num();
	// On opening a tab the focus is on its first thing, under the slots.
	if (BagFocus == INDEX_NONE)
	{
		BagFocus = View.Items.IsEmpty() ? 0 : BagSlots;
	}
	BagFocus = FMath::Clamp(BagFocus, 0, BagSlots + View.Items.Num());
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
	BagFocus = INDEX_NONE;
	PanelFeedback = FText::GetEmpty();
	RefreshBag();
}

void FCenizaScreenHost::PressBagCell(int32 Index)
{
	UCenizaZoneSubsystem* Zone = GetZone();
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FCenizaUiContext Context = MakeContext();
	const int32 CellIndex = Index - BagSlots;
	if (!Zone || !Catalog || !Context.Texts || Index < 0 || CellIndex >= Bag.Num())
	{
		return;
	}
	const TArray<FName> Worn(Zone->GetEquippedTalismans());
	// A slot holds what is taken off; an empty one does nothing.
	const bool bSlot = Index < BagSlots;
	const FBagCell Cell = bSlot ? FBagCell() : Bag[CellIndex];
	const bool bTalisman = bSlot ? Worn.IsValidIndex(Index) : Cell.Kind == EBagKind::Talisman;
	if (!bTalisman && (bSlot || Cell.Kind != EBagKind::Potion))
	{
		return;
	}
	if (!DealGuard.TryAccept(GetUiTime()))
	{
		return;
	}
	if (bTalisman)
	{
		const FName Item = bSlot ? Worn[Index] : Cell.Item;
		BagFocus = Index;
		switch (bSlot ? EGearAction::Unequip : GetTalismanAction(Cell.bEquipped, Worn.Num(), BagSlots))
		{
			case EGearAction::Unequip:
				TellTalisman(Zone->UnequipTalisman(Item), TEXT("Inventory.UnequippedDone"), Item);
				break;
			case EGearAction::Equip:
				TellTalisman(Zone->EquipTalisman(Item), TEXT("Inventory.EquippedDone"), Item);
				break;
			case EGearAction::ChooseSlot:
				// No question that could only be answered with a no.
				if (Zone->IsHeroMidAttack())
				{
					TellTalisman(ETalismanResult::MidAttack, TEXT("Inventory.EquippedDone"), Item);
					break;
				}
				AskReplacement(Item);
				break;
			default:
				break;
		}
		return;
	}
	const FName Said = Zone->DrinkPotion();
	PanelFeedback = Said.IsNone() ? FText::GetEmpty() : Context.Texts->Get(Said);
	// The last one drunk takes its cell away: the focus goes to the neighbour, not to the way out.
	ListBag(Adventure->GetProgress(), *Catalog, static_cast<EBagTab>(BagTab), Bag);
	BagFocus = BagSlots + FMath::Clamp(CellIndex, 0, FMath::Max(Bag.Num() - 1, 0));
	RefreshBag();
}

void FCenizaScreenHost::TellTalisman(ETalismanResult Result, const TCHAR* Key, FName Item)
{
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FCenizaUiContext Context = MakeContext();
	const FItemDef* Def = Catalog ? Catalog->FindItem(Item) : nullptr;
	PanelFeedback = Result == ETalismanResult::Ok && Def && Context.Texts ? FText::Format(Context.T(Key), Context.Texts->Get(Def->NameKey))
																		  : FText::GetEmpty();
	// A refusal is never silent: the game is paused, and only closing this lets the attack end.
	if (Result == ETalismanResult::MidAttack)
	{
		PanelFeedback = Context.T("Inventory.TalismanBusy");
	}
	RefreshBag();
}

void FCenizaScreenHost::AskReplacement(FName Item)
{
	const UCenizaZoneSubsystem* Zone = GetZone();
	UCenizaAdventureSubsystem* Adventure = GetAdventure();
	const FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
	const FCenizaUiContext Context = MakeContext();
	const FItemDef* Wanted = Catalog ? Catalog->FindItem(Item) : nullptr;
	if (!Zone || !Wanted || !Context.Texts)
	{
		return;
	}
	const FSimpleDelegate Close = FSimpleDelegate::CreateSPLambda(this, [this]() { Stack->Pop(); });
	TArray<FCenizaModalChoice> Choices;
	for (const FName Worn : Zone->GetEquippedTalismans())
	{
		if (const FItemDef* Def = Catalog->FindItem(Worn))
		{
			Choices.Add(
				{Context.Texts->Get(Def->NameKey), false, FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::ReplaceInBag, Worn, Item)});
		}
	}
	Choices.Add({Context.T("Select.Back"), false, Close});
	// The press that asked must not answer.
	DealGuard.Arm(GetUiTime());
	Stack->Push(SNew(SCenizaModal, MakeKit())
			.Title(Context.T("Inventory.Replace"))
			.Message(FText::Format(Context.T("Inventory.ReplaceAsk"), Context.Texts->Get(Wanted->NameKey)))
			.Choices(Choices)
			.InitialChoice(0)
			.ConfirmHint(Context.T("ActionBar.Confirm"))
			.BackHint(Context.T("Select.Back"))
			.OnBack(Close));
}

void FCenizaScreenHost::ReplaceInBag(FName Worn, FName Item)
{
	UCenizaZoneSubsystem* Zone = GetZone();
	if (!Zone || !DealGuard.TryAccept(GetUiTime()))
	{
		return;
	}
	// Closing the question destroys the delegate that called this.
	const FName Off = Worn;
	const FName On = Item;
	Stack->Pop();
	TellTalisman(Zone->ReplaceTalisman(Off, On), TEXT("Inventory.EquippedDone"), On);
}
