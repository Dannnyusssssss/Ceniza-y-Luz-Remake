#pragma once

#include "CoreMinimal.h"

#include "CenizaSettings.h"

#include "../Kit/SCenizaPage.h"

class SCenizaBindingRow;
class SCenizaList;
class STextBlock;

enum class ECenizaSettingsTab : uint8
{
	Graphics,
	Audio,
	Controls,
	Accessibility,
	Count,
};

/** A yes/no question over the settings, with the focus on No. */
DECLARE_DELEGATE_SixParams(FCenizaQuestion, const FText&, const FText&, const FText&, const FText&, bool, TFunction<void()>);

/**
 * The settings, from the title or from the pause: four tabs, a list of rows on the left and what the focused one does on the
 * right. Every change is saved and takes effect at once. Changing the text size builds the screen again with the focus and
 * the list where they were. Reassigning a control waits for the next key or button (Escape gives up) and asks before taking
 * one from another action.
 */
class SCenizaSettingsPage : public SCenizaPage
{
public:
	SLATE_BEGIN_ARGS(SCenizaSettingsPage) : _ShowCorrupt(false), _CanClearData(false) {}
	/** The settings file was damaged: the screen says so. */
	SLATE_ARGUMENT(bool, ShowCorrupt)
	SLATE_ARGUMENT(bool, CanClearData)
	SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_EVENT(FSimpleDelegate, OnClearData)
	SLATE_EVENT(FSimpleDelegate, OnReadNotice)
	SLATE_EVENT(FCenizaQuestion, OnAsk)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const FCenizaKit& InKit);

	/** Builds the screen again from the settings, keeping the tab, the focus and the place of the list. */
	void Refresh();

	/** True while a control waits for its new key: every key is for it. */
	bool IsCapturing() const { return CaptureRow != nullptr; }

	virtual void Handle(Ceniza::EUiCommand Command) override;
	virtual bool HandleKey(const FKeyEvent& Event) override;
	virtual bool HandleMouseButton(const FKey& Button) override;

private:
	// SCenizaSettingsPage.cpp: the frame, the tabs and the changes.
	void Build(int32 FocusAt, float ScrollAt);
	TSharedRef<SWidget> MakeHeader();
	TSharedRef<SWidget> MakeDetail();
	void SelectTab(ECenizaSettingsTab NewTab);
	void StepTab(int32 Step);
	/** Changes the settings, saves them and puts them into effect. */
	void Change(TFunctionRef<void(Ceniza::FSettings&)> Edit);
	const Ceniza::FSettings& Current() const;
	FText Said(const TCHAR* Key) const;
	EActiveTimerReturnType Rebuild(double CurrentTime, float DeltaTime);
	void ConfirmFocused();

	// CenizaSettingsRows.cpp: the rows of each tab.
	void BuildGraphics();
	void BuildAudio();
	void BuildAccessibility();
	void BuildEnd();
	/** A row with a value: Set writes the chosen one into the settings. */
	void AddChoice(
		const TCHAR* Key, const TCHAR* HelpKey, const TArray<FText>& Values, int32 Index, TFunction<void(Ceniza::FSettings&, int32)> Set);
	void AddSwitch(const TCHAR* Key, const TCHAR* HelpKey, bool bValue, TFunction<void(Ceniza::FSettings&, bool)> Set);
	void AddButton(const TCHAR* Key, const TCHAR* HelpKey, const FSimpleDelegate& OnPressed, bool bDangerous = false);
	/** Puts a row in the list; its help shows while it has the focus. */
	void AddRow(const TSharedRef<SCenizaFocusable>& Row, const FText& Title, const TCHAR* HelpKey);
	void AskRestore();

	// CenizaSettingsBindings.cpp: the controls tab and the reassignment of keys.
	void BuildControls();
	void StartCapture(SCenizaBindingRow* Row);
	void Capture(const FString& KeyName);
	void EndCapture();
	void RefreshBindings();
	void AskResetControls();

	TSharedPtr<SCenizaList> List;
	TArray<TSharedPtr<SCenizaBindingRow>> BindingRows;
	TSharedPtr<STextBlock> HelpTitle;
	TSharedPtr<STextBlock> HelpText;
	FSimpleDelegate OnLeave;
	FSimpleDelegate OnClearData;
	FSimpleDelegate OnReadNotice;
	FCenizaQuestion OnAsk;
	ECenizaSettingsTab Tab = ECenizaSettingsTab::Graphics;
	/** The row and box that wait for a key; null when none does. */
	SCenizaBindingRow* CaptureRow = nullptr;
	int32 CaptureSlot = INDEX_NONE;
	bool bShowCorrupt = false;
	bool bSaveFailed = false;
	bool bCanClearData = false;
	bool bRebuildPending = false;
};
