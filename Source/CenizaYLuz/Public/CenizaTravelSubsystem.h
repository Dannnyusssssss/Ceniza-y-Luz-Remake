#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "CenizaTextFormat.h"
#include "CenizaTravel.h"

#include "CenizaTravelSubsystem.generated.h"

class ACenizaPlayerCharacter;
class ACenizaPlayerController;
class FCenizaTravelInput;
class SCenizaTravelLayer;
class SWidget;
class UWorld;
struct FCenizaKit;
struct FCenizaTravelCardText;
struct FCenizaUiDevice;

namespace Ceniza
{
	struct FExitDef;
}

/**
 * The one owner of every change of level: exits, coming back after falling, new and saved games, the arena and the way back to
 * the title. It outlives the level, keeps the time line (Ceniza::FTravelTimeline), puts the travel card and the name of the
 * zone on screen, holds the character and the input while it lasts and brings the player back if the destination does not
 * open. Nobody else opens a level (a test reads the sources to see to it).
 *
 * It only ticks while a journey is under way.
 */
UCLASS()
class CENIZAYLUZ_API UCenizaTravelSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/*
	 * Each of these starts a journey and answers false, changing nothing, while another one has the control.
	 */

	/** Through an exit: the progress has already moved to the destination and been saved. */
	bool LeaveByExit(const Ceniza::FExitDef& Exit);

	/** Coming back after falling, to a beacon of another zone. */
	bool Respawn(FName FromZone, FName ToZone);

	/** A new or saved game, from the menu. */
	bool EnterAdventure(FName ToZone);

	bool OpenArena();

	bool OpenTitle();

	/** True while the player has no control: from the step out of a zone to the moment it is given back. */
	bool IsTravelling() const { return Timeline.IsControlLocked(); }

	/** The same, asked from a world: enemies, the boss and their shots stand still while it holds. */
	static bool HoldsWorld(const UWorld* World);

	/** The name of the zone is on screen (or about to): the objective, the boss's panel and the notices wait. */
	bool IsBannerUp() const { return Timeline.IsBannerUp(); }

	float GetHudAlpha() const { return static_cast<float>(Timeline.GetHudAlpha()); }

	/** A line the HUD must show once (a journey that failed). */
	bool TakeNotice(FText& Out);

#if !UE_BUILD_SHIPPING
	/** Development: seconds the next level changes block for, and a destination that does not exist (1: checked, 2: unchecked). */
	void DebugSetDelay(double Seconds) { DebugDelay = FMath::Clamp(Seconds, 0.0, 60.0); }
	void DebugSetFailure(int32 Mode) { DebugFailure = FMath::Clamp(Mode, 0, 2); }

	/** Development: the card ("Card", "Failed") or the name of a zone ("Banner") held still, for pictures; "Off" takes it away. */
	/** TextSize stays for the pieces of later journeys too, until another call. */
	void DebugShow(const FString& What, FName From, FName To, int32 TextSize);

	const Ceniza::FTravelTimeline& DebugTimeline() const { return Timeline; }
	/** Seconds from the start of the last journey to the control being back, and its blocking load. */
	double DebugControlSeconds() const { return LastControlSeconds; }
	double DebugLoadSeconds() const { return LastLoadSeconds; }
	/** True while something of a journey is left on screen. */
	bool DebugHasLayer() const { return Layer.IsValid(); }
#endif

private:
	enum class ETarget : uint8
	{
		Zone,
		Arena,
		Title,
	};

	enum class ELoad : uint8
	{
		None,
		/** Waiting a few frames, so the complete card has been drawn. */
		Pending,
		/** The level was asked for. */
		Loading,
		/** It is there; waiting for it to be fit to be seen. */
		Settling,
	};

	enum class EWalk : uint8
	{
		None,
		Out,
		In,
	};

	struct FTrip
	{
		ETarget Target = ETarget::Zone;
		FName FromZone;
		FName ToZone;
		/** Where a failure puts the player back, in FromZone. */
		FName ReturnEntry;
		/** Straight out through the exit. */
		FVector2D Heading = FVector2D::ZeroVector;
		FString MapPath;
	};

	/** CenizaTravelSubsystem.cpp (CenizaTravelScreen.cpp for what is drawn). */
	bool Begin(Ceniza::ETravelKind Kind, const FTrip& NewTrip);
	bool Tick(float DeltaTime);
	void DriveCharacter();
	void OnControlReturned();
	void WatchBanner();
	/** bHeld: at full strength and grown, for pictures. */
	void ShowBanner(bool bHeld = false);
	void RemoveBanner();
	void ShowLayer(const FCenizaTravelCardText& Card);
	void RemoveLayer();
	void TakeInput();
	void ReleaseInput();
	void StopTicking();
	void OnActivationChanged(bool bActive);
	FCenizaKit MakeKit() const;
	FText ZoneName(FName Zone) const;
	/** The name of a zone as a sentence takes it ("al Bosque de Luciérnagas", "la Cueva de Prisma"). */
	FText ZonePhrase(FName Zone, Ceniza::EPlaceForm Form) const;
	FCenizaTravelCardText MakeCard(Ceniza::ETravelKind Kind, const FTrip& ForTrip) const;
	ACenizaPlayerController* GetController() const;
	ACenizaPlayerCharacter* GetHero() const;

	/** CenizaTravelLoad.cpp: the only place that changes level. */
	void LoadDestination();
	void CheckDestination(double Delta);
	bool IsDestinationReady() const;
	void Recover(const TCHAR* Why);
	void OnMapLoaded(UWorld* World);
	void OnTravelFailed(UWorld* World, ETravelFailure::Type Type, const FString& Reason);

	/** Frames the finished card is drawn before the blocking load. */
	static constexpr int32 FramesBeforeLoad = 3;

	Ceniza::FTravelTimeline Timeline;
	FTrip Trip;
	ELoad Load = ELoad::None;
	EWalk Walk = EWalk::None;
	int32 FramesToLoad = 0;
	int32 ReadyFrames = 0;
	double WaitSeconds = 0.0;
	double LastTick = 0.0;
	double LoadAskedAt = 0.0;
	double LastLoadSeconds = 0.0;
	double LastControlSeconds = 0.0;
	/** A failure to be handled on the next frame. */
	bool bLoadFailed = false;
	/** The way back is being taken: a second failure goes to the title. */
	bool bRecovering = false;
	bool bFocusLost = false;
	bool bControlHeld = false;
	FText PendingNotice;

	TWeakObjectPtr<ACenizaPlayerCharacter> LockedHero;
	TSharedPtr<SCenizaTravelLayer> Layer;
	TSharedPtr<SWidget> Banner;
	TSharedPtr<FCenizaTravelInput> Input;
	TSharedPtr<FCenizaUiDevice> Device;
	FTSTicker::FDelegateHandle TickHandle;
	FDelegateHandle MapHandle;
	FDelegateHandle FailureHandle;
	FDelegateHandle ActivationHandle;

#if !UE_BUILD_SHIPPING
	double DebugDelay = 0.0;
	int32 DebugFailure = 0;
	/** Text size of the pieces held for pictures; the player's setting if none. */
	int32 DebugTextSize = INDEX_NONE;
#endif
};
