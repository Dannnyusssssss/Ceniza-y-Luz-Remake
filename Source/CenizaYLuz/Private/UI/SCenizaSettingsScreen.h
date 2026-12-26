#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

#include "CenizaInputBindings.h"
#include "CenizaScreens.h"
#include "CenizaSettings.h"

class SCenizaButton;
class SCenizaChoice;
class SCenizaScreen;
class SScrollBox;

/**
 * The settings screen: four tabs (Graphics, Audio, Controls, Accessibility), each a list of rows that change a working copy
 * of the settings. Apply saves it and puts it into effect (graphics into the engine, the text size into the interface, the
 * rest through the settings changes the game already listens to); Back leaves without applying; Reset puts the defaults in
 * the working copy. Everything works with keyboard, mouse and gamepad. Reassigning a control waits for the next key or button
 * (Escape cancels) and asks before taking a key from another action.
 */
class SCenizaSettingsScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCenizaSettingsScreen) {}
	SLATE_END_ARGS()

	void Construct(
		const FArguments& InArgs, const FCenizaUiContext& InContext, const FCenizaScreenActions& InActions, bool bShowCorruptNotice);

	TSharedPtr<SWidget> GetDefaultFocus() const;

	virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent) override;
	virtual FReply OnPreviewMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& KeyEvent) override;

	enum class ETab : uint8
	{
		Graphics,
		Audio,
		Controls,
		Accessibility,
		Count
	};

private:
	// CenizaSettingsScreen.cpp: frame, tabs, footer.
	void SelectTab(ETab NewTab);
	void ScrollRows(float Amount);
	void ApplyDraft();
	void ResetDraft();
	void Close();
	TSharedRef<SWidget> MakeFooterButton(const FText& Label, TFunction<void()> OnPressed);

	// CenizaSettingsTabs.cpp: the graphics, audio and accessibility rows.
	void BuildGraphicsTab();
	void BuildAudioTab();
	void BuildAccessibilityTab();

	// CenizaSettingsControls.cpp: the controls tab and the reassignment of keys.
	void BuildControlsTab();
	void StartCapture(Ceniza::EGameAction Action, int32 Slot);
	void CancelCapture();
	bool HandleCapturedKey(const FKey& Key);
	void RefreshBindingButtons();
	FText GetSlotLabel(Ceniza::EGameAction Action, int32 Slot) const;

	// Row helpers (CenizaSettingsTabs.cpp).
	void AddRow(const TSharedRef<SWidget>& Row);
	TSharedRef<SCenizaChoice> MakeChoice(const FText& Label, TArray<FText> Options, int32 Selected, TFunction<void(int32)> OnChanged,
		bool bWrap = true, const TCHAR* HelpKey = nullptr);
	TSharedRef<SCenizaChoice> MakeToggle(const FText& Label, bool bValue, TFunction<void(bool)> OnChanged, const TCHAR* HelpKey = nullptr);
	FText SettingText(const TCHAR* Key) const { return Context.T(Key); }
	void SetHelp(const TCHAR* HelpKey);

	FCenizaUiContext Context;
	FCenizaScreenActions Actions;
	Ceniza::FSettings Draft;

	TSharedPtr<SCenizaScreen> Frame;
	TSharedPtr<SScrollBox> Rows;
	TSharedPtr<SCenizaButton> TabButtons[static_cast<int32>(ETab::Count)];
	TSharedPtr<SCenizaButton> BindingButtons[Ceniza::GameActionCount * Ceniza::BindingSlotCount];
	ETab CurrentTab = ETab::Graphics;
	FText HelpText;
	bool bShowCorrupt = false;
	bool bSaveFailed = false;

	// Reassignment in progress.
	bool bCapturing = false;
	Ceniza::EGameAction CaptureAction = Ceniza::EGameAction::Count;
	int32 CaptureSlot = INDEX_NONE;
};
