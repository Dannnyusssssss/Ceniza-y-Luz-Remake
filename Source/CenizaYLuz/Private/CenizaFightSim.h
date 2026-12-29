#pragma once

#include "CoreMinimal.h"

#include "CenizaBalance.h"
#include "CenizaCatalog.h"
#include "CenizaCombatKit.h"
#include "CenizaDash.h"
#include "CenizaEnemyData.h"
#include "CenizaPlayerHealth.h"
#include "CenizaPlayerMotion.h"
#include "CenizaPlayerStrike.h"
#include "CenizaPulse.h"

#if WITH_DEV_AUTOMATION_TESTS

class FAutomationTestBase;

/*
 * Fights played out with the rules of CenizaLogic and the numbers of Data/, to know how long each foe takes to fall. The player
 * is a simple script: it walks to the foe and holds the attack, casts the Pulse as its style says, rolls late at a warning if
 * it counts on the counter-attack, and dashes through the armour of the Guardian. Open floor, no talismans. Same seed, same fight.
 */
namespace CenizaFightSim
{
	/** What the player fights with. */
	enum class EStyle : uint8
	{
		/** The Blade and nothing else, never rolling. */
		Blade,
		/** The Blade, waiting out each warning to roll late and counter. */
		BladeCounter,
		/** The Pulse and nothing else, keeping away. */
		Pulse,
		/** The Blade, with a Pulse whenever it is out of reach or between combos. */
		Mix,
		MixCounter,
	};

	inline constexpr int32 StyleCount = 5;

	/** The tables of Data/ as the game reads them. */
	struct FSimData
	{
		Ceniza::FGameCatalog Catalog;
		TArray<FCenizaEnemyDef> Enemies;
		Ceniza::FEnemyRules Rules;
		FCenizaPlayerTuning Tuning;
		FCenizaHealthTuning Health;
		/** The freeze of a blow that lands, in seconds (Feedback.HitStop). */
		double HitStop = 0.0;

		bool Load(FAutomationTestBase& Test);
		const Ceniza::FEnemyParams* Find(FName Kind) const;
	};

	struct FResult
	{
		bool bWon = false;
		/** From the first harm done to the fall, freezes included. */
		double Seconds = 0.0;
		/** From the start of the fight (the walk to the foe included) to the fall. */
		double Total = 0.0;
		/** Blows the player took. */
		int32 Blows = 0;
		int32 PerfectDodges = 0;
		/** Enemies the boss called. */
		int32 Summoned = 0;
		double BladeDamage = 0.0;
		double PulseDamage = 0.0;
	};

	/** The foe the player is busy with, as it sees it in one step. */
	struct FSight
	{
		FVector2D Foe = FVector2D::ZeroVector;
		double FoeRadius = 0.0;
		bool bHittable = false;
		/** Its armour is on: blows and shots are wasted. */
		bool bArmored = false;
		/** A blow is coming: one who counters waits for it. */
		bool bWarned = false;
		/** The moment to roll. */
		bool bNow = false;
	};

	/** The player of a fight: the real motion, kit, Pulse, Dash and health, driven by the script. */
	class FSimPlayer
	{
	public:
		FSimPlayer(const FSimData& InData, EStyle InStyle, int32 Temple, const FVector2D& Start);

		bool Counters() const { return Style == EStyle::BladeCounter || Style == EStyle::MixCounter; }
		bool UsesBlade() const { return Style != EStyle::Pulse; }
		bool UsesPulse() const { return Style == EStyle::Pulse || Style == EStyle::Mix || Style == EStyle::MixCounter; }

		/** One step: the kit, the buttons, the body and the Pulse. bRooted: the Dash carries the body, nothing is pressed. */
		void Step(const FSight& Sight, const Ceniza::FCombatFacts& Facts, TConstArrayView<Ceniza::FPulseTarget> Targets, int64 StepIndex,
			bool bRooted = false);

		/** The blow of the swing under way, while its blade can hurt. */
		bool GetStrike(Ceniza::FStrikeSpec& Out) const;

		/** A blow reaches the player. True if it counted; else it was rolled through. */
		bool TakeBlow(double Quarters, const FVector2D& From, uint64 Attack, int64 StepIndex);

		/** An attack would have reached the player or where the roll started. */
		void Dodged(uint64 Attack, int64 StepIndex);

		/** Bodies do not overlap. */
		void KeepOutOf(const FVector2D& Centre, double Radius);

		bool IsInvulnerable() const { return Health.IsInvulnerable(Motion.IsInvulnerable(Data.Tuning.Player)); }

		const FSimData& Data;
		const EStyle Style;
		double Factor = 1.0;
		FVector2D Position = FVector2D::ZeroVector;
		Ceniza::FPlayerMotion Motion;
		Ceniza::FCombatKit Kit;
		Ceniza::FPulse Pulse;
		Ceniza::FDash Dash;
		Ceniza::FPlayerHealth Health;
		int32 Blows = 0;
		int32 PerfectDodges = 0;

	private:
		TArray<Ceniza::FLogicEvent> Events;
		/** Which way the next roll and the circling go. */
		double Turn = 1.0;
	};

	/** Keeps the time of a fight: from the first harm, plus the freezes of the blows that landed. */
	struct FClock
	{
		int64 First = 0;
		double Frozen = 0.0;
		int64 Last = 0;

		void Harm(int64 StepIndex)
		{
			First = First == 0 ? StepIndex : First;
			Last = StepIndex;
		}

		void Freeze(double Seconds) { Frozen += First != 0 ? Seconds : 0.0; }
		double SecondsAt(int64 StepIndex) const;
		/** True once nothing has hurt the foe for long: this fight is not going to be won. */
		bool IsStuck(int64 StepIndex) const;
	};

	/** One enemy of that kind, alone and already up, from six metres away. Temple 1 to 5. */
	FResult FightEnemy(const FSimData& Data, FName Kind, int32 Temple, EStyle Style, uint64 Seed);

	/** The Guardian in its room; bSummons: with the enemies it calls. */
	FResult FightGuardian(const FSimData& Data, int32 Temple, EStyle Style, bool bSummons, uint64 Seed);
} // namespace CenizaFightSim

#endif // WITH_DEV_AUTOMATION_TESTS
