#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

#include "CenizaGuardian.h"
#include "CenizaGuardianParams.h"
#include "CenizaLogicEvent.h"
#include "CenizaRng.h"

namespace Ceniza
{
	struct FBossRoomDef;
	struct FGameCatalog;

	/** Rows of Data/Enemies.csv the Guardian calls. */
	namespace SummonKinds
	{
		CENIZALOGIC_API extern const FName Brumilla;
		CENIZALOGIC_API extern const FName Acechador;
	} // namespace SummonKinds

	/** One enemy to put into the room. */
	struct FGuardianSummonOrder
	{
		FName Kind;
		FVector2D Position = FVector2D::ZeroVector;
		/** Toward the player, in radians. */
		double Yaw = 0.0;
		/** Share of the health of its kind. */
		double HealthFactor = 1.0;
	};

	/** What the fight around the boss needs to know in one step. */
	struct FGuardianEncounterInput
	{
		FVector2D PlayerPos = FVector2D::ZeroVector;
		double PlayerRadius = 0.0;
		bool bPlayerAlive = true;
		/** Called enemies still alive (appearing or fighting, not fading). */
		int32 SummonsAlive = 0;
	};

	/** What a step asks of the game layer. */
	struct FGuardianEncounterOutput
	{
		/** Every called enemy still in play fades into ash. */
		bool bDismiss = false;
		TArray<FGuardianSummonOrder, TInlineAllocator<MaxGuardianSummons>> Summons;

		void Reset()
		{
			bDismiss = false;
			Summons.Reset();
		}
	};

	/** Asked of the world: true if a body of this kind can stand at Spot (walkable floor, with a way to the rest of the room). */
	using FIsSummonSpotClear = TFunctionRef<bool(FName Kind, const FVector2D& Spot)>;

	/**
	 * The doorway the barrier shuts: the gate of the boss's zone that stands just outside its room, on the low X side the player
	 * comes in by. Not valid if there is none.
	 */
	CENIZALOGIC_API FBox2D FindBossDoor(const FGameCatalog& Catalog, const FBossRoomDef& Room);

	/**
	 * The fight around the Guardian, beside its own state machine (FGuardian): the barrier that shuts the way in while the fight is
	 * on, and the enemies it calls. It only reads the boss. The barrier is never saved: every new fight starts open. It owns no
	 * engine state and does not allocate; the spots come from its own seeded rng.
	 */
	class CENIZALOGIC_API FGuardianEncounter
	{
	public:
		/** A new fight: open, nothing called. Room is the boss room and Door what the barrier shuts (FindBossDoor). */
		void Setup(const FGuardianEncounterParams& InParams, const FBox2D& InRoom, const FBox2D& InDoor, int32 InBossId, uint64 Seed);

		/**
		 * One step, after the boss's own. Closes the barrier behind a player who is past CloseX, and calls enemies at the change of
		 * stage and, once, under SecondAt if none is left. With the boss asleep, fading or gone, or the player down or outside the
		 * barrier, it opens it (and dismisses what was called). Out is reset first.
		 */
		void Step(const FGuardian& Boss, const FGuardianEncounterInput& In, FIsSummonSpotClear IsClear, int64 StepIndex,
			TArray<FLogicEvent>& Events, FGuardianEncounterOutput& Out);

		/** Any way out of the fight: the barrier opens and what was called is dismissed. Out is reset first. */
		void Release(int64 StepIndex, TArray<FLogicEvent>& Events, FGuardianEncounterOutput& Out);

		/** The boss is asleep and whole again: it may call once more. */
		void Rearm();

		bool IsSealed() const { return bSealed; }

		/** What the barrier covers while closed; not valid while open. */
		FBox2D GetSealArea() const { return bSealed ? Door : FBox2D(ForceInit); }

		const FBox2D& GetDoor() const { return Door; }

	private:
		void StepSeal(const FGuardianEncounterInput& In, int64 StepIndex, TArray<FLogicEvent>& Events);
		void CallEnemies(const FGuardian& Boss, const FGuardianEncounterInput& In, FIsSummonSpotClear IsClear, int64 StepIndex,
			TArray<FLogicEvent>& Events, FGuardianEncounterOutput& Out);
		bool FindSpot(const FGuardian& Boss, const FGuardianEncounterInput& In, FName Kind, FIsSummonSpotClear IsClear,
			const FGuardianEncounterOutput& Taken, FVector2D& OutSpot);
		void Emit(ELogicEventType Type, int64 StepIndex, TArray<FLogicEvent>& Events, float Value = 0.0f) const;

		FGuardianEncounterParams Params;
		FBox2D Room{ForceInit};
		FBox2D Door{ForceInit};
		FRng Rng{0};
		int32 BossId = INDEX_NONE;
		bool bSealed = false;
		/** The call of the change of stage and the one under SecondAt were used. */
		bool bStageCalled = false;
		bool bSecondCalled = false;
		/** Something was called and not dismissed yet. */
		bool bCalled = false;
	};
} // namespace Ceniza
