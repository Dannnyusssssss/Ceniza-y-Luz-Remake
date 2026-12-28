#include "CenizaUiStack.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/UserInterfaceSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SOverlay.h"

#include "CenizaUiLayout.h"

#include "SCenizaPage.h"

float FCenizaUiStack::GetScaleCorrection()
{
	if (!GEngine || !GEngine->GameViewport)
	{
		return 1.0f;
	}
	FVector2D Size;
	GEngine->GameViewport->GetViewportSize(Size);
	const FIntPoint Pixels(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y));
	const float EngineScale = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(Pixels);
	if (EngineScale <= 0.0f || Pixels.GetMin() <= 0)
	{
		return 1.0f;
	}
	return Ceniza::GetUiScale(Pixels.X, Pixels.Y) / EngineScale;
}

TSharedRef<SWidget> FCenizaUiStack::MakeWidget()
{
	TSharedRef<SWidget> Widget = SNew(SDPIScaler).DPIScale_Static(&FCenizaUiStack::GetScaleCorrection)[SAssignNew(Layers, SOverlay)];
	Widget->SetVisibility(EVisibility::Collapsed);
	Root = Widget;
	return Widget;
}

TSharedPtr<SCenizaPage> FCenizaUiStack::GetTop() const
{
	return IsEmpty() ? nullptr : Pages.Last().Page;
}

void FCenizaUiStack::SetShown(bool bShown)
{
	bHidden = !bShown;
	if (Root.IsValid())
	{
		Root->SetVisibility(bShown && !Pages.IsEmpty() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed);
	}
}

void FCenizaUiStack::Push(const TSharedRef<SCenizaPage>& Page, bool bHidesBelow)
{
	if (!Layers.IsValid())
	{
		return;
	}
	FEntry Entry;
	Entry.Page = Page;
	Entry.FocusBefore = FSlateApplication::Get().GetKeyboardFocusedWidget();
	if (const TSharedPtr<SCenizaPage> Below = GetTop())
	{
		Below->SetVisibility(bHidesBelow ? EVisibility::Hidden : EVisibility::HitTestInvisible);
		Below->SetCovered(true);
	}
	Pages.Add(Entry);
	Root->SetVisibility(EVisibility::SelfHitTestInvisible);
	Layers->AddSlot()[Page];
	Page->PlayOpen();
	Page->FocusInitial();
}

void FCenizaUiStack::Pop()
{
	if (Pages.IsEmpty())
	{
		return;
	}
	const FEntry Entry = Pages.Pop();
	const TSharedRef<SCenizaPage> Closing = Entry.Page.ToSharedRef();
	Closing->SetVisibility(EVisibility::HitTestInvisible);
	Closing->PlayClose(FSimpleDelegate::CreateSP(this, &FCenizaUiStack::Remove, Closing));

	if (const TSharedPtr<SCenizaPage> Top = GetTop())
	{
		Top->SetVisibility(EVisibility::Visible);
		Top->SetCovered(false);
		const TSharedPtr<SWidget> Back = Entry.FocusBefore.Pin();
		if (Back.IsValid())
		{
			FSlateApplication::Get().SetKeyboardFocus(Back, EFocusCause::SetDirectly);
		}
		Top->EnsureFocus();
	}
}

void FCenizaUiStack::Remove(TSharedRef<SCenizaPage> Page)
{
	if (Layers.IsValid())
	{
		Layers->RemoveSlot(Page);
	}
	if (Pages.IsEmpty() && Root.IsValid())
	{
		Root->SetVisibility(EVisibility::Collapsed);
	}
}

void FCenizaUiStack::Clear()
{
	bHidden = false;
	Pages.Empty();
	if (Layers.IsValid())
	{
		Layers->ClearChildren();
	}
	if (Root.IsValid())
	{
		Root->SetVisibility(EVisibility::Collapsed);
	}
}
