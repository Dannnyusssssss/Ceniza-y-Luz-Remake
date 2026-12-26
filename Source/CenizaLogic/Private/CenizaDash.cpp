#include "CenizaDash.h"

namespace Ceniza
{
	namespace
	{
		/** Distance to where a solid stops the player; Limit if nothing does. */
		double SolidLimit(const FVector2D& From, const FVector2D& Direction, const FDashWorld& World, double Limit)
		{
			const double Radius = FMath::Max(World.PlayerRadius - DashWallSkin, 0.0);
			const auto Apply = [&Limit](const FRaySpan& Span)
			{
				if (Span.Exit > 0.0 && Span.Enter < Limit)
				{
					Limit = FMath::Max(Span.Enter, 0.0);
				}
			};
			for (const FBox2D& Box : World.Solids)
			{
				// Already against it and not going into it: a convex shape only gets farther from there on.
				if (CircleOverlapsBox(From, World.PlayerRadius, Box) && DistanceToBox(From, Box) > 0.0 &&
					FVector2D::DotProduct(Direction, AwayFromBox(From, Box)) >= -UE_DOUBLE_KINDA_SMALL_NUMBER)
				{
					continue;
				}
				FRaySpan Span;
				if (RaySpanBox(From, Direction, Box, Radius, Span))
				{
					Apply(Span);
				}
			}
			for (const FSolidCircle& Circle : World.Circles)
			{
				const FVector2D Away = (From - Circle.Centre).GetSafeNormal();
				if (FVector2D::Distance(From, Circle.Centre) < Circle.Radius + World.PlayerRadius && !Away.IsZero() &&
					FVector2D::DotProduct(Direction, Away) >= -UE_DOUBLE_KINDA_SMALL_NUMBER)
				{
					continue;
				}
				FRaySpan Span;
				if (RaySpanCircle(From, Direction, Circle.Centre, Circle.Radius + Radius, Span))
				{
					Apply(Span);
				}
			}
			return Limit;
		}

		/** The edge of the zone, seen from inside. */
		double BoundsLimit(const FVector2D& From, const FVector2D& Direction, const FDashWorld& World, double Limit)
		{
			if (!IsUsableBox(World.Bounds))
			{
				return Limit;
			}
			for (int32 Axis = 0; Axis < 2; ++Axis)
			{
				if (FMath::Abs(Direction[Axis]) < UE_DOUBLE_SMALL_NUMBER)
				{
					continue;
				}
				const double Edge =
					Direction[Axis] > 0.0 ? World.Bounds.Max[Axis] - World.PlayerRadius : World.Bounds.Min[Axis] + World.PlayerRadius;
				Limit = FMath::Min(Limit, FMath::Max((Edge - From[Axis]) / Direction[Axis], 0.0));
			}
			return Limit;
		}

		/** The farthest point up to Limit that is over no crack and inside no body; 0 if there is none ahead. */
		double BackOutOfCracks(const FVector2D& From, const FVector2D& Direction, const FDashWorld& World, double Limit)
		{
			const double Radius = World.PlayerRadius + DashCrackGap;
			bool bMoved = false;
			const auto Back = [&Limit, &bMoved](const FRaySpan& Span)
			{
				if (Limit > Span.Enter && Limit < Span.Exit)
				{
					Limit = Span.Enter;
					bMoved = true;
				}
			};
			// Each pass leaves at least one shape behind for good, so this many are enough.
			for (int32 Pass = 0; Pass <= World.Cracks.Num() + World.Bodies.Num(); ++Pass)
			{
				bMoved = false;
				FRaySpan Span;
				for (const FBox2D& Crack : World.Cracks)
				{
					if (RaySpanBox(From, Direction, Crack, Radius, Span))
					{
						Back(Span);
					}
				}
				for (const FSolidCircle& Body : World.Bodies)
				{
					if (RaySpanCircle(From, Direction, Body.Centre, Body.Radius + Radius, Span))
					{
						Back(Span);
					}
				}
				if (!bMoved || Limit <= 0.0)
				{
					break;
				}
			}
			return FMath::Max(Limit, 0.0);
		}
	} // namespace

	FDashPlan PlanDash(const FVector2D& From, const FVector2D& Direction, const FDashWorld& World, const FDashParams& Params)
	{
		FDashPlan Plan;
		Plan.From = From;
		Plan.To = From;
		const FVector2D Unit = Direction.GetSafeNormal();
		if (!IsFinitePoint(From) || !IsFinitePoint(Direction) || Unit.IsZero() || !(Params.Distance > 0.0) ||
			!FMath::IsFinite(Params.Distance) || !(World.SweepLimit >= 0.0))
		{
			return Plan;
		}
		double Limit = FMath::Min(Params.Distance, World.SweepLimit);
		Limit = SolidLimit(From, Unit, World, Limit);
		Limit = BoundsLimit(From, Unit, World, Limit);
		Limit = BackOutOfCracks(From, Unit, World, Limit);
		if (!(Limit >= Params.MinDistance) || !(Limit > 0.0))
		{
			return Plan;
		}
		Plan.bStarts = true;
		Plan.Distance = Limit;
		Plan.To = From + Unit * Limit;
		for (const FDashBarrier& Barrier : World.Barriers)
		{
			FRaySpan Span;
			if (RaySpanBox(From, Unit, Barrier.Area, World.PlayerRadius, Span) && Span.Exit > 0.0 && Span.Enter <= Limit)
			{
				Plan.Broken.Add(Barrier.Id);
			}
		}
		return Plan;
	}

	bool FDash::TryStart(const FDashPlan& Plan, const FDashParams& Params, int64 Step, TArray<FLogicEvent>& Events)
	{
		if (bDashing || !Cooldown.IsReady() || !Plan.bStarts || !(Params.Duration > 0.0))
		{
			return false;
		}
		bDashing = true;
		From = Plan.From;
		To = Plan.To;
		Position = From;
		Previous = From;
		Time = 0.0;
		Duration = Params.Duration;
		Cooldown.Start(Params.Cooldown);
		Events.Add({ELogicEventType::DashStarted, Step, INDEX_NONE, INDEX_NONE, static_cast<float>(Plan.Distance)});
		if (!Plan.Broken.IsEmpty())
		{
			Events.Add({ELogicEventType::BarrierShattered, Step, INDEX_NONE, INDEX_NONE, static_cast<float>(Plan.Broken.Num())});
			Events.Add({ELogicEventType::FlashRequested, Step, INDEX_NONE, INDEX_NONE, static_cast<float>(EFlashSource::CrystalShattered)});
		}
		return true;
	}

	void FDash::Advance(double Dt, int64 Step, TArray<FLogicEvent>& Events)
	{
		if (!(Dt > 0.0) || !FMath::IsFinite(Dt))
		{
			return;
		}
		Cooldown.Advance(Dt);
		Previous = Position;
		if (!bDashing)
		{
			return;
		}
		Time += Dt;
		const double Alpha = GetProgress();
		Position = FMath::Lerp(From, To, Alpha);
		if (Alpha >= 1.0)
		{
			Position = To;
			bDashing = false;
			Events.Add({ELogicEventType::DashEnded, Step, INDEX_NONE, INDEX_NONE, 0.0f});
		}
	}

	void FDash::Cancel()
	{
		bDashing = false;
		Previous = Position;
	}

	double FDash::GetProgress() const
	{
		if (!bDashing)
		{
			return 0.0;
		}
		// Rounding of the steps must not leave it short of the end.
		return Time >= Duration - UE_DOUBLE_KINDA_SMALL_NUMBER ? 1.0 : Time / Duration;
	}

	void FDash::Reset()
	{
		bDashing = false;
		Cooldown.Reset();
		Time = 0.0;
	}
} // namespace Ceniza
