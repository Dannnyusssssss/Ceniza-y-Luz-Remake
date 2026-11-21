#include "CenizaCombatSubsystem.h"

#include "CenizaDummy.h"

void UCenizaCombatSubsystem::RegisterDummy(ACenizaDummy* Dummy)
{
	if (Dummy)
	{
		Dummies.AddUnique(Dummy);
	}
}

void UCenizaCombatSubsystem::UnregisterDummy(ACenizaDummy* Dummy)
{
	Dummies.RemoveSingleSwap(Dummy);
}

int32 UCenizaCombatSubsystem::ResolveSwing(const FVector2D& AttackerPos, double FacingYaw, const Ceniza::FComboStepParams& Swing,
	int32 SwingId, int64 Step, TArray<Ceniza::FLogicEvent>& Events)
{
	int32 Hits = 0;
	for (const TWeakObjectPtr<ACenizaDummy>& Weak : Dummies)
	{
		if (ACenizaDummy* Dummy = Weak.Get())
		{
			Hits += Dummy->TryReceiveSwing(AttackerPos, FacingYaw, Swing, SwingId, Step, Events) ? 1 : 0;
		}
	}
	return Hits;
}

ACenizaDummy* UCenizaCombatSubsystem::GetFirstDummy() const
{
	for (const TWeakObjectPtr<ACenizaDummy>& Weak : Dummies)
	{
		if (ACenizaDummy* Dummy = Weak.Get())
		{
			return Dummy;
		}
	}
	return nullptr;
}
