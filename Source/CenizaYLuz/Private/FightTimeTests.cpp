#include "CenizaFightSim.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

DEFINE_LOG_CATEGORY_STATIC(LogCenizaFightTimes, Log, All);

using namespace Ceniza;
using namespace CenizaFightSim;

/*
 * How long each foe takes to fall at each temple of the Blade, played out with the numbers of Data/ and written to the log. The
 * checks are limits the balance must stay inside, not the times of today: the Pulse is no short cut, the temple helps, common
 * enemies are no sponges, the heavy one and the boss are no pushovers, and what the boss calls is pressure, not a wall.
 */

namespace
{
	constexpr auto FightTimeFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr int32 Temples = 5;
	constexpr uint64 Seeds[] = {20261228, 7, 99};
	/** Limits, in seconds from the first harm to the fall. */
	constexpr double CommonAtMost = 6.0;
	constexpr double HeavyAtMost = 20.0;
	constexpr double HeavyAtLeast = 1.5;
	constexpr double BossAtMost = 150.0;
	constexpr double BossAtLeast = 12.0;
	/** What two steps and a freeze may move a time. */
	constexpr double TimeSlack = 0.1;
	const TCHAR* const StyleNames[StyleCount] = {TEXT("blade"), TEXT("blade+counter"), TEXT("pulse"), TEXT("mix"), TEXT("mix+counter")};

	/** The fights of one foe with one style: mean time over the seeds at each temple. */
	struct FRow
	{
		double Seconds[Temples] = {};
		double Total[Temples] = {};
		double Blows[Temples] = {};
		double PerfectDodges = 0.0;
		double PulseShare[Temples] = {};
		double Summoned = 0.0;
		/** How many of the fights of each temple were won. */
		int32 Won[Temples] = {};

		bool AlwaysWins() const
		{
			for (const int32 Count : Won)
			{
				if (Count != UE_ARRAY_COUNT(Seeds))
				{
					return false;
				}
			}
			return true;
		}

		bool NeverWins() const
		{
			for (const int32 Count : Won)
			{
				if (Count != 0)
				{
					return false;
				}
			}
			return true;
		}
	};

	FRow Measure(TFunctionRef<FResult(int32 Temple, uint64 Seed)> Fight)
	{
		FRow Row;
		for (int32 Temple = 0; Temple < Temples; ++Temple)
		{
			for (const uint64 Seed : Seeds)
			{
				const FResult Result = Fight(Temple + 1, Seed);
				const double Share = 1.0 / UE_ARRAY_COUNT(Seeds);
				Row.Won[Temple] += Result.bWon ? 1 : 0;
				Row.Seconds[Temple] += Result.Seconds * Share;
				Row.Total[Temple] += Result.Total * Share;
				Row.Blows[Temple] += Result.Blows * Share;
				Row.PerfectDodges += Result.PerfectDodges * Share / Temples;
				Row.Summoned += Result.Summoned * Share / Temples;
				const double Harm = Result.BladeDamage + Result.PulseDamage;
				Row.PulseShare[Temple] += (Harm > 0.0 ? Result.PulseDamage / Harm : 0.0) * Share;
			}
		}
		return Row;
	}

	void Report(const FString& Foe, EStyle Style, const FRow& Row)
	{
		FString Times;
		FString Blows;
		FString Totals;
		for (int32 Temple = 0; Temple < Temples; ++Temple)
		{
			Times += Row.Won[Temple] > 0 ? FString::Printf(TEXT(" %6.1f"), Row.Seconds[Temple]) : FString(TEXT("  never"));
			Totals += Row.Won[Temple] > 0 ? FString::Printf(TEXT(" %6.1f"), Row.Total[Temple]) : FString(TEXT("  never"));
			Blows += FString::Printf(TEXT(" %4.1f"), Row.Blows[Temple]);
		}
		UE_LOG(LogCenizaFightTimes, Display,
			TEXT("%-10s %-14s time (s), temple 1-5:%s | whole fight:%s | blows taken:%s | perfect dodges %.1f, Pulse share %.0f%%-%.0f%%, "
				 "called %.1f"),
			*Foe, StyleNames[static_cast<int32>(Style)], *Times, *Totals, *Blows, Row.PerfectDodges, Row.PulseShare[0] * 100.0,
			Row.PulseShare[Temples - 1] * 100.0, Row.Summoned);
	}

	/** The styles that must always bring a foe down. */
	constexpr EStyle BladeStyles[] = {EStyle::Blade, EStyle::BladeCounter, EStyle::Mix, EStyle::MixCounter};

	const FRow& Of(const FRow (&Rows)[StyleCount], EStyle Style)
	{
		return Rows[static_cast<int32>(Style)];
	}

	/** What every foe has to meet, whoever it is. */
	void CheckFoe(FAutomationTestBase& Test, const TCHAR* Foe, const FRow (&Rows)[StyleCount], double AtLeast, double AtMost)
	{
		const auto Check = [&Test, Foe](const TCHAR* What, int32 Temple, bool bMet)
		{ Test.TestTrue(FString::Printf(TEXT("%s, temple %d: %s"), Foe, Temple + 1, What), bMet); };
		for (const EStyle Style : BladeStyles)
		{
			const FRow& Row = Of(Rows, Style);
			Test.TestTrue(FString::Printf(TEXT("%s: the Blade always brings it down (%s)"), Foe, StyleNames[static_cast<int32>(Style)]),
				Row.AlwaysWins());
			for (int32 Temple = 0; Temple < Temples; ++Temple)
			{
				Check(TEXT("within the limits"), Temple, Row.Seconds[Temple] <= AtMost && Row.Seconds[Temple] + TimeSlack >= AtLeast);
			}
		}
		const FRow& Blade = Of(Rows, EStyle::Blade);
		const FRow& Pulse = Of(Rows, EStyle::Pulse);
		for (int32 Temple = 0; Temple < Temples; ++Temple)
		{
			Check(TEXT("the Pulse alone does not kill faster than the Blade"), Temple,
				Pulse.Won[Temple] == 0 || Pulse.Seconds[Temple] + TimeSlack >= Blade.Seconds[Temple]);
			Check(TEXT("a higher temple is never slower"), Temple,
				Temple == 0 || Blade.Seconds[Temple] <= Blade.Seconds[Temple - 1] + TimeSlack);
			Check(TEXT("adding the Pulse to the Blade does not cost time"), Temple,
				Of(Rows, EStyle::Mix).Total[Temple] <= Blade.Total[Temple] + 0.5);
			Check(TEXT("waiting to counter does not double the fight"), Temple,
				Of(Rows, EStyle::BladeCounter).Total[Temple] <= 2.0 * Blade.Total[Temple]);
		}
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyFightTimesTest, "CenizaYLuz.Data.Balance.TimesToDefeatTheEnemies", FightTimeFlags)
bool FEnemyFightTimesTest::RunTest(const FString& Parameters)
{
	FSimData Data;
	if (!TestTrue(TEXT("The data can be read"), Data.Load(*this)))
	{
		return false;
	}
	const TCHAR* const Kinds[] = {TEXT("Brumilla"), TEXT("Acechador"), TEXT("Tirador"), TEXT("Coloso")};
	for (const TCHAR* Kind : Kinds)
	{
		FRow Rows[StyleCount];
		for (int32 Index = 0; Index < StyleCount; ++Index)
		{
			const EStyle Style = static_cast<EStyle>(Index);
			Rows[Index] = Measure([&Data, Kind, Style](int32 Temple, uint64 Seed) { return FightEnemy(Data, Kind, Temple, Style, Seed); });
			Report(Kind, Style, Rows[Index]);
		}
		const bool bHeavy = FCString::Strcmp(Kind, TEXT("Coloso")) == 0;
		CheckFoe(*this, Kind, Rows, bHeavy ? HeavyAtLeast : 0.0, bHeavy ? HeavyAtMost : CommonAtMost);
		if (bHeavy)
		{
			const FRow& Blade = Of(Rows, EStyle::Blade);
			const FRow& Counter = Of(Rows, EStyle::BladeCounter);
			TestTrue(TEXT("The Coloso never falls to the Pulse alone"), Of(Rows, EStyle::Pulse).NeverWins());
			TestTrue(TEXT("The temple tells on it"), Blade.Seconds[Temples - 1] <= 0.75 * Blade.Seconds[0]);
			TestTrue(TEXT("Its warnings give perfect dodges"), Counter.PerfectDodges > 0.0);
			TestTrue(TEXT("And rolling at them saves blows"), Counter.Blows[0] < Blade.Blows[0]);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGuardianFightTimesTest, "CenizaYLuz.Data.Balance.TimesToDefeatTheGuardian", FightTimeFlags)
bool FGuardianFightTimesTest::RunTest(const FString& Parameters)
{
	FSimData Data;
	if (!TestTrue(TEXT("The data can be read"), Data.Load(*this)))
	{
		return false;
	}
	FRow Alone[StyleCount];
	FRow Called[StyleCount];
	for (const bool bSummons : {false, true})
	{
		FRow(&Rows)[StyleCount] = bSummons ? Called : Alone;
		for (int32 Index = 0; Index < StyleCount; ++Index)
		{
			const EStyle Style = static_cast<EStyle>(Index);
			Rows[Index] =
				Measure([&Data, Style, bSummons](int32 Temple, uint64 Seed) { return FightGuardian(Data, Temple, Style, bSummons, Seed); });
			const TCHAR* Foe = bSummons ? TEXT("Guardian+2") : TEXT("Guardian");
			Report(Foe, Style, Rows[Index]);
		}
		CheckFoe(*this, bSummons ? TEXT("Guardian and what it calls") : TEXT("Guardian"), Rows, BossAtLeast, BossAtMost);
		TestTrue(TEXT("The Guardian never falls to the Pulse alone"), Of(Rows, EStyle::Pulse).NeverWins());
		TestTrue(TEXT("The temple tells on it"), Of(Rows, EStyle::Blade).Seconds[Temples - 1] <= 0.75 * Of(Rows, EStyle::Blade).Seconds[0]);
		TestTrue(TEXT("The Pulse helps against it"), Of(Rows, EStyle::Mix).Total[0] < Of(Rows, EStyle::Blade).Total[0]);
		TestTrue(TEXT("Its warnings give perfect dodges"), Of(Rows, EStyle::BladeCounter).PerfectDodges > 0.0);
		TestTrue(TEXT("And rolling at them saves blows"), Of(Rows, EStyle::BladeCounter).Blows[0] < Of(Rows, EStyle::Blade).Blows[0]);
	}
	for (const EStyle Style : BladeStyles)
	{
		TestTrue(TEXT("It calls its two only when asked to"), Of(Called, Style).Summoned >= 2.0 && Of(Alone, Style).Summoned == 0.0);
		for (int32 Temple = 0; Temple < Temples; ++Temple)
		{
			const double Without = Of(Alone, Style).Total[Temple];
			const double With = Of(Called, Style).Total[Temple];
			TestTrue(FString::Printf(
						 TEXT("Temple %d: what it calls adds time, not half a fight more (%.1f s, %.1f s)"), Temple + 1, Without, With),
				With + TimeSlack >= Without && With <= 1.5 * Without);
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
