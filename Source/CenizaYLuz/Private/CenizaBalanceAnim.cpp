#include "CenizaBalance.h"

#include "CenizaBalanceReader.h"

namespace CenizaBalance
{
	namespace
	{
		constexpr const TCHAR* AnimRows[] = {
			TEXT("Anim.BlendLocomotion"),
			TEXT("Anim.BlendAction"),
			TEXT("Player.WalkSpeed"),
			TEXT("Player.RunSpeed"),
			TEXT("Face.BlinkIntervalMin"),
			TEXT("Face.BlinkIntervalMax"),
			TEXT("Face.BlinkDuration"),
			TEXT("Face.EffortHold"),
		};
	} // namespace

	TConstArrayView<const TCHAR*> GetRequiredAnimRows()
	{
		return MakeArrayView(AnimRows);
	}

	bool LoadAnimTuning(const UDataTable* Table, FCenizaAnimTuning& Out, TArray<FName>* OutMissing)
	{
		if (!Table)
		{
			return false;
		}
		FRowReader Read(*Table, OutMissing);
		Out.Anim.BlendLocomotion = Read.Get(TEXT("Anim.BlendLocomotion"));
		Out.Anim.BlendAction = Read.Get(TEXT("Anim.BlendAction"));
		Out.Anim.WalkSpeed = Read.Get(TEXT("Player.WalkSpeed"));
		Out.Anim.RunSpeed = Read.Get(TEXT("Player.RunSpeed"));
		Out.Face.BlinkIntervalMin = Read.Get(TEXT("Face.BlinkIntervalMin"));
		Out.Face.BlinkIntervalMax = Read.Get(TEXT("Face.BlinkIntervalMax"));
		Out.Face.BlinkDuration = Read.Get(TEXT("Face.BlinkDuration"));
		Out.Face.EffortHold = Read.Get(TEXT("Face.EffortHold"));
		return Read.MissingCount == 0;
	}

	bool LoadAnimTuning(FCenizaAnimTuning& Out)
	{
		const UDataTable* Table = LoadBalanceTable();
		TArray<FName> Missing;
		if (!LoadAnimTuning(Table, Out, &Missing))
		{
			LogMissingRows(Missing);
			return false;
		}
		return true;
	}
} // namespace CenizaBalance
