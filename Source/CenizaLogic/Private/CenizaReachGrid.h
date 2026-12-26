#pragma once

#include "CoreMinimal.h"

#include "CenizaCatalog.h"
#include "CenizaObstacles.h"

/* The ground of a zone as cells, for FindReach. */
namespace Ceniza
{
	enum class ECell : uint8
	{
		Free,
		Wall,
		/** A crack or crystal: a Dash may cross it. */
		Dashable,
	};

	struct FZoneGrid
	{
		const FZoneDef* Zone = nullptr;
		FZoneObstacles Obstacles;
		FVector2D Origin = FVector2D::ZeroVector;
		double Cell = 40.0;
		int32 Cols = 0;
		int32 Rows = 0;
		TArray<ECell> Cells;
		TBitArray<> Visited;
		TArray<int32> Queue;

		bool HasShape() const { return Cols > 0; }

		FVector2D Centre(int32 Index) const { return Origin + FVector2D(Index % Cols, Index / Cols) * Cell; }

		ECell Kind(int32 Index) const { return Cells[Index]; }

		/** Marks the cells where the body would touch a box; a wall stays a wall. */
		void Paint(const FBox2D& Box, ECell What)
		{
			if (!IsUsableBox(Box))
			{
				return;
			}
			const double Radius = Obstacles.PlayerRadius;
			const FVector2D Low = (Box.Min - FVector2D(Radius, Radius) - Origin) / Cell;
			const FVector2D High = (Box.Max + FVector2D(Radius, Radius) - Origin) / Cell;
			const int32 FirstCol = static_cast<int32>(FMath::Clamp(FMath::FloorToDouble(Low.X), 0.0, double(Cols)));
			const int32 LastCol = static_cast<int32>(FMath::Clamp(FMath::CeilToDouble(High.X), -1.0, double(Cols - 1)));
			const int32 FirstRow = static_cast<int32>(FMath::Clamp(FMath::FloorToDouble(Low.Y), 0.0, double(Rows)));
			const int32 LastRow = static_cast<int32>(FMath::Clamp(FMath::CeilToDouble(High.Y), -1.0, double(Rows - 1)));
			for (int32 Row = FirstRow; Row <= LastRow; ++Row)
			{
				for (int32 Col = FirstCol; Col <= LastCol; ++Col)
				{
					const int32 Index = Row * Cols + Col;
					if (Cells[Index] != ECell::Wall && CircleOverlapsBox(Centre(Index), Radius, Box))
					{
						Cells[Index] = What;
					}
				}
			}
		}

		void PaintAll()
		{
			Cells.Init(ECell::Free, Cols * Rows);
			for (const FBox2D& Box : Obstacles.Solids)
			{
				Paint(Box, ECell::Wall);
			}
			for (const FBox2D& Box : Obstacles.Cracks)
			{
				Paint(Box, ECell::Dashable);
			}
			for (const FDashBarrier& Barrier : Obstacles.Barriers)
			{
				Paint(Barrier.Area, ECell::Dashable);
			}
		}

		void Visit(int32 Index)
		{
			if (!Visited[Index] && Kind(Index) == ECell::Free)
			{
				Visited[Index] = true;
				Queue.Add(Index);
			}
		}

		/** Visits the free cells around a point (an arrival point or the end of a Dash). */
		void Seed(const FVector2D& Point, int32 Ring)
		{
			const FVector2D Local = (Point - Origin) / Cell;
			const int32 Col = FMath::FloorToInt32(Local.X);
			const int32 Row = FMath::FloorToInt32(Local.Y);
			for (int32 Y = Row - Ring; Y <= Row + Ring + 1; ++Y)
			{
				for (int32 X = Col - Ring; X <= Col + Ring + 1; ++X)
				{
					if (X >= 0 && Y >= 0 && X < Cols && Y < Rows)
					{
						Visit(Y * Cols + X);
					}
				}
			}
		}
	};
} // namespace Ceniza
