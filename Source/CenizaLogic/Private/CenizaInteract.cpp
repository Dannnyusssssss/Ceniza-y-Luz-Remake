#include "CenizaInteract.h"

#include "CenizaProgress.h"

namespace Ceniza
{
	double InteractReach(const FInteractable& Item, const FInteractRules& Rules)
	{
		switch (Item.Kind)
		{
			case EInteractKind::Gate:
				return Item.HalfSize + Rules.Reach * Rules.GateReachFactor;
			case EInteractKind::Block:
				return Item.HalfSize + Rules.Reach * Rules.BlockReachFactor;
			case EInteractKind::Altar:
			case EInteractKind::Shrine:
				return Rules.Reach + Rules.AltarExtraReach;
			default:
				return Rules.Reach + Rules.ExtraReach;
		}
	}

	bool IsInteractableAvailable(const FInteractable& Item, const FProgress& Progress)
	{
		switch (Item.Kind)
		{
			case EInteractKind::Chest:
				return !Progress.IsChestOpen(Item.Id);
			case EInteractKind::Altar:
				return !Progress.HasFlag(StoryFlags::BladeTaken);
			case EInteractKind::Gate:
				return !Progress.IsGateOpen(Item.Id);
			case EInteractKind::Shrine:
				return !Progress.HasAbility(Item.Ability);
			case EInteractKind::Switch:
			case EInteractKind::Block:
			case EInteractKind::Reset:
				return !Progress.IsPuzzleSolved(Item.Puzzle);
			default:
				return true;
		}
	}

	int32 FindInteractable(
		TConstArrayView<FInteractable> Items, const FVector2D& Player, const FInteractRules& Rules, const FProgress& Progress)
	{
		int32 Best = INDEX_NONE;
		double BestScore = TNumericLimits<double>::Max();
		for (int32 Index = 0; Index < Items.Num(); ++Index)
		{
			const FInteractable& Item = Items[Index];
			const double Reach = InteractReach(Item, Rules);
			const double Distance = FVector2D::Distance(Item.Pos, Player);
			if (Reach <= 0.0 || Distance > Reach || !IsInteractableAvailable(Item, Progress))
			{
				continue;
			}
			// The margin is compared, not the distance.
			const double Score = Distance / Reach;
			if (Score < BestScore)
			{
				BestScore = Score;
				Best = Index;
			}
		}
		return Best;
	}
} // namespace Ceniza
