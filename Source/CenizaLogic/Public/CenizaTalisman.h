#pragma once

#include "CoreMinimal.h"

#include "CenizaCombatKit.h"
#include "CenizaGuardianParams.h"

/*
 * The talismans: what is owned, what is worn and what each one does. A talisman is an item of type Special; only a worn one
 * has any effect. What is worn is part of FProgress (and of the save); these are the only functions that change it.
 */
namespace Ceniza
{
	struct FGameCatalog;
	struct FProgress;
	class FPlayerMotion;

	/** Most slots the data may give. */
	inline constexpr int32 MaxTalismanSlots = 2;

	/** Numbers of the talismans (Data/Balance.csv, group Talisman). */
	struct FTalismanRules
	{
		/** Talismans that can be worn at once. */
		int32 Slots = 0;
		/** Embers: fraction of the wait between rolls. */
		double DodgeCooldownFactor = 1.0;
		/** Spark Amulet: charges of the Pulse added, and blows of the Blade that give one back. */
		int32 ChargeBonus = 0;
		int32 ChargeHitsPerCharge = 0;
		/** Firm Stone: seconds nothing hurts after a potion. */
		double PotionGuardTime = 0.0;
		/** Seeker Pendant: what the sparks of the enemies are multiplied by. */
		double SparkFactor = 1.0;
		/** Echo Seal: the damage factor of the counter-attack. */
		double CounterDamageFactor = 1.0;
		/** Break Shard: seconds added to the broken armour and to the stagger. */
		double BreakArmorDownBonus = 0.0;
		double BreakStaggerBonus = 0.0;
	};

	enum class ETalismanResult : uint8
	{
		Ok,
		/** Not a talisman of the data. */
		Unknown,
		NotOwned,
		AlreadyEquipped,
		/** Every slot is taken: replace one. */
		SlotsFull,
		/** The one to take off or to replace is not worn. */
		NotEquipped,
		/** An attack is being played: talismans are not changed in the middle of one. */
		MidAttack,
	};

	/**
	 * True while an attack is being played: a swing of the Blade, or the gesture of the Pulse (PulseAge seconds since the last
	 * shot, PulseGesture long). A pause keeps it as it was: it is over once play goes on.
	 */
	CENIZALOGIC_API bool IsAttackPlaying(const FPlayerMotion& Motion, double PulseAge, double PulseGesture);

	CENIZALOGIC_API bool IsTalisman(const FGameCatalog& Catalog, FName Item);

	/** The talismans owned (worn or not), in the order of the data. */
	CENIZALOGIC_API void ListOwnedTalismans(const FProgress& Progress, const FGameCatalog& Catalog, TArray<FName>& Out);

	/*
	 * The three changes. bMidAttack (IsAttackPlaying): the answer is MidAttack and nothing changes.
	 */

	/** Puts one on, in the first free slot. Nothing changes unless the result is Ok. */
	CENIZALOGIC_API ETalismanResult EquipTalisman(FProgress& Progress, const FGameCatalog& Catalog, FName Item, bool bMidAttack = false);

	/** Takes one off; the ones after it move up a slot. */
	CENIZALOGIC_API ETalismanResult UnequipTalisman(FProgress& Progress, FName Item, bool bMidAttack = false);

	/** Puts Item on in the slot of Worn, which is taken off. Nothing changes unless the result is Ok. */
	CENIZALOGIC_API ETalismanResult ReplaceTalisman(
		FProgress& Progress, const FGameCatalog& Catalog, FName Worn, FName Item, bool bMidAttack = false);

	/** The combat kit of the data as the worn talismans leave it. */
	CENIZALOGIC_API FCombatKitParams CombatKitFor(const FProgress& Progress, const FGameCatalog& Catalog);

	/** Seconds of protection a potion gives now (0 without the Firm Stone). */
	CENIZALOGIC_API double PotionGuardTimeFor(const FProgress& Progress, const FGameCatalog& Catalog);

	/** What the Dash adds when it breaks an armour. */
	CENIZALOGIC_API FGuardianBreakBonus BreakBonusFor(const FProgress& Progress, const FGameCatalog& Catalog);

	/**
	 * The sparks an enemy really drops out of Count. Carry keeps the fraction not yet given (start it at 0), so many small
	 * drops add up to the same share as a big one.
	 */
	CENIZALOGIC_API int32 ScaleSparkDrop(const FProgress& Progress, const FGameCatalog& Catalog, int32 Count, double& Carry);
} // namespace Ceniza
