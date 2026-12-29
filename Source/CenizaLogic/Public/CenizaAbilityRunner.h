#pragma once

#include "CoreMinimal.h"

#include "CenizaObstacles.h"
#include "CenizaPulse.h"
#include "Templates/Function.h"

namespace Ceniza
{
	/** What the player asks of the abilities in one step. */
	struct FAbilityIntent
	{
		bool bPulse = false;
		bool bDash = false;
		/** Where the player pushes, on the ground (world axes); zero: nowhere, the Dash goes where the character faces. */
		FVector2D Push = FVector2D::ZeroVector;
		double FacingYaw = 0.0;
		/** Where the camera looks: the Pulse goes there. It is only read: abilities never turn the camera. */
		double ViewYaw = 0.0;
		/** The enemy the target lock holds, or null. */
		const FVector2D* Locked = nullptr;
		/** Neither rolling, nor pushed by a blow, nor down, nor in the air. */
		bool bFree = false;
		/** The temple of the Blade. */
		double DamageFactor = 1.0;
		/** The charges of Light the Pulse takes from in a fight, or null: it takes none. */
		FPulseCharges* Charges = nullptr;
		/** The boss's body, or null: a Dash goes through it but does not end inside it. */
		const FSolidCircle* Body = nullptr;
	};

	/** What started in a step. */
	struct FAbilityStart
	{
		bool bPulse = false;
		bool bDash = false;
		/** Where the character faces with what started. */
		double Yaw = 0.0;
		/** Where the Dash goes from and ends. */
		FVector2D DashFrom = FVector2D::ZeroVector;
		FVector2D DashTo = FVector2D::ZeroVector;
		/** Crystal barriers the Dash broke (already noted in the progress). */
		TArray<FName, TInlineAllocator<4>> Broken;
	};

	/**
	 * How far the engine says a body can go from From toward Direction (a unit vector), at most Distance: for the rocks and
	 * trees the data does not know. Cracks and crystal must not count.
	 */
	using FDashSweep = TFunctionRef<double(const FVector2D& From, const FVector2D& Direction, double Distance)>;

	/**
	 * The abilities of the player in one zone: what stands there, the Pulse, the Dash and the guard of the cracks. The game
	 * layer feeds it one fixed step at a time and draws what comes out. An ability not learnt does nothing.
	 */
	class CENIZALOGIC_API FAbilityRunner
	{
	public:
		/** Coming into a zone, standing at Start. */
		void Enter(const FGameCatalog& Catalog, FName InZone, const FProgress& Progress, const FVector2D& Start);

		/** A gate opened: what stands is looked at again. */
		void Refresh(const FGameCatalog& Catalog, const FProgress& Progress);

		/**
		 * The barrier a boss fight shuts, solid for the Pulse and the Dash (which does not break it) while it stands; a box that
		 * is not usable: none. It is not part of the progress.
		 */
		void SetSeal(const FBox2D& Area);

		/** Back to an arrival point: no shots, no wait, and that is the safe place. */
		void Reset(const FVector2D& Start);

		/** Starts what the intent asks and the progress allows. Appends PulseFired, DashStarted, BarrierShattered... */
		FAbilityStart TryStart(const FGameCatalog& Catalog, FProgress& Progress, const FAbilityIntent& Intent, const FVector2D& Position,
			TConstArrayView<FPulseTarget> Targets, FDashSweep Sweep, int64 Step, TArray<FLogicEvent>& Events);

		/** Advances waits, shots and the Dash. Hits are appended to OutHits. */
		void Advance(double Dt, const FGameCatalog& Catalog, TConstArrayView<FPulseTarget> Targets, int64 Step, TArray<FLogicEvent>& Events,
			TArray<FPulseHit>& OutHits);

		/** A blow lands on the player: the Dash stops where it is. */
		void Interrupt() { Dash.Cancel(); }

		/**
		 * The velocity a body on foot at Position may take this step of Dt seconds: the part that stays off the cracks. It is
		 * given back untouched with no crack in the way.
		 */
		FVector2D FilterWalk(const FVector2D& Position, const FVector2D& Velocity, double Dt) const;

		/**
		 * True if the player is over a crack and must be put at OutReturn (the last safe edge, or Fallback). Never while
		 * dashing.
		 */
		bool GuardCrack(const FVector2D& Position, const FVector2D& Fallback, FVector2D& OutReturn);

		const FZoneObstacles& GetObstacles() const { return Obstacles; }

		const FPulse& GetPulse() const { return Pulse; }

		/** For the game layer to stop a shot against something only the engine knows of. */
		FPulse& GetMutablePulse() { return Pulse; }

		const FDash& GetDash() const { return Dash; }

		bool IsDashing() const { return Dash.IsDashing(); }

	private:
		void AddSeal();

		FZoneObstacles Obstacles;
		FBox2D Seal{ForceInit};
		FPulse Pulse;
		FDash Dash;
		FCrackGuard Guard;
		FName Zone;
	};
} // namespace Ceniza
