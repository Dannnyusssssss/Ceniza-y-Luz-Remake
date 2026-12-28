#include "CenizaBootIntro.h"
#include "CenizaTestFlags.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;

namespace
{
	constexpr double Frame = 1.0 / 120.0;

	/** The light the layer shows over the ink: the logotype, the spark and its halo, as strong as the layer is. */
	float LightOf(const FBootIntroFrame& Shown)
	{
		return (Shown.Logo + Shown.Spark + Shown.Halo) * Shown.Layer;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBootIntroSafetyTest, "CenizaYLuz.Logic.BootIntro.SafeInEverySetting", CENIZA_LOGIC_TEST_FLAGS)
bool FBootIntroSafetyTest::RunTest(const FString& Parameters)
{
	for (int32 Case = 0; Case < 4; ++Case)
	{
		const FBootIntroOptions Options{(Case & 1) != 0, (Case & 2) != 0};
		const FString Name = FString::Printf(TEXT("Still %d, calm %d"), Options.bReduceMotion ? 1 : 0, Options.bReduceFlashing ? 1 : 0);
		FBootIntro Intro;
		Intro.Start(Options);

		FBootIntroFrame Last = Intro.Evaluate();
		TestEqual(Name + TEXT(": starts covering the screen"), Last.Layer, 1.0f);
		TestEqual(Name + TEXT(": starts with no light"), LightOf(Last), 0.0f);
		double Elapsed = 0.0;
		double SparkFrom = -1.0;
		double SparkTo = -1.0;
		int32 Turns = 0;
		bool bRising = true;
		float WorstStep = 0.0f;
		while (Intro.IsRunning() && Elapsed < 5.0)
		{
			Intro.Advance(Frame);
			Elapsed += Frame;
			const FBootIntroFrame Now = Intro.Evaluate();
			const float Change = LightOf(Now) - LightOf(Last);
			if (bRising && Change < -KINDA_SMALL_NUMBER)
			{
				bRising = false;
				++Turns;
			}
			else if (!bRising && Change > KINDA_SMALL_NUMBER)
			{
				bRising = true;
				++Turns;
			}
			WorstStep = FMath::Max3(WorstStep, FMath::Abs(Now.Spark - Last.Spark), FMath::Abs(Now.Logo - Last.Logo));
			SparkFrom = SparkFrom < 0.0 && Now.Spark > 0.0f ? Elapsed : SparkFrom;
			SparkTo = SparkTo < 0.0 && Now.Spark >= 0.999f ? Elapsed : SparkTo;
			if (Now.Layer < 1.0f)
			{
				TestTrue(
					Name + TEXT(": nothing is left on the ink when it opens"), Now.Logo == 0.0f && Now.Spark == 0.0f && Now.Ash == 0.0f);
			}
			if (Options.bReduceMotion)
			{
				TestTrue(Name + TEXT(": no flakes and nothing travels"), Now.Ash == 0.0f && Now.Drift == 0.0f);
			}
			if (Options.bReduceFlashing)
			{
				TestEqual(Name + TEXT(": no halo"), Now.Halo, 0.0f);
			}
			Last = Now;
		}
		TestTrue(Name + TEXT(": lasts between 2 and 2.5 s"), Elapsed >= 2.0 && Elapsed <= 2.5);
		TestEqual(Name + TEXT(": the light rises once and then only falls"), Turns, 1);
		TestTrue(Name + TEXT(": the spark takes at least 0.4 s to come on"), SparkTo - SparkFrom >= 0.4);
		// The quickest rise is SmoothStep over LogoIn: never a jump from one frame to the next.
		TestTrue(Name + TEXT(": no jump in the light"), WorstStep < 0.05f);
		TestEqual(Name + TEXT(": ends open"), Last.Layer, 0.0f);
	}

	FBootIntro Calm;
	Calm.Start({false, true});
	FBootIntro Plain;
	Plain.Start({false, false});
	for (int32 Step = 0; Step < 8; ++Step)
	{
		Calm.Advance(0.1);
		Plain.Advance(0.1);
	}
	TestTrue(TEXT("With reduced flashing the spark comes on more slowly"), Calm.Evaluate().Spark < Plain.Evaluate().Spark);
	TestTrue(TEXT("Without it there is a halo and ash"), Plain.Evaluate().Halo > 0.0f && Plain.Evaluate().Ash > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBootIntroSkipTest, "CenizaYLuz.Logic.BootIntro.Skip", CENIZA_LOGIC_TEST_FLAGS)
bool FBootIntroSkipTest::RunTest(const FString& Parameters)
{
	FBootIntro Intro;
	TestFalse(TEXT("Not running before it starts"), Intro.IsRunning());
	Intro.Skip();
	TestFalse(TEXT("Nothing to skip"), Intro.WasSkipped());

	Intro.Start({});
	Intro.Advance(0.1);
	Intro.Advance(0.1);
	const FBootIntroFrame Before = Intro.Evaluate();
	Intro.Skip();
	const FBootIntroFrame After = Intro.Evaluate();
	TestTrue(TEXT("Skipped"), Intro.WasSkipped() && Intro.IsRunning());
	TestEqual(TEXT("Nothing on screen changes at once: the logotype"), After.Logo, Before.Logo);
	TestEqual(TEXT("The spark"), After.Spark, Before.Spark);
	TestEqual(TEXT("The layer"), After.Layer, Before.Layer);
	double Elapsed = 0.0;
	while (Intro.IsRunning() && Elapsed < 5.0)
	{
		Intro.Advance(Frame);
		Elapsed += Frame;
		const FBootIntroFrame Leaving = Intro.Evaluate();
		TestTrue(TEXT("What was left only goes out"), Leaving.Spark <= Before.Spark && Leaving.Logo <= Before.Logo);
		Intro.Skip();
	}
	TestTrue(TEXT("Gone with a short fade"), Elapsed >= 0.65 && Elapsed <= 0.75);

	Intro.Start({});
	TestTrue(TEXT("It can start again"), Intro.IsRunning() && !Intro.WasSkipped());
	Intro.Advance(100.0);
	TestTrue(TEXT("One long frame does not swallow it"), Intro.GetElapsed() <= 0.1 + KINDA_SMALL_NUMBER);
	Intro.Advance(-1.0);
	TestTrue(TEXT("The clock never goes back"), Intro.GetElapsed() >= 0.1 - KINDA_SMALL_NUMBER);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
