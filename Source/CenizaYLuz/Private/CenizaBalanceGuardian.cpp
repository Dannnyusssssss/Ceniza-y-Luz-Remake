#include "CenizaBalance.h"

#include "CenizaBalanceReader.h"

namespace CenizaBalance
{
	namespace
	{
		constexpr const TCHAR* GuardianRows[] = {
			TEXT("GuardianView.SweepImpact"),
			TEXT("GuardianView.SweepActiveEnd"),
			TEXT("GuardianView.SpikesImpact"),
			TEXT("GuardianView.SpikesActiveEnd"),
			TEXT("GuardianView.ShardsImpact"),
			TEXT("GuardianView.ShardsActiveEnd"),
			TEXT("GuardianView.ClipFade"),
			TEXT("GuardianView.ArmorHideAt"),
			TEXT("GuardianView.GlowAsleep"),
			TEXT("GuardianView.GlowArmored"),
			TEXT("GuardianView.GlowDying"),
			TEXT("GuardianView.DimFrom"),
			TEXT("GuardianView.DimTo"),
			TEXT("GuardianView.FadeFrom"),
			TEXT("GuardianView.MarkFadeIn"),
			TEXT("GuardianView.MarkFadeOut"),
			TEXT("GuardianView.ShardMarkRadius"),
			TEXT("GuardianView.SpikeBuried"),
			TEXT("GuardianView.SpikeRise"),
			TEXT("GuardianView.SpikeSink"),
			TEXT("GuardianView.ShardLaunchHeight"),
			TEXT("GuardianView.ShardHeight"),
			TEXT("GuardianView.ShardDrop"),
			TEXT("GuardianView.LockMarkHeight"),
			TEXT("GuardianView.MessageRepeat"),
			TEXT("GuardianView.CameraHideRadius"),
			TEXT("GuardianView.CameraShowRadius"),
			TEXT("GuardianView.CameraHideHeight"),
			TEXT("GuardianView.CameraHideHold"),
		};
	} // namespace

	TConstArrayView<const TCHAR*> GetRequiredGuardianRows()
	{
		return MakeArrayView(GuardianRows);
	}

	bool LoadGuardianView(const UDataTable* Table, Ceniza::FGuardianViewParams& Out, TArray<FName>* OutMissing)
	{
		if (!Table)
		{
			return false;
		}
		FRowReader Read(*Table, OutMissing);
		const auto Set = [&Read](double& Field, const TCHAR* Name)
		{
			const int32 Before = Read.MissingCount;
			const double Value = Read.Get(Name);
			if (Read.MissingCount == Before)
			{
				Field = Value;
			}
		};
		Set(Out.Sweep.Impact, TEXT("GuardianView.SweepImpact"));
		Set(Out.Sweep.ActiveEnd, TEXT("GuardianView.SweepActiveEnd"));
		Set(Out.Spikes.Impact, TEXT("GuardianView.SpikesImpact"));
		Set(Out.Spikes.ActiveEnd, TEXT("GuardianView.SpikesActiveEnd"));
		Set(Out.Shards.Impact, TEXT("GuardianView.ShardsImpact"));
		Set(Out.Shards.ActiveEnd, TEXT("GuardianView.ShardsActiveEnd"));
		Set(Out.ClipFade, TEXT("GuardianView.ClipFade"));
		Set(Out.ArmorHideAt, TEXT("GuardianView.ArmorHideAt"));
		Set(Out.GlowAsleep, TEXT("GuardianView.GlowAsleep"));
		Set(Out.GlowArmored, TEXT("GuardianView.GlowArmored"));
		Set(Out.GlowDying, TEXT("GuardianView.GlowDying"));
		Set(Out.DimFrom, TEXT("GuardianView.DimFrom"));
		Set(Out.DimTo, TEXT("GuardianView.DimTo"));
		Set(Out.FadeFrom, TEXT("GuardianView.FadeFrom"));
		Set(Out.MarkFadeIn, TEXT("GuardianView.MarkFadeIn"));
		Set(Out.MarkFadeOut, TEXT("GuardianView.MarkFadeOut"));
		Set(Out.ShardMarkRadius, TEXT("GuardianView.ShardMarkRadius"));
		Set(Out.SpikeBuried, TEXT("GuardianView.SpikeBuried"));
		Set(Out.SpikeRise, TEXT("GuardianView.SpikeRise"));
		Set(Out.SpikeSink, TEXT("GuardianView.SpikeSink"));
		Set(Out.ShardLaunchHeight, TEXT("GuardianView.ShardLaunchHeight"));
		Set(Out.ShardHeight, TEXT("GuardianView.ShardHeight"));
		Set(Out.ShardDrop, TEXT("GuardianView.ShardDrop"));
		Set(Out.LockMarkHeight, TEXT("GuardianView.LockMarkHeight"));
		Set(Out.MessageRepeat, TEXT("GuardianView.MessageRepeat"));
		Set(Out.CameraHideRadius, TEXT("GuardianView.CameraHideRadius"));
		Set(Out.CameraShowRadius, TEXT("GuardianView.CameraShowRadius"));
		Set(Out.CameraHideHeight, TEXT("GuardianView.CameraHideHeight"));
		Set(Out.CameraHideHold, TEXT("GuardianView.CameraHideHold"));
		return Read.MissingCount == 0;
	}

	bool LoadGuardianView(Ceniza::FGuardianViewParams& Out)
	{
		const UDataTable* Table = LoadBalanceTable();
		TArray<FName> Missing;
		if (!LoadGuardianView(Table, Out, &Missing))
		{
			LogMissingRows(Missing);
			return false;
		}
		return true;
	}
} // namespace CenizaBalance
