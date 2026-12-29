#include "CenizaCombatKit.h"
#include "CenizaGuardianParams.h"
#include "CenizaTalisman.h"
#include "CenizaWorldDataReader.h"

/*
 * The charges of Light, the perfect dodge, the counter-attack, the talismans and the fight around the boss in DT_Balance (part
 * of the catalog).
 */

namespace CenizaWorldData
{
	void ReadKitRules(Ceniza::FCombatKitParams& Out, TFunctionRef<double(const TCHAR*, double)> Read)
	{
		Out.Charges.Max = FMath::RoundToInt32(Read(TEXT("Charges.Max"), 0.0));
		Out.Charges.HitsPerCharge = FMath::RoundToInt32(Read(TEXT("Charges.HitsPerCharge"), 0.0));
		Out.Charges.PerfectDodgeGain = FMath::RoundToInt32(Read(TEXT("Charges.PerfectDodgeGain"), 0.0));
		Out.Charges.CalmRefillDelay = Read(TEXT("Charges.CalmRefillDelay"), 0.0);
		Out.PerfectDodge.Window = Read(TEXT("PerfectDodge.Window"), 0.0);
		Out.PerfectDodge.HitStop = Read(TEXT("PerfectDodge.HitStop"), 0.0);
		Out.Counter.Duration = Read(TEXT("Counter.Duration"), 0.0);
		Out.Counter.DamageFactor = Read(TEXT("Counter.DamageFactor"), 1.0);
	}

	void GetKitRows(TArray<FName>& Out)
	{
		for (const TCHAR* Name :
			{TEXT("Charges.Max"), TEXT("Charges.HitsPerCharge"), TEXT("Charges.PerfectDodgeGain"), TEXT("Charges.CalmRefillDelay"),
				TEXT("PerfectDodge.Window"), TEXT("PerfectDodge.HitStop"), TEXT("Counter.Duration"), TEXT("Counter.DamageFactor")})
		{
			Out.Add(Name);
		}
	}

	void ReadEncounterRules(Ceniza::FGuardianEncounterParams& Out, TFunctionRef<double(const TCHAR*, double)> Read)
	{
		// What cannot be read stays off.
		Out.CloseX = Read(TEXT("GuardianSeal.CloseX"), 0.0);
		Out.SecondAt = Read(TEXT("GuardianSummon.SecondAt"), 0.0);
		Out.HealthFactor = Read(TEXT("GuardianSummon.HealthFactor"), 1.0);
		Out.Brumillas = FMath::RoundToInt32(Read(TEXT("GuardianSummon.Brumillas"), 0.0));
		Out.Acechadores = FMath::RoundToInt32(Read(TEXT("GuardianSummon.Acechadores"), 0.0));
		Out.MaxActive = FMath::RoundToInt32(Read(TEXT("GuardianSummon.MaxActive"), 0.0));
		Out.MinPlayerDistance = Read(TEXT("GuardianSummon.MinPlayerDistance"), 0.0);
	}

	void GetEncounterRows(TArray<FName>& Out)
	{
		for (const TCHAR* Name : {TEXT("GuardianSeal.CloseX"), TEXT("GuardianSummon.SecondAt"), TEXT("GuardianSummon.HealthFactor"),
				 TEXT("GuardianSummon.Brumillas"), TEXT("GuardianSummon.Acechadores"), TEXT("GuardianSummon.MaxActive"),
				 TEXT("GuardianSummon.MinPlayerDistance")})
		{
			Out.Add(Name);
		}
	}

	void ReadTalismanRules(Ceniza::FTalismanRules& Out, TFunctionRef<double(const TCHAR*, double)> Read)
	{
		Out.Slots = FMath::RoundToInt32(Read(TEXT("Talisman.Slots"), 0.0));
		Out.DodgeCooldownFactor = Read(TEXT("Talisman.DodgeCooldownFactor"), 1.0);
		Out.ChargeBonus = FMath::RoundToInt32(Read(TEXT("Talisman.ChargeBonus"), 0.0));
		Out.ChargeHitsPerCharge = FMath::RoundToInt32(Read(TEXT("Talisman.ChargeHitsPerCharge"), 0.0));
		Out.PotionGuardTime = Read(TEXT("Talisman.PotionGuardTime"), 0.0);
		Out.SparkFactor = Read(TEXT("Talisman.SparkFactor"), 1.0);
		Out.CounterDamageFactor = Read(TEXT("Talisman.CounterDamageFactor"), 1.0);
		Out.BreakArmorDownBonus = Read(TEXT("Talisman.BreakArmorDownBonus"), 0.0);
		Out.BreakStaggerBonus = Read(TEXT("Talisman.BreakStaggerBonus"), 0.0);
	}

	void GetTalismanRows(TArray<FName>& Out)
	{
		for (const TCHAR* Name : {TEXT("Talisman.Slots"), TEXT("Talisman.DodgeCooldownFactor"), TEXT("Talisman.ChargeBonus"),
				 TEXT("Talisman.ChargeHitsPerCharge"), TEXT("Talisman.PotionGuardTime"), TEXT("Talisman.SparkFactor"),
				 TEXT("Talisman.CounterDamageFactor"), TEXT("Talisman.BreakArmorDownBonus"), TEXT("Talisman.BreakStaggerBonus")})
		{
			Out.Add(Name);
		}
	}
} // namespace CenizaWorldData
