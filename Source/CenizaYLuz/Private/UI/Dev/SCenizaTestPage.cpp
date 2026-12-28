#include "SCenizaTestPage.h"

#if !UE_BUILD_SHIPPING

#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "../Kit/SCenizaActionBar.h"
#include "../Kit/SCenizaActionIcon.h"
#include "../Kit/SCenizaList.h"
#include "../Kit/SCenizaModal.h"
#include "../Kit/SCenizaPanel.h"
#include "../Kit/SCenizaRowButton.h"
#include "../Kit/SCenizaSelector.h"
#include "../Kit/SCenizaThread.h"
#include "../Kit/SCenizaVeil.h"

using namespace CenizaUi;

namespace
{
	constexpr float MenuWidth = 560.0f;
	constexpr float PanelWidth = 540.0f;

	FText Words(const TCHAR* Text)
	{
		return FText::FromString(Text);
	}
} // namespace

void SCenizaTestPage::Construct(const FArguments& InArgs, const FCenizaKit& InKit)
{
	SCenizaPage::Construct(SCenizaPage::FArguments().OnBack(InArgs._OnBack), InKit);

	const TArray<FCenizaBarAction> Actions = {
		{ECenizaPrompt::Back, Words(TEXT("Volver")), InArgs._OnBack},
		{ECenizaPrompt::Confirm, Words(TEXT("Confirmar")), FSimpleDelegate::CreateSP(this, &SCenizaTestPage::ConfirmFocused)},
		{ECenizaPrompt::Tabs, Words(TEXT("Pestañas")), FSimpleDelegate()},
		{ECenizaPrompt::Secondary, Words(TEXT("Detalles")), FSimpleDelegate()},
	};

	SetPageContent(
		SNew(SOverlay) +
		// The veils: a column on the left that fades to the right, and a band at the foot that fades upwards.
		SOverlay::Slot()
			.HAlign(HAlign_Left)
			.Padding(0.0f)[SNew(SCenizaVeil)
					.Fade(FMargin(0.0f, 0.0f, Metric::VeilFade,
						0.0f))[SNew(SBox).WidthOverride(Metric::SafeSide + MenuWidth - Metric::VeilPadding)]] +
		SOverlay::Slot().VAlign(
			VAlign_Bottom)[SNew(SCenizaVeil).Fade(FMargin(0.0f, 96.0f, 0.0f, 0.0f))[SNew(SBox).HeightOverride(Metric::SafeTop)]] +
		SOverlay::Slot().Padding(Metric::SafeSide,
			Metric::SafeTop)[SNew(SVerticalBox) +
							 SVerticalBox::Slot().FillHeight(1.0f)[SNew(SHorizontalBox) +
																   SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(
																	   MenuWidth)[MakeMenuColumn(InArgs._OnOpenModal)]] +
																   SHorizontalBox::Slot().AutoWidth().Padding(Metric::Gap, 0.0f, 0.0f,
																	   0.0f)[SNew(SBox).WidthOverride(PanelWidth)[MakeStatesColumn()]] +
																   SHorizontalBox::Slot().AutoWidth().Padding(Metric::Gap, 0.0f, 0.0f,
																	   0.0f)[SNew(SBox).WidthOverride(PanelWidth)[MakeTypeColumn()]]] +
							 SVerticalBox::Slot().AutoHeight().Padding(0.0f, Metric::SmallGap, 0.0f, 0.0f)[MakeActionBar(Actions)]]);
}

TSharedRef<SWidget> SCenizaTestPage::MakeMenuColumn(const FSimpleDelegate& OnOpenModal)
{
	const TSharedRef<SCenizaList> List = SNew(SCenizaList).OverScene(true);
	const auto Add = [this, &List](const TSharedRef<SCenizaFocusable>& Item)
	{
		AddItem(Item, 0);
		List->AddItem(Item, FMargin(0.0f, 0.0f, 0.0f, Metric::SmallGap));
	};
	const auto Row = [this](const TCHAR* Label, FSimpleDelegate OnPressed = FSimpleDelegate())
	{ return SNew(SCenizaRowButton, Kit).Label(Words(Label)).OverScene(true).OnPressed(OnPressed); };

	const TSharedRef<SCenizaRowButton> Continue = Row(TEXT("Continuar"));
	Add(Continue);
	SetInitialItem(Continue);
	Add(Row(TEXT("Nueva partida"), OnOpenModal));
	Add(SNew(SCenizaRowButton, Kit)
			.Label(Words(TEXT("Partida dañada")))
			.Reason(Words(TEXT("No se puede leer esta partida. No se ha borrado.")))
			.Unavailable(true)
			.OverScene(true));
	Add(SNew(SCenizaRowButton, Kit).Label(Words(TEXT("Borrar partida y ajustes"))).Dangerous(true).OverScene(true));
	Add(SNew(SCenizaSelector, Kit)
			.Label(Words(TEXT("Texto")))
			.Values({Words(TEXT("Normal")), Words(TEXT("Grande")), Words(TEXT("Muy grande"))})
			.Index(static_cast<int32>(Kit.TextSize))
			.OverScene(true));
	Add(SNew(SCenizaSelector, Kit).Label(Words(TEXT("Daño"))).Values({Words(TEXT("Normal")), Words(TEXT("Reducido"))}).OverScene(true));
	Add(Row(TEXT("Abrir una ventana"), OnOpenModal));
	Add(Row(TEXT("¿Salir? ¡Adiós, pequeño ñandú!")));
	Add(Row(TEXT("Créditos")));
	SetColumnList(0, List);

	return SNew(SVerticalBox) +
		   SVerticalBox::Slot().AutoHeight().Padding(Metric::MarkGutter, 0.0f, 0.0f,
			   0.0f)[CenizaKit::Text(Kit, ETextStyle::Title, Words(TEXT("Piezas de interfaz")), Color::Cream(), true)] +
		   SVerticalBox::Slot().AutoHeight().Padding(Metric::MarkGutter, Metric::SmallGap)[SNew(SCenizaThread)] +
		   SVerticalBox::Slot().FillHeight(1.0f)[List];
}

TSharedRef<SWidget> SCenizaTestPage::MakeStatesColumn()
{
	const TSharedRef<SCenizaList> List = SNew(SCenizaList);
	const auto Heading = [this](const TCHAR* Text) { return CenizaKit::Text(Kit, ETextStyle::Label, Words(Text), Color::Mist()); };
	const auto Sample = [this, &List](const TCHAR* Label, ECenizaRowState State, bool bCard = false)
	{
		const bool bUnavailable = State == ECenizaRowState::Unavailable || State == ECenizaRowState::UnavailableFocus;
		List->Add(SNew(SCenizaRowButton, Kit)
					  .Label(Words(Label))
					  .Reason(Words(TEXT("Aún no tienes la llave.")))
					  .Unavailable(bUnavailable)
					  .Dangerous(State == ECenizaRowState::DangerFocus)
					  .Card(bCard)
					  .Preview(State),
			FMargin(0.0f, 0.0f, 0.0f, Metric::SmallGap));
	};

	List->Add(Heading(TEXT("ESTADOS")), FMargin(Metric::MarkGutter, 0.0f, 0.0f, Metric::SmallGap));
	Sample(TEXT("Reposo"), ECenizaRowState::Rest);
	Sample(TEXT("Con foco"), ECenizaRowState::Focus);
	Sample(TEXT("Pulsado"), ECenizaRowState::Pressed);
	Sample(TEXT("No disponible"), ECenizaRowState::Unavailable);
	Sample(TEXT("Sin llave, con foco"), ECenizaRowState::UnavailableFocus);
	Sample(TEXT("Peligroso"), ECenizaRowState::DangerFocus);
	Sample(TEXT("Tarjeta"), ECenizaRowState::Rest, true);

	// The player's own keys for a few actions, drawn for the device in use.
	const TSharedRef<SWrapBox> Keys = SNew(SWrapBox).UseAllottedSize(true);
	const auto Key = [this, &Keys](Ceniza::EGameAction Action, const TCHAR* Label)
	{
		const TSharedRef<STextBlock> Text = CenizaKit::Text(Kit, ETextStyle::Label, Words(Label), Color::Cream());
		Text->SetAutoWrapText(false);
		Keys->AddSlot().Padding(0.0f, 0.0f, Metric::Gap,
			Metric::SmallGap)[SNew(SHorizontalBox) +
							  SHorizontalBox::Slot().AutoWidth().VAlign(
								  VAlign_Center)[SNew(SCenizaActionIcon, Kit).Prompt(ECenizaPrompt::Game).Action(Action)] +
							  SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Metric::SmallGap, 0.0f, 0.0f, 0.0f)[Text]];
	};
	Key(Ceniza::EGameAction::Interact, TEXT("Hablar"));
	Key(Ceniza::EGameAction::Attack, TEXT("Atacar"));
	Key(Ceniza::EGameAction::Dodge, TEXT("Esquivar"));
	Key(Ceniza::EGameAction::MoveForward, TEXT("Avanzar"));
	Key(Ceniza::EGameAction::Pause, TEXT("Pausa"));
	List->Add(SNew(SCenizaThread), FMargin(Metric::MarkGutter, Metric::SmallGap));
	List->Add(Keys, FMargin(Metric::MarkGutter, 0.0f, 0.0f, 0.0f));

	return SNew(SCenizaPanel).Padding(FMargin(Metric::Gap))[List];
}

TSharedRef<SWidget> SCenizaTestPage::MakeTypeColumn()
{
	const TSharedRef<SCenizaList> List = SNew(SCenizaList);
	const auto Line = [this, &List](ETextStyle Style, const TCHAR* Text, const FLinearColor& Color = Color::Cream())
	{ List->Add(CenizaKit::Text(Kit, Style, Words(Text), Color), FMargin(Metric::MarkGutter, 0.0f, 0.0f, Metric::SmallGap)); };

	Line(ETextStyle::Zone, TEXT("Ciénaga"));
	Line(ETextStyle::Title, TEXT("¿Dónde estás?"));
	Line(ETextStyle::Character, TEXT("Alba y Ciro"), Color::CiroText());
	Line(ETextStyle::Button, TEXT("Botón: ¡Adelante!"));
	List->Add(CenizaKit::Paragraph(Kit, ETextStyle::Body,
				  Words(TEXT("Cuerpo: «La Bruma no perdona» — dijo Óscar. ¿Y tú? ¡Más allá del pingüino, ÁÉÍÓÚÜÑ…!")), Color::Cream()),
		FMargin(Metric::MarkGutter, 0.0f, 0.0f, Metric::SmallGap));
	Line(ETextStyle::Data, TEXT("Dato: 1.250 Chispas · 3/5"), Color::Light());
	Line(ETextStyle::Label, TEXT("ETIQUETA: OBJETIVO"), Color::Mist());
	Line(ETextStyle::Label, TEXT("No disponible (apagado)"), Color::Muted());

	const auto Accent = [this, &List, &Line](const TCHAR* Text, const FLinearColor& Color)
	{
		Line(ETextStyle::Label, Text, Color);
		List->Add(SNew(SCenizaThread).Color(Color).SparkColor(Color), FMargin(Metric::MarkGutter, 0.0f, 0.0f, Metric::SmallGap));
	};
	Accent(TEXT("Lumbre"), Color::ZoneVillage());
	Accent(TEXT("Bosque de Luciérnagas"), Color::ZoneWoods());
	Accent(TEXT("Ciénaga"), Color::ZoneSwamp());
	Accent(TEXT("Cueva del Prisma"), Color::ZoneCave());

	Line(ETextStyle::Label, TEXT("LISTA"), Color::Mist());
	const TCHAR* const Items[] = {TEXT("Poción de salud"), TEXT("Fragmento de corazón"), TEXT("Talismán de ceniza"),
		TEXT("Llave del santuario"), TEXT("Hebra de luz"), TEXT("Piedra de afilar")};
	for (const TCHAR* Item : Items)
	{
		const TSharedRef<SCenizaRowButton> Row = SNew(SCenizaRowButton, Kit).Label(Words(Item)).Card(true);
		AddItem(Row, 1);
		List->AddItem(Row, FMargin(0.0f, 0.0f, 0.0f, Metric::SmallGap));
	}
	SetColumnList(1, List);

	return SNew(SCenizaPanel).Padding(FMargin(Metric::Gap))[List];
}

void SCenizaTestPage::ConfirmFocused()
{
	Handle(Ceniza::EUiCommand::Confirm);
	ReleaseConfirm();
}

TSharedRef<SCenizaPage> SCenizaTestPage::MakeSampleModal(const FCenizaKit& Kit, FSimpleDelegate OnClose)
{
	const TArray<FCenizaModalChoice> Choices = {
		{Words(TEXT("Empezar")), true, OnClose},
		{Words(TEXT("Cancelar")), false, OnClose},
	};
	return SNew(SCenizaModal, Kit)
		.Title(Words(TEXT("¿Empezar con Alba?")))
		.Message(Words(TEXT("La partida guardada se perderá. ¡Esta decisión no se puede deshacer!")))
		.Choices(Choices)
		.InitialChoice(1)
		.ConfirmHint(Words(TEXT("Confirmar")))
		.BackHint(Words(TEXT("Volver")))
		.OnBack(OnClose);
}

#endif
