#include "CenizaScreenHost.h"

#include "CenizaAdventureSubsystem.h"
#include "CenizaPlayerController.h"
#include "CenizaSettingsSubsystem.h"
#include "CenizaTextSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"

#include "Kit/CenizaUiStack.h"
#include "Panels/SCenizaDialoguePage.h"

using namespace Ceniza;

/*
 * The panels of the adventure over the game: conversations, signs, the shop and the inventory. The host keeps which one is
 * open and where it is; the pages of UI/Panels draw them. The controller keeps the game paused while one is up. This file has
 * what they share and the text; the shop and the inventory have their own.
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

double FCenizaScreenHost::GetUiTime()
{
	return FSlateApplication::Get().GetCurrentTime();
}

void FCenizaScreenHost::OpenPanel(const FCenizaZonePanelRequest& Request)
{
	if (!Flow.OpenPanel())
	{
		return;
	}
	Panel = Request;
	Talk.Start(Panel.Lines);
	PanelFeedback = FText::GetEmpty();
	switch (Panel.Kind)
	{
		case ECenizaZonePanel::Dialogue:
			PanelView = EPanelView::Dialogue;
			StartText();
			break;
		case ECenizaZonePanel::Shop:
			PanelView = EPanelView::Shop;
			ResetShop();
			break;
		default:
			PanelView = EPanelView::Sign;
			StartText();
			break;
	}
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
	BagTab = 0;
	BagFocus = INDEX_NONE;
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

void FCenizaScreenHost::ShowPanel()
{
	EnterMenuInput();

	switch (PanelView)
	{
		case EPanelView::Dialogue:
		case EPanelView::Sign:
			ShowText();
			break;
		case EPanelView::Shop:
			ShowShop();
			break;
		case EPanelView::Inventory:
			ShowBag();
			break;
		default:
			break;
	}
}

bool FCenizaScreenHost::HandlePanelKey(const FKey& Key)
{
	const FCenizaUiContext Context = MakeContext();
	if ((PanelView == EPanelView::Dialogue || PanelView == EPanelView::Sign) && IsBoundTo(Context, EGameAction::Interact, Key))
	{
		AdvanceText();
		return true;
	}
	if (PanelView == EPanelView::Inventory && IsBoundTo(Context, EGameAction::Inventory, Key))
	{
		ClosePanel();
		return true;
	}
	return false;
}

void FCenizaScreenHost::StartText()
{
	const FCenizaKit Kit = MakeKit();
	const UCenizaTextSubsystem* Texts = Kit.Texts.Get();
	if (!Texts)
	{
		return;
	}
	const FSpokenLine* Line = Talk.GetCurrent();
	const FName Key = PanelView == EPanelView::Sign ? Panel.TextKey : (Line ? Line->TextKey : NAME_None);
	const auto Fits = [&Kit](const FString& Words)
	{ return CenizaKit::MeasureWidth(Kit, CenizaUi::ETextStyle::Body, FText::FromString(Words)) <= SCenizaDialoguePage::LineWidth; };
	const UCenizaSettingsSubsystem* Settings = Kit.Settings.Get();
	const EDialogueSpeed Speed = Settings ? Settings->GetSettings().DialogueSpeed : EDialogueSpeed::Instant;
	Paged.Start(PaginateText(Texts->GetWithKeys(Key).ToString(), Fits), RevealSpeed(Speed, Kit.bReduceMotion), GetUiTime());
	PagedSize = Kit.TextSize;
}

void FCenizaScreenHost::ShowText()
{
	// The lines were cut for a text size: changed in the settings since, they are cut again.
	if (PagedSize != MakeKit().TextSize)
	{
		StartText();
	}
	const TSharedRef<SCenizaDialoguePage> Page =
		SNew(SCenizaDialoguePage, MakeKit())
			.OnAdvance(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::AdvanceText))
			.OnBack(FSimpleDelegate::CreateSP(this, &FCenizaScreenHost::ClosePanel))
			.OnKey(FCenizaPanelKey::CreateSP(this, &FCenizaScreenHost::HandlePanelKey))
			.OnGetShown(SCenizaDialoguePage::FGetShown::CreateSP(this, &FCenizaScreenHost::GetShownText));
	DialoguePage = Page;
	Stack->Push(Page);
	RefreshText();
}

int32 FCenizaScreenHost::GetShownText() const
{
	return Paged.GetShown(GetUiTime());
}

void FCenizaScreenHost::RefreshText()
{
	const TSharedPtr<SCenizaDialoguePage> Page = DialoguePage.Pin();
	const FTextPage* Text = Paged.GetPage();
	const FCenizaUiContext Context = MakeContext();
	if (!Page.IsValid() || !Context.Texts)
	{
		return;
	}
	const bool bSign = PanelView == EPanelView::Sign;
	FCenizaDialogueView View;
	if (Text)
	{
		View.Lines = Text->Lines;
	}
	const FSpokenLine* Line = Talk.GetCurrent();
	if (bSign)
	{
		View.Speaker = Context.T("Dialogue.SignTitle");
		View.SpeakerColor = CenizaUi::Color::Cream();
	}
	else if (Line && Line->Speaker == DialogueIds::Player)
	{
		const FName Chosen = Controller.GetChosenCharacter();
		View.Speaker = Context.Texts->Get(FName(*FString::Printf(TEXT("Character.%s.Name"), *Chosen.ToString())));
		View.SpeakerColor = Chosen == FName(TEXT("Alba")) ? CenizaUi::Color::AlbaText() : CenizaUi::Color::CiroText();
	}
	else if (Line)
	{
		View.Speaker = Context.Texts->Get(FName(*FString::Printf(TEXT("Npc.%s.Name"), *Line->Speaker.ToString())));
		View.SpeakerColor = CenizaUi::Color::Light();
	}
	const bool bLastLine = bSign || (Talk.GetIndex() + 1 >= Talk.Num() && !Panel.bOpensShop);
	View.Hint = Context.T(Paged.IsLastPage() && bLastLine ? TEXT("Dialogue.Close") : TEXT("Dialogue.Next"));
	Page->Refresh(View);
}

void FCenizaScreenHost::AdvanceText()
{
	switch (Paged.Confirm(GetUiTime()))
	{
		case EPageStep::Completed:
			if (const TSharedPtr<SCenizaDialoguePage> Page = DialoguePage.Pin())
			{
				Page->UpdateShown();
			}
			return;
		case EPageStep::NextPage:
			RefreshText();
			return;
		default:
			break;
	}
	if (PanelView == EPanelView::Dialogue && Talk.Advance())
	{
		StartText();
		RefreshText();
	}
	else if (PanelView == EPanelView::Dialogue && Panel.bOpensShop)
	{
		PanelView = EPanelView::Shop;
		ResetShop();
		Show();
	}
	else
	{
		ClosePanel();
	}
}
