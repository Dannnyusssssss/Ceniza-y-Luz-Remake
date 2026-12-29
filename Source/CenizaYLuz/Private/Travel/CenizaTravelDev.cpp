// Development only: forced slow loads and failures, and the pieces of a journey held still for pictures. Not in Shipping.
#include "CenizaTravelSubsystem.h"

#if !UE_BUILD_SHIPPING

#include "CenizaAdventureSubsystem.h"
#include "CenizaCatalog.h"
#include "CenizaPlayerCharacter.h"
#include "CenizaTextSubsystem.h"
#include "CenizaTravelRules.h"
#include "CenizaZoneSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#include "../UI/Travel/SCenizaTravelLayer.h"

/*
 *   Ceniza.Travel.Delay <seconds>           the next level changes block for this long (0: off; 5 and 15 are the tests)
 *   Ceniza.Travel.Fail <0|1|2>              the next destination does not exist (1: seen before opening, 2: by the engine)
 *   Ceniza.Travel.Cross <ExitId>            puts the character at this exit of the zone, so it takes it
 *   Ceniza.Travel.Show <Card|Failed|Banner|Off> [From|-] [To]   held still, for pictures
 */

void UCenizaTravelSubsystem::DebugShow(const FString& What, FName From, FName To, int32 TextSize)
{
	if (Timeline.GetPhase() != Ceniza::ETravelPhase::Idle)
	{
		return;
	}
	RemoveLayer();
	RemoveBanner();
	DebugTextSize = TextSize;
	FTrip Shown;
	Shown.FromZone = From;
	Shown.ToZone = To;
	if (To == TEXT("Arena"))
	{
		// Like the real journey there: no zone to name, only the phrase.
		Shown.Target = ETarget::Arena;
		Shown.FromZone = NAME_None;
		Shown.ToZone = NAME_None;
	}
	if (What == TEXT("Card") || What == TEXT("Failed"))
	{
		ShowLayer(MakeCard(Ceniza::ETravelKind::Exit, Shown));
		if (Layer.IsValid())
		{
			// The attributes read the idle time line: fixed values replace them.
			Layer->DebugHold(What == TEXT("Failed"));
			const UCenizaTextSubsystem* Texts = GetGameInstance()->GetSubsystem<UCenizaTextSubsystem>();
			if (What == TEXT("Failed") && Texts)
			{
				Layer->SetFailureMessage(FText::Format(
					Texts->Get(TEXT("Travel.Failed")), ZonePhrase(To, Ceniza::EPlaceForm::The), ZonePhrase(From, Ceniza::EPlaceForm::To)));
			}
		}
	}
	else if (What == TEXT("Banner"))
	{
		Trip = Shown;
		ShowBanner(true);
	}
}

namespace
{
	UCenizaTravelSubsystem* Journeys(const UWorld* World)
	{
		const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
		return Instance ? Instance->GetSubsystem<UCenizaTravelSubsystem>() : nullptr;
	}

	void SetDelay(const TArray<FString>& Args, UWorld* World)
	{
		if (UCenizaTravelSubsystem* Travel = Journeys(World); Travel && Args.Num() == 1 && Args[0].IsNumeric())
		{
			Travel->DebugSetDelay(FCString::Atod(*Args[0]));
		}
	}

	void SetFailure(const TArray<FString>& Args, UWorld* World)
	{
		if (UCenizaTravelSubsystem* Travel = Journeys(World); Travel && Args.Num() == 1 && Args[0].IsNumeric())
		{
			Travel->DebugSetFailure(FCString::Atoi(*Args[0]));
		}
	}

	void Show(const TArray<FString>& Args, UWorld* World)
	{
		UCenizaTravelSubsystem* Travel = Journeys(World);
		if (!Travel || Args.Num() < 1 || Args.Num() > 4)
		{
			UE_LOG(LogTemp, Warning, TEXT("Usage: Ceniza.Travel.Show <Card|Failed|Banner|Off> [From|-] [To] [0|1|2 text size]"));
			return;
		}
		const FName From = Args.Num() > 1 && Args[1] != TEXT("-") ? FName(*Args[1]) : FName();
		const FName To = Args.Num() > 2 ? FName(*Args[2]) : FName();
		const int32 TextSize = Args.Num() > 3 && Args[3].IsNumeric() ? FCString::Atoi(*Args[3]) : INDEX_NONE;
		Travel->DebugShow(Args[0], From, To, TextSize);
	}

	void Cross(const TArray<FString>& Args, UWorld* World)
	{
		const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
		UCenizaAdventureSubsystem* Adventure = Instance ? Instance->GetSubsystem<UCenizaAdventureSubsystem>() : nullptr;
		UCenizaZoneSubsystem* Zone = World ? World->GetSubsystem<UCenizaZoneSubsystem>() : nullptr;
		const Ceniza::FGameCatalog* Catalog = Adventure ? Adventure->GetCatalog() : nullptr;
		const Ceniza::FExitDef* Exit = Catalog && Args.Num() == 1 ? Catalog->FindExit(FName(*Args[0])) : nullptr;
		if (!Zone || !Exit || Adventure->ZoneOfWorld(*World) != Exit->Zone)
		{
			UE_LOG(LogTemp, Warning, TEXT("Ceniza.Travel.Cross <ExitId>: an exit of the zone being played."));
			return;
		}
		const Ceniza::FZoneDef* Here = Catalog->FindZone(Exit->Zone);
		const FVector2D Heading = Here ? Ceniza::ExitHeading(Here->Bounds, Exit->Area) : FVector2D::ZeroVector;
		const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X));
		// Outside first, so the exit is armed; a frame later, touching it.
		const double HalfDepth = FMath::Abs(Exit->Area.GetExtent() | Heading);
		const FVector2D Outside = Exit->Area.GetCenter() - Heading * (HalfDepth + Catalog->PlayerRadius + 120.0);
		const FVector2D Touching = Exit->Area.GetCenter() - Heading * (HalfDepth + Catalog->PlayerRadius - 5.0);
		Zone->DebugPlace(Outside, Yaw);
		const TWeakObjectPtr<UCenizaZoneSubsystem> Weak(Zone);
		int32 Frames = 3;
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
			[Weak, Touching, Yaw, Frames](float) mutable
			{
				if (--Frames > 0)
				{
					return true;
				}
				if (Weak.IsValid())
				{
					Weak->DebugPlace(Touching, Yaw);
				}
				return false;
			}));
	}

	FAutoConsoleCommandWithWorldAndArgs DelayCommand(TEXT("Ceniza.Travel.Delay"),
		TEXT("The next level changes block for this many seconds. Usage: Ceniza.Travel.Delay <seconds>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetDelay));

	FAutoConsoleCommandWithWorldAndArgs FailCommand(TEXT("Ceniza.Travel.Fail"),
		TEXT("The next destination does not open. Usage: Ceniza.Travel.Fail <0|1|2>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetFailure));

	FAutoConsoleCommandWithWorldAndArgs ShowCommand(TEXT("Ceniza.Travel.Show"),
		TEXT("Holds a piece of a journey on screen. Usage: Ceniza.Travel.Show <Card|Failed|Banner|Off> [From|-] [To] [size]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Show));

	FAutoConsoleCommandWithWorldAndArgs CrossCommand(TEXT("Ceniza.Travel.Cross"),
		TEXT("Takes an exit of the zone. Usage: Ceniza.Travel.Cross <ExitId>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Cross));
} // namespace

#endif
