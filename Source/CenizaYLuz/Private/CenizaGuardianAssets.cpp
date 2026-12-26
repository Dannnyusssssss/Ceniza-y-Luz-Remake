#include "CenizaGuardianAssets.h"

namespace CenizaGuardianAssets
{
	const TCHAR* const BodyMeshPath = TEXT("/Game/Characters/Enemies/Guardian/SK_Guardian.SK_Guardian");
	const TCHAR* const ArmorMeshPath = TEXT("/Game/Characters/Enemies/Guardian/SK_GuardianArmor.SK_GuardianArmor");
	const TCHAR* const SpikeMeshPath = TEXT("/Game/Characters/Enemies/Guardian/SM_GuardianSpike.SM_GuardianSpike");
	const TCHAR* const ShardMeshPath = TEXT("/Game/Characters/Enemies/Guardian/SM_GuardianShard.SM_GuardianShard");
	const TCHAR* const SweepMarkPath = TEXT("/Game/VFX/MI_GuardMark_Sweep.MI_GuardMark_Sweep");
	const TCHAR* const SpikeMarkPath = TEXT("/Game/VFX/MI_GuardMark_Spike.MI_GuardMark_Spike");
	const TCHAR* const ShardsMarkPath = TEXT("/Game/VFX/MI_GuardMark_Shards.MI_GuardMark_Shards");
	const TCHAR* const ArmorBreakPath = TEXT("/Game/VFX/NS_GuardianArmorBreak.NS_GuardianArmorBreak");
	const TCHAR* const ReducedArmorBreakPath = TEXT("/Game/VFX/NS_GuardianArmorBreak_Reduced.NS_GuardianArmorBreak_Reduced");

	FString ClipPath(Ceniza::EGuardianClip Clip)
	{
		static const TCHAR* const Names[Ceniza::GuardianClipCount] = {TEXT("Idle"), TEXT("Move"), TEXT("Awaken"), TEXT("Sweep"),
			TEXT("Spikes"), TEXT("Shards"), TEXT("Shield"), TEXT("Stagger"), TEXT("Hurt"), TEXT("Defeat")};
		const TCHAR* Name = Names[FMath::Clamp(static_cast<int32>(Clip), 0, Ceniza::GuardianClipCount - 1)];
		return FString::Printf(TEXT("/Game/Characters/Enemies/Guardian/A_Guardian_%s.A_Guardian_%s"), Name, Name);
	}
} // namespace CenizaGuardianAssets
