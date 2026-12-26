#include "CenizaObstacles.h"

namespace Ceniza
{
	FDashWorld FZoneObstacles::DashWorld() const
	{
		FDashWorld World;
		World.Solids = Solids;
		World.Cracks = Cracks;
		World.Barriers = Barriers;
		World.Bounds = Bounds;
		World.PlayerRadius = PlayerRadius;
		return World;
	}

	FCrackWorld FZoneObstacles::CrackWorld() const
	{
		return {Cracks, AllSolids, PlayerRadius};
	}

	void BuildObstacles(const FGameCatalog& Catalog, FName Zone, const FProgress& Progress, FZoneObstacles& Out)
	{
		Out.Solids.Reset();
		Out.Barriers.Reset();
		Out.AllSolids.Reset();
		Out.Cracks.Reset();
		Out.Bounds = FBox2D(ForceInit);
		Out.PlayerRadius = Catalog.PlayerRadius;
		const FZoneDef* Def = Catalog.FindZone(Zone);
		if (!Def || !Def->HasShape())
		{
			return;
		}
		Out.Bounds = Def->Bounds;
		Out.Cracks = Def->Cracks;
		Out.Solids = Def->Walls;
		for (const FGateDef& Gate : Catalog.Gates)
		{
			if (Gate.Zone != Zone || !IsUsableBox(Gate.Area) || Progress.IsGateOpen(Gate.Id))
			{
				continue;
			}
			if (Gate.Kind == EGateKind::Shatter)
			{
				Out.Barriers.Add({Gate.Id, Gate.Area});
			}
			else
			{
				Out.Solids.Add(Gate.Area);
			}
		}
		Out.AllSolids = Out.Solids;
		for (const FDashBarrier& Barrier : Out.Barriers)
		{
			Out.AllSolids.Add(Barrier.Area);
		}
	}
} // namespace Ceniza
