#include "CenizaArenaSubsystem.h"

#include "CenizaAttackTurns.h"
#include "CenizaEnemyActor.h"
#include "CenizaZoneSubsystem.h"
#include "GameFramework/Pawn.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaArenaRules, Log, All);

using namespace Ceniza;

/*
 * The attack turns of the director (the same for the zones and the arena; the rule is Ceniza::AssignAttackTurns), what the
 * enemies are told about the player for it, and what the steps reported.
 */

void UCenizaArenaSubsystem::ShareTurns(FEnemyContext& Context)
{
	if (const APawn* Hero = Player.Get())
	{
		Context.PlayerYaw = FMath::DegreesToRadians(Hero->GetActorRotation().Yaw);
		Context.bHasPlayerYaw = true;
	}
	Context.PlayerReach = PlayerReach;
	if (const UCenizaZoneSubsystem* Zone = GetWorld()->GetSubsystem<UCenizaZoneSubsystem>())
	{
		Context.Cracks = Zone->GetAbilities().GetObstacles().Cracks;
	}
	TurnList.Reset();
	for (ACenizaEnemy* Enemy : EnemyPool)
	{
		if (Enemy && Enemy->IsActive())
		{
			TurnList.Add(&Enemy->GetLogic());
		}
	}
	AssignAttackTurns(TurnList, Context, Data.Rules.Tactics, Rng);
}

void UCenizaArenaSubsystem::HandleEvents()
{
	for (const FLogicEvent& Event : Events)
	{
		switch (Event.Type)
		{
			case ELogicEventType::WaveStarted:
				UE_LOG(LogCenizaArenaRules, Log, TEXT("Wave %d started (%d enemies, lap %d, health x%.2f)."),
					FMath::RoundToInt(Event.Value), Runner.GetRemaining(), Runner.GetLoopCount() + 1, Runner.GetHealthFactor());
				break;
			case ELogicEventType::WaveCleared:
				UE_LOG(LogCenizaArenaRules, Log, TEXT("Wave %d cleared."), FMath::RoundToInt(Event.Value));
				break;
			case ELogicEventType::ArenaCompleted:
				UE_LOG(LogCenizaArenaRules, Log, TEXT("Arena completed: the waves start over."));
				break;
			case ELogicEventType::EnemyAttackStarted:
			{
				const ACenizaEnemy* Attacker = FindEnemy(Event.SourceId);
				UE_LOG(LogCenizaArenaRules, Log, TEXT("%s %d attacks."), Attacker ? *Attacker->GetKind().ToString() : TEXT("Enemy"),
					Event.SourceId);
				break;
			}
			default:
				break;
		}
		OnArenaEvent.Broadcast(Event);
	}
}
