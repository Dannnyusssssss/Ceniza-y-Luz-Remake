#include "CenizaAttackTurns.h"

namespace Ceniza
{
	void AssignAttackTurns(TConstArrayView<FEnemy*> Enemies, const FEnemyContext& Context, const FEnemyTactics& Tactics, FRng& Rng)
	{
		struct FWaiting
		{
			FEnemy* Enemy = nullptr;
			double Wait = 0.0;
			float Ticket = 0.0f;
		};
		TArray<FWaiting, TInlineAllocator<32>> Queue;
		int32 Attackers = 0;
		int32 Heavy = 0;
		for (FEnemy* Enemy : Enemies)
		{
			if (!Enemy)
			{
				continue;
			}
			const bool bAttacking = Enemy->IsAttacking();
			Enemy->SetAttackTurn(bAttacking);
			if (bAttacking)
			{
				++Attackers;
				Heavy += Enemy->IsHeavy() ? 1 : 0;
			}
			else if (Enemy->WantsAttackTurn(Context))
			{
				Queue.Add({Enemy, Enemy->GetTurnWait(), Enemy->GetTurnTicket(Rng)});
			}
		}
		Queue.Sort(
			[](const FWaiting& A, const FWaiting& B)
			{
				if (A.Wait != B.Wait)
				{
					return A.Wait > B.Wait;
				}
				return A.Ticket != B.Ticket ? A.Ticket < B.Ticket : A.Enemy->GetId() < B.Enemy->GetId();
			});
		for (const FWaiting& Waiting : Queue)
		{
			if (Attackers >= Tactics.MaxAttackers)
			{
				break;
			}
			if (Waiting.Enemy->IsHeavy())
			{
				if (Heavy >= Tactics.MaxHeavyAttackers)
				{
					continue;
				}
				++Heavy;
			}
			++Attackers;
			Waiting.Enemy->SetAttackTurn(true);
		}
	}
} // namespace Ceniza
