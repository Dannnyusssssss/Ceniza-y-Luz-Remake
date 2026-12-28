#pragma once

#include "CoreMinimal.h"

namespace Ceniza
{
	/** Ids of the abilities, as the data and the save write them. */
	namespace AbilityIds
	{
		CENIZALOGIC_API extern const FName Pulse;
		CENIZALOGIC_API extern const FName Dash;
	} // namespace AbilityIds

	/** Ids of the bosses. */
	namespace BossIds
	{
		CENIZALOGIC_API extern const FName Guardian;
	} // namespace BossIds

	CENIZALOGIC_API bool IsAbility(FName Id);
	CENIZALOGIC_API bool IsBoss(FName Id);

	/**
	 * What a wanted flash comes from (the Value of a FlashRequested event). The logic only asks: the game layer passes every
	 * one of them through FFlashLimiter before showing anything.
	 */
	enum class EFlashSource : uint8
	{
		PulseFired,
		PulseHit,
		CrystalShattered,
		BossStrike,
		BossArmorBroken,
		BossStage,
		BossDefeated,
	};

	/** Numbers of the Pulse (Data/Balance.csv, group Pulse). */
	struct FPulseParams
	{
		/** Wait after firing... */
		double Cooldown = 0.0;
		/** ...and the whole wait, counted from the shot, once it lands on an enemy or a boss. Never below Cooldown. */
		double CombatCooldown = 0.0;
		double Speed = 0.0;
		double Range = 0.0;
		double Radius = 0.0;
		double Damage = 0.0;
		/** Half angle of the soft aim help, in radians. */
		double AimHalfAngle = 0.0;
		/** Radius of a torch or a prism as a target, in cm: a little wider than what is seen, so aim is not the test. */
		double PieceRadius = 0.0;
		/** Height of a shot over the ground, about where the hand is (only for what is seen and for low obstacles), in cm. */
		double ShotHeight = 0.0;
	};

	/** Numbers of the Dash (Data/Balance.csv, group Dash). */
	struct FDashParams
	{
		double Cooldown = 0.0;
		double Distance = 0.0;
		double Duration = 0.0;
		/** Shorter than this it does not start and the wait is not spent. */
		double MinDistance = 0.0;
	};

	/** The wait of an ability, with the fraction left for the HUD. */
	class FCooldown
	{
	public:
		bool IsReady() const { return Left <= 0.0; }

		void Start(double Seconds)
		{
			Length = FMath::IsFinite(Seconds) && Seconds > 0.0 ? Seconds : 0.0;
			Left = Length;
		}

		/**
		 * Makes the whole wait Seconds long, counted from the moment it was used, Elapsed seconds ago. It never shortens what is
		 * left, and the fraction stays the part of that whole wait still to go.
		 */
		void Stretch(double Seconds, double Elapsed)
		{
			const double Remaining = Seconds - Elapsed;
			if (FMath::IsFinite(Seconds) && FMath::IsFinite(Remaining) && Elapsed >= 0.0 && Remaining > Left)
			{
				Left = Remaining;
				Length = Seconds;
			}
		}

		void Advance(double Dt)
		{
			if (Dt > 0.0 && FMath::IsFinite(Dt))
			{
				// A hair of rounding must not keep it waiting one step more.
				Left = Left - Dt <= UE_DOUBLE_KINDA_SMALL_NUMBER ? 0.0 : Left - Dt;
			}
		}

		void Reset() { Left = 0.0; }

		double GetSecondsLeft() const { return Left; }

		/** 1 just used, 0 ready. */
		double GetFractionLeft() const { return Length > 0.0 ? FMath::Clamp(Left / Length, 0.0, 1.0) : 0.0; }

	private:
		double Left = 0.0;
		double Length = 0.0;
	};
} // namespace Ceniza
