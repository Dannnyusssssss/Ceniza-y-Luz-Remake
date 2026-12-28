#include "CenizaTravelRules.h"

namespace Ceniza
{
	FVector2D ExitHeading(const FBox2D& ZoneBounds, const FBox2D& ExitArea)
	{
		if (!ZoneBounds.bIsValid || !ExitArea.bIsValid)
		{
			return FVector2D::ZeroVector;
		}
		// An exit is a thin box across the way: the way goes along its short side, away from the middle of the zone.
		const FVector2D Size = ExitArea.GetSize();
		const FVector2D Outward = ExitArea.GetCenter() - ZoneBounds.GetCenter();
		if (Size.X <= Size.Y)
		{
			return FVector2D(Outward.X < 0.0 ? -1.0 : 1.0, 0.0);
		}
		return FVector2D(0.0, Outward.Y < 0.0 ? -1.0 : 1.0);
	}

	double SafeWalkDistance(double Wanted, double Step, TFunctionRef<bool(double)> IsSafe)
	{
		if (!FMath::IsFinite(Wanted) || !(Wanted > 0.0) || !(Step > 0.0))
		{
			return 0.0;
		}
		double Safe = 0.0;
		while (Safe < Wanted)
		{
			const double Next = FMath::Min(Safe + Step, Wanted);
			if (!IsSafe(Next))
			{
				break;
			}
			Safe = Next;
		}
		return Safe;
	}

	bool IsExitOpen(const FProgress& Progress, const FGameCatalog& Catalog, const FExitDef& Exit)
	{
		if (!Exit.Area.bIsValid)
		{
			return true;
		}
		const FVector2D Where = Exit.Area.GetCenter();
		for (const FGateDef& Gate : Catalog.Gates)
		{
			if (Gate.Zone == Exit.Zone && Gate.Area.bIsValid && !Progress.IsGateOpen(Gate.Id) &&
				FVector2D::Distance(Gate.Area.GetCenter(), Where) <= ExitGateReach)
			{
				return false;
			}
		}
		return true;
	}

	const FExitDef* FindExitNear(
		const FProgress& Progress, const FGameCatalog& Catalog, FName Zone, const FVector2D& Position, double Range)
	{
		for (const FExitDef& Exit : Catalog.Exits)
		{
			if (Exit.Zone == Zone && Exit.Area.bIsValid && Exit.Area.ComputeSquaredDistanceToPoint(Position) <= Range * Range &&
				IsExitOpen(Progress, Catalog, Exit))
			{
				return &Exit;
			}
		}
		return nullptr;
	}

	bool NearestArrival(const FGameCatalog& Catalog, FName Zone, const FVector2D& Position, FPlace& Out)
	{
		const FZoneDef* Def = Catalog.FindZone(Zone);
		if (!Def || Def->Entries.IsEmpty())
		{
			return false;
		}
		int32 Best = 0;
		double BestDistance = TNumericLimits<double>::Max();
		for (int32 Index = 0; Index < Def->Entries.Num(); ++Index)
		{
			if (Def->EntryPositions.IsValidIndex(Index))
			{
				const double Distance = FVector2D::DistSquared(Def->EntryPositions[Index], Position);
				if (Distance < BestDistance)
				{
					BestDistance = Distance;
					Best = Index;
				}
			}
		}
		Out = {Zone, Def->Entries[Best]};
		return true;
	}
} // namespace Ceniza
