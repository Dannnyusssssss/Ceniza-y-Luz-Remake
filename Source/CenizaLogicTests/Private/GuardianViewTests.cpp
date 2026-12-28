#include "CenizaDash.h"
#include "CenizaGuardianTestFight.h"
#include "CenizaGuardianView.h"
#include "CenizaPlayerStrike.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace Ceniza;
using namespace CenizaAbilityTest;

namespace
{
	/** Numbers like the data's: the marks of each clip match the timings of the test Guardian only by the mapping. */
	FGuardianViewParams ViewNumbers()
	{
		FGuardianViewParams View;
		View.Sweep = {1.2, 1.6};
		View.Spikes = {1.4, 1.9};
		View.Shards = {1.0, 1.3};
		View.ClipFade = 0.25;
		View.ArmorHideAt = 1.0;
		View.GlowAsleep = 0.45;
		View.GlowArmored = 1.3;
		View.GlowDying = 0.2;
		View.DimFrom = 1.6;
		View.DimTo = 2.2;
		View.FadeFrom = 1.3;
		View.MarkFadeIn = 0.12;
		View.MarkFadeOut = 0.25;
		View.SpikeRise = 0.12;
		View.SpikeSink = 0.4;
		View.ShardLaunchHeight = 230.0;
		View.ShardHeight = 110.0;
		View.ShardDrop = 500.0;
		View.CameraHideRadius = 260.0;
		View.CameraShowRadius = 320.0;
		View.CameraHideHeight = 450.0;
		View.CameraHideHold = 0.35;
		return View;
	}

	FGuardianClipLengths ClipLengths()
	{
		return {{3.0, 1.2, 1.8, 3.1, 2.97, 2.3, 1.8, 3.2, 0.4, 2.6}};
	}

	/** Runs the fight and the animator together. */
	struct FShow
	{
		FFight Fight;
		FGuardianAnimator Animator;
		FGuardianViewParams View = ViewNumbers();

		FShow() { Animator.Reset(View, ClipLengths(), Fight.Boss); }

		void Tick()
		{
			Fight.Tick();
			Animator.Step(TestDt, Fight.Boss);
		}

		bool RunUntil(EGuardianPhase Phase, double Limit = 60.0)
		{
			for (int32 Index = 0; Index < FMath::RoundToInt32(Limit / TestDt); ++Index)
			{
				if (Fight.Boss.GetPhase() == Phase)
				{
					return true;
				}
				Tick();
			}
			return false;
		}
	};
} // namespace

CENIZA_WORLD_TEST(FGuardianViewAttackTimeTest, "CenizaYLuz.Logic.GuardianView.TheClipStrikesWhenTheRuleDoes")
{
	const FGuardianTiming Timing = {1.15, 0.45, 1.5, 4.0};
	const FGuardianClipMarks Marks = {1.2, 1.6};
	const auto At = [&](EGuardianPhase Phase, double Seconds) { return GuardianAttackTime(Phase, Seconds, Timing, Marks, 3.1); };
	TestEqual(TEXT("From the start"), At(EGuardianPhase::Windup, 0.0), 0.0, 1.0e-9);
	TestEqual(TEXT("The blow as the warning ends"), At(EGuardianPhase::Windup, 1.15), 1.2, 1.0e-9);
	TestEqual(TEXT("And as the strike begins"), At(EGuardianPhase::Strike, 0.0), 1.2, 1.0e-9);
	TestEqual(TEXT("Over with the harmful part"), At(EGuardianPhase::Strike, 0.45), 1.6, 1.0e-9);
	TestEqual(TEXT("To the end of the clip"), At(EGuardianPhase::Recover, 1.5), 3.1, 1.0e-9);
	TestEqual(
		TEXT("Marks past a short clip stay inside it"), GuardianAttackTime(EGuardianPhase::Recover, 2.0, Timing, Marks, 1.0), 1.0, 1.0e-9);
	return true;
}

CENIZA_WORLD_TEST(FGuardianViewClipsTest, "CenizaYLuz.Logic.GuardianView.EachPhaseHasItsClip")
{
	FShow Show;
	Show.Fight.Player = FVector2D(0.0, 0.0);
	Show.Tick();
	TestTrue(TEXT("Asleep: the first frame of waking"), Show.Animator.GetClip() == EGuardianClip::Awaken &&
															Show.Animator.GetPose().Layers[0].Time == 0.0 &&
															Show.Animator.GetPose().Count == 1);
	Show.Fight.Player = FVector2D(500.0, 0.0);
	TestTrue(TEXT("Wakes"), Show.RunUntil(EGuardianPhase::Awakening));
	Show.Tick();
	TestTrue(TEXT("Opening"), Show.Animator.GetClip() == EGuardianClip::Awaken && Show.Animator.GetPose().Layers[0].Time > 0.0);
	TestTrue(TEXT("Stalks"), Show.RunUntil(EGuardianPhase::Stalk));
	Show.Tick();
	TestTrue(TEXT("Stands or walks"), Show.Animator.GetClip() == EGuardianClip::Idle || Show.Animator.GetClip() == EGuardianClip::Move);
	TestTrue(TEXT("Attacks"), Show.RunUntil(EGuardianPhase::Windup));
	Show.Animator.Step(TestDt, Show.Fight.Boss);
	TestTrue(TEXT("With the clip of the attack, fading in"),
		Show.Animator.GetClip() == EGuardianClip::Sweep && Show.Animator.GetPose().Count == 2);
	double Sum = 0.0;
	for (int32 Index = 0; Index < Show.Animator.GetPose().Count; ++Index)
	{
		Sum += Show.Animator.GetPose().Layers[Index].Weight;
	}
	TestEqual(TEXT("Weights add up to one"), Sum, 1.0, 1.0e-9);
	TestTrue(TEXT("Strikes"), Show.RunUntil(EGuardianPhase::Strike));
	Show.Tick();
	TestTrue(TEXT("From the impact mark"), Show.Animator.GetPose().Layers[0].Time >= Show.View.Sweep.Impact);
	return true;
}

CENIZA_WORLD_TEST(FGuardianViewFarWalkTest, "CenizaYLuz.Logic.GuardianView.ItWalksFasterWhenItHurries")
{
	FShow Show;
	// Just far enough, at the other end of the room.
	Show.Fight.Player = FVector2D(350.0, 0.0);
	TestTrue(TEXT("Stalks"), Show.RunUntil(EGuardianPhase::Stalk));
	Show.Tick();
	Show.Tick();
	const FGuardianParams& Params = Show.Fight.Boss.GetParams();
	TestTrue(TEXT("Walking"), Show.Animator.GetClip() == EGuardianClip::Move);
	TestEqual(TEXT("At the pace of its feet"), Show.Animator.GetPose().Layers[0].Time, TestDt * Params.FarSpeed / Params.Speed, 1.0e-6);
	return true;
}

CENIZA_WORLD_TEST(FGuardianViewHurtTest, "CenizaYLuz.Logic.GuardianView.AWoundNeverCutsAWarning")
{
	FShow Show;
	Show.RunUntil(EGuardianPhase::Stalk);
	Show.Tick();
	Show.Fight.Hit(10.0);
	Show.Tick();
	TestTrue(TEXT("It flinches while stalking"), Show.Animator.GetClip() == EGuardianClip::Hurt);
	Show.RunUntil(EGuardianPhase::Windup);
	Show.Fight.Hit(10.0);
	Show.Tick();
	TestTrue(TEXT("But not in a warning"), Show.Animator.GetClip() == EGuardianClip::Sweep);
	return true;
}

CENIZA_WORLD_TEST(FGuardianViewBreakingTest, "CenizaYLuz.Logic.GuardianView.AWoundNeverHidesTheArmourBreaking")
{
	FShow Show;
	TestTrue(TEXT("Broken"), Show.Fight.ToSecondStage() && Show.Fight.BreakArmor());
	Show.Tick();
	Show.Fight.Hit(10.0);
	Show.Tick();
	TestTrue(TEXT("The plates fall first"), Show.Animator.GetClip() == EGuardianClip::Stagger);
	Show.Fight.Run(Show.View.ArmorHideAt);
	Show.Fight.Hit(10.0);
	Show.Tick();
	TestTrue(TEXT("Then it flinches"), Show.Animator.GetClip() == EGuardianClip::Hurt);
	return true;
}

CENIZA_WORLD_TEST(FGuardianViewArmorTest, "CenizaYLuz.Logic.GuardianView.ArmorAndCoreFollowTheFight")
{
	FShow Show;
	const FGuardian& Boss = Show.Fight.Boss;
	TestEqual(TEXT("A dim core asleep"), GuardianCoreGlow(Boss, Show.View), 0.45, 1.0e-9);
	TestFalse(TEXT("No armour"), IsGuardianArmorShown(Boss, Show.View));
	TestTrue(TEXT("Second stage"), Show.Fight.ToSecondStage());
	TestTrue(TEXT("Armoured"), IsGuardianArmorShown(Boss, Show.View));
	TestEqual(TEXT("Brighter through the joints"), GuardianCoreGlow(Boss, Show.View), 1.3, 1.0e-9);
	TestTrue(TEXT("Broken"), Show.Fight.BreakArmor());
	TestTrue(TEXT("Still falling apart"), IsGuardianArmorShown(Boss, Show.View));
	Show.Fight.Run(1.1);
	TestFalse(TEXT("Gone"), IsGuardianArmorShown(Boss, Show.View));
	Show.Fight.Hit(10000.0);
	TestTrue(TEXT("Dying"), Boss.GetPhase() == EGuardianPhase::Dying);
	TestEqual(TEXT("Whole at first"), GuardianDissolve(Boss, Show.View), 0.0, 1.0e-9);
	Show.Fight.Run(2.3);
	TestTrue(TEXT("Fading"), GuardianDissolve(Boss, Show.View) > 0.5);
	TestEqual(TEXT("The core goes dim"), GuardianCoreGlow(Boss, Show.View), 0.2, 1.0e-6);
	Show.Fight.Run(1.0);
	TestEqual(TEXT("Gone"), GuardianDissolve(Boss, Show.View), 1.0, 1.0e-9);
	return true;
}

CENIZA_WORLD_TEST(FGuardianViewMarkTest, "CenizaYLuz.Logic.GuardianView.TheWarningCoversTheWholeDanger")
{
	FShow Show;
	const FGuardian& Boss = Show.Fight.Boss;
	TestFalse(TEXT("None asleep"), GetGuardianMark(Boss, Show.View).bShown);
	Show.RunUntil(EGuardianPhase::Windup);
	Show.Fight.Run(0.5);
	FGuardianMark Mark = GetGuardianMark(Boss, Show.View);
	TestTrue(TEXT("Filling"), Mark.bShown && !Mark.bActive && Mark.Progress > 0.3 && Mark.Progress < 0.7 && Mark.Opacity == 1.0);
	Show.RunUntil(EGuardianPhase::Strike);
	Mark = GetGuardianMark(Boss, Show.View);
	TestTrue(TEXT("Full while it harms"), Mark.bShown && Mark.bActive && Mark.Progress == 1.0 && Mark.Opacity == 1.0);
	Show.RunUntil(EGuardianPhase::Recover);
	Show.Fight.Run(0.1);
	Mark = GetGuardianMark(Boss, Show.View);
	TestTrue(TEXT("Going"), Mark.bShown && !Mark.bActive && Mark.Opacity > 0.0 && Mark.Opacity < 1.0);
	Show.Fight.Run(0.3);
	TestFalse(TEXT("Gone"), GetGuardianMark(Boss, Show.View).bShown);
	return true;
}

CENIZA_WORLD_TEST(FGuardianViewSpikesTest, "CenizaYLuz.Logic.GuardianView.SpikesBurstOutAsTheyStrike")
{
	FShow Show;
	const FGuardian& Boss = Show.Fight.Boss;
	// The test pattern: sweep, sweep, spikes.
	for (int32 Attack = 0; Attack < 3; ++Attack)
	{
		Show.RunUntil(EGuardianPhase::Stalk);
		Show.RunUntil(EGuardianPhase::Windup);
	}
	TestTrue(TEXT("Spikes are next"), Boss.GetAttack() == EGuardianAttack::Spikes && !Boss.GetSpikes().IsEmpty());
	TestEqual(TEXT("Buried during the warning"), GuardianSpikeRise(Boss, Show.View, false), 0.0, 1.0e-9);
	Show.RunUntil(EGuardianPhase::Strike);
	Show.Fight.Run(0.15);
	TestEqual(TEXT("Out at once"), GuardianSpikeRise(Boss, Show.View, false), 1.0, 1.0e-9);
	TestTrue(TEXT("Slowly with Reduce motion"), GuardianSpikeRise(Boss, Show.View, true) < 0.7);
	Show.RunUntil(EGuardianPhase::Recover);
	TestEqual(TEXT("Stay a while"), GuardianSpikeRise(Boss, Show.View, false), 1.0, 1.0e-9);
	Show.Fight.Run(Boss.GetParams().Spikes.Recover - 0.2);
	TestTrue(TEXT("Sinking"), GuardianSpikeRise(Boss, Show.View, false) < 1.0);
	return true;
}

CENIZA_WORLD_TEST(FGuardianViewBodyHideTest, "CenizaYLuz.Logic.GuardianView.TheBodyNeverSwallowsTheCamera")
{
	const FGuardianViewParams View = ViewNumbers();
	FGuardianBodyHide State;
	const auto At = [&State, &View](double Away, double Height, double Dt)
	{ return UpdateGuardianBodyHide(State, FVector(-Away, 0.0, Height), Dt, View); };
	TestFalse(TEXT("Seen from afar"), At(600.0, 200.0, TestDt));
	TestFalse(TEXT("And from above"), At(0.0, 600.0, TestDt));
	TestTrue(TEXT("Left out with the camera inside"), At(40.0, 200.0, TestDt));
	TestTrue(TEXT("Not back the moment the camera leaves"), At(600.0, 200.0, TestDt));
	TestTrue(TEXT("Nor just past the edge"), At(290.0, 200.0, View.CameraHideHold));
	TestFalse(TEXT("Back once clear"), At(600.0, 200.0, TestDt));

	// A camera that crosses the edge every step changes what is seen no more than three times a second.
	State = FGuardianBodyHide();
	int32 Changes = 0;
	bool bBefore = false;
	for (int32 Step = 0; Step < FMath::RoundToInt32(1.0 / TestDt); ++Step)
	{
		const bool bHidden = At(Step % 2 == 0 ? 40.0 : 600.0, 200.0, TestDt);
		Changes += bHidden != bBefore ? 1 : 0;
		bBefore = bHidden;
	}
	TestTrue(TEXT("No blinking"), Changes <= 3);
	return true;
}

CENIZA_WORLD_TEST(FGuardianShardHeightTest, "CenizaYLuz.Logic.GuardianView.ShardsComeDownToThePlayer")
{
	const FGuardianViewParams View = ViewNumbers();
	TestEqual(TEXT("From the core"), GuardianShardHeight(0.0, View), 230.0, 1.0e-9);
	TestEqual(TEXT("Down to the body"), GuardianShardHeight(900.0, View), 110.0, 1.0e-9);
	return true;
}

CENIZA_WORLD_TEST(FStrikeCutsProjectilesTest, "CenizaYLuz.Logic.Strike.TheBladeCutsShards")
{
	FProjectileField Field;
	const auto Add = [&Field](double X, double Y)
	{
		FProjectileSpawn Spawn;
		Spawn.Position = FVector2D(X, Y);
		Spawn.Speed = 100.0;
		Spawn.Radius = 30.0;
		Spawn.Lifetime = 2.0;
		Spawn.Damage = 2.0;
		return Field.Spawn(Spawn);
	};
	const int32 Front = Add(150.0, 0.0);
	Add(-150.0, 0.0);
	Add(600.0, 0.0);
	FStrikeSpec Strike;
	Strike.Range = 190.0;
	Strike.HalfArc = 1.1;
	Strike.SwingId = 1;
	TArray<int32, TInlineAllocator<MaxLiveProjectiles>> Cut;
	TestEqual(TEXT("A wall covers"), CutProjectiles(Strike, Field, Cut, [](const FVector2D&) { return true; }), 0);
	TestEqual(TEXT("Only the one in reach"), CutProjectiles(Strike, Field, Cut, [](const FVector2D&) { return false; }), 1);
	TestTrue(TEXT("The one in front"), Cut.Num() == 1 && Cut[0] == Front && Field.Num() == 2);
	return true;
}

CENIZA_WORLD_TEST(FDashBodyTest, "CenizaYLuz.Logic.Dash.GoesThroughABodyButNeverEndsInsideIt")
{
	const FSolidCircle Body{FVector2D(600.0, 0.0), 130.0};
	FDashWorld World;
	World.Bodies = MakeArrayView(&Body, 1);
	World.PlayerRadius = 40.0;
	// Would end at 650, inside it: it stops short.
	const FDashPlan Short = PlanDash(FVector2D::ZeroVector, FVector2D(1.0, 0.0), World, DashNumbers());
	TestTrue(TEXT("Stops before the body"), Short.bStarts && Short.To.X <= 600.0 - 170.0 && Short.To.X > 400.0);
	// Starting closer it comes out on the other side.
	const FDashPlan Through = PlanDash(FVector2D(300.0, 0.0), FVector2D(1.0, 0.0), World, DashNumbers());
	TestEqual(TEXT("Goes through"), Through.To.X, 950.0, 1.0e-6);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
