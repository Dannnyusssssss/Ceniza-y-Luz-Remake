#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"

#include "CenizaZoneRows.generated.h"

/*
 * Row structs of what the zones with abilities and a boss add to the world DataTables. The importer flattens it from
 * Zones.json, Puzzles.json and Guardian.json; the tables are optional while the data has none of it. Centimetres, seconds and
 * radians.
 */

/** A piece of the ground of a zone, or where something of the catalog stands in it. */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaZoneShapeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Zone;

	/** bounds, wall, crack, gate, exit, entry, chest, or a switch of a puzzle by what it is: stone, torch or prism. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Kind;

	/** The gate, exit, arrival point, chest or switch it places; empty for the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Ref;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float X = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Y = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float HalfX = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float HalfY = 0.0f;

	/** Ceiling of a closed zone, only in its bounds; 0 under the sky. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Height = 0.0f;
};

/** An altar that teaches an ability (Zones.json "shrines"). The row name is its id. */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaShrineRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Zone;

	/** Pulse or Dash. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Ability;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float X = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Y = 0.0f;
};

/** The room of a boss (Zones.json "bossRoom"). The row name is the boss. */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaBossRoomRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Zone;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float X = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Y = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float YawDegrees = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MinX = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MaxX = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MinY = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MaxY = 0.0f;
};

/** The Guardian (Data/Guardian.json, flattened into one row named Guardian). Patterns are "sweep;spikes;...". */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaGuardianRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MaxHealth = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Radius = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Speed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Awaken = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Stalk = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Stage2Stalk = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float StalkMaxFactor = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float StalkTurnRate = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindupTurnRate = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WindupTrackShare = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SweepApproach = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float RangedApproach = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FarDistance = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FarSpeed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FarStalk = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float FarSpikesLead = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SecondStageAt = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Shielding = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Stagger = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float StaggerDamageFactor = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ArmorDownTime = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Dissolve = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float DashHitMargin = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float LeaveMargin = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SparksMin = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SparksMax = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Stage1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Stage2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Far;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SweepWindup = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SweepActive = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SweepRecover = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SweepDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SweepReach = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SweepHalfArc = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SpikesWindup = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SpikesActive = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SpikesRecover = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SpikesDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SpikesRadius = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SpikesCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SpikesSpread = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SpikesEdgeMargin = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ShardsWindup = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ShardsActive = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ShardsRecover = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ShardsDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ShardsCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ShardsArc = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ShardsSpeed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ShardsRadius = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ShardsLifetime = 0.0f;
};
