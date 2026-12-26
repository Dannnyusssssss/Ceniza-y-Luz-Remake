#include "CenizaObjectives.h"

#include "CenizaAbility.h"

namespace Ceniza
{
	FName CurrentObjective(const FProgress& Progress)
	{
		// Ids of the data, in the order the adventure asks for them.
		const auto Solved = [&Progress](const TCHAR* Id) { return Progress.IsPuzzleSolved(FName(Id)); };
		const auto Open = [&Progress](const TCHAR* Id) { return Progress.IsGateOpen(FName(Id)); };
		const auto Taken = [&Progress](const TCHAR* Id) { return Progress.IsChestOpen(FName(Id)); };
		const bool bInCave = Progress.Place.Zone == FName(TEXT("Cueva"));

		if (!Progress.HasFlag(StoryFlags::BladeTaken))
		{
			return TEXT("Objective.Blade");
		}
		if (!Solved(TEXT("Bosque.Bloque")))
		{
			return Progress.Place.Zone == FName(TEXT("Lumbre")) ? TEXT("Objective.Forest") : TEXT("Objective.Blocks");
		}
		if (!Taken(TEXT("Bosque.Llave")))
		{
			return TEXT("Objective.Key");
		}
		if (!Open(TEXT("Bosque.PuertaClaro")))
		{
			return TEXT("Objective.Clearing");
		}
		if (!Taken(TEXT("Bosque.Sello")))
		{
			return TEXT("Objective.Seal");
		}
		if (!Open(TEXT("Bosque.Bruma")))
		{
			return TEXT("Objective.Mist");
		}
		if (!Solved(TEXT("Cienaga.Bloques")))
		{
			return TEXT("Objective.MarshBlocks");
		}
		if (!Progress.HasAbility(AbilityIds::Pulse))
		{
			return TEXT("Objective.Pulse");
		}
		if (!Solved(TEXT("Cienaga.Antorchas")))
		{
			return TEXT("Objective.Torches");
		}
		if (!Solved(TEXT("Cueva.Prismas")))
		{
			return bInCave ? TEXT("Objective.Prisms") : TEXT("Objective.Cave");
		}
		if (!Progress.HasAbility(AbilityIds::Dash))
		{
			return TEXT("Objective.Impulse");
		}
		if (!Open(TEXT("Cueva.Cristal")))
		{
			return TEXT("Objective.Crack");
		}
		if (!Progress.IsBossDefeated(BossIds::Guardian))
		{
			return TEXT("Objective.Guardian");
		}
		return TEXT("Objective.FortressSealed");
	}
} // namespace Ceniza
