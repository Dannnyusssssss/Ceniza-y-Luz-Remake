#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"

#include "CenizaDataRows.generated.h"

/*
 * Row structs of the DataTables imported from Data/*.csv. The first CSV column ("Name") is the row name; the
 * other columns are the properties below, with exactly these names. Text shown to the player is not here: it
 * lives in String Tables and rows refer to it by key (FName).
 */

/**
 * One game number (speed, time, damage, range...), one row per number. The row name is "Group.Parameter",
 * for example "Player.WalkSpeed" or "Combo1.HitFrom". Units: centimetres, seconds, radians unless Unit says otherwise.
 * Min and Max are the valid range, used by the data validation tests (Min == Max == 0 means "not checked").
 */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaBalanceRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Block the number belongs to: Player, Dodge, Camera, Combo1, Combo2, Combo3, Combo, Dummy, Feedback, Health, Spark... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Group;

	/** The value. Whole numbers and booleans (0 or 1) are stored as floats too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Value = 0.0f;

	/** Lowest valid value. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Min = 0.0f;

	/** Highest valid value. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Max = 0.0f;

	/** Unit of the value: cm, cm_s, cm_s2, s, rad, rad_s, count, factor, quarters... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Unit;
};

/**
 * One playable character (the twins). The row name is the character id, for example "Alba" or "Ciro".
 * Colors are "#RRGGBB" text; the data validation checks the format.
 */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaCharacterRow : public FTableRowBase
{
	GENERATED_BODY()

	/** String Table key of the display name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName NameKey;

	/** String Table key of the short line on the choice screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName TaglineKey;

	/** Row name of the other twin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName SiblingId;

	/** LongLoose or ShortSpiky. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName HairStyle;

	/** Cape or Scarf. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Accessory;

	/** Height scale (1 = base height). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float HeightScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString SkinColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString HairColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString EyesColor;

	/** Central iris color (the face texture makes the gradient). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString IrisColor;

	/** Main garment and its dark tone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString OutfitColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString OutfitDarkColor;

	/** Details (belt, edges). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString AccentColor;

	/** Cape or scarf. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString ClothColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString PantsColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString BootsColor;

	/** Blade of Light colors, as the character carries it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString BladeColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString HiltColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString GuardColor;
};

/**
 * Render parameters of one quality level. The row name is the level name: "Low", "Medium", "High", "Epic"
 * (Level 0 to 3, the same numbers as the Quality setting). The engine's own scalability groups are in
 * Config/DefaultScalability.ini; these are the extra parameters the game decides.
 */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaQualityRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 0 Low, 1 Medium, 2 High, 3 Epic. Matches the Quality setting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Level = 0;

	/** Divisor of the internal resolution (1 = native, 1.5 = a third fewer pixels per axis). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float HardwareScaling = 1.0f;

	/** Maximum internal image height in pixels; 0 means no cap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MaxRenderHeight = 0;

	/** Shadow map size in pixels. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ShadowMapSize = 1024;

	/** Soft shadow filtering. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool SoftShadows = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool Bloom = true;

	/** Antialiasing samples (1 = none). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MsaaSamples = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool Fxaa = true;

	/** Light shafts in dark zones. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool LightShafts = true;
};

/**
 * One enemy type. The row name is the type id: "Brumilla", "Acechador", "Coloso", "Tirador". Behavior is
 * "Charger", "Circler", "Brute" or "Shooter"; columns a behavior does not use are 0. Units: centimetres,
 * seconds; Damage in quarter hearts. Colors are "#RRGGBB" text.
 */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaEnemyRow : public FTableRowBase
{
	GENERATED_BODY()

	/** String Table key of the display name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName NameKey;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Behavior;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MaxHealth = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Radius = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Speed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float DetectRange = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float AttackRange = 0.0f;

	/** Warning before the attack. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Windup = 0.0f;

	/** Time the attack deals damage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Active = 0.0f;

	/** Time into Active before the blow can hurt, when it visibly lands. 0: from the start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ImpactDelay = 0.0f;

	/** Pause after the attack: the window to strike back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Recover = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Damage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float HitRadius = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool Staggerable = true;

	/** Share of the knockback it takes (0 = immovable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float KnockbackTaken = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SparksMin = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SparksMax = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float LungeSpeed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float CircleRadius = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float CircleTimeMin = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float CircleTimeMax = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float DashSpeed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float SlamReach = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float PreferredRangeMin = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float PreferredRangeMax = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ProjectileSpeed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ProjectileRadius = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ProjectileLifetime = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString BodyColor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString AccentColor;

	/** Color of the attack warning glow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString GlowColor;
};

/**
 * One group of enemies in a practice arena wave. The row name is unique ("W01.Brumilla"); Kind is an enemy row
 * name. Several rows can share the same Wave number.
 */
USTRUCT(BlueprintType)
struct CENIZAYLUZ_API FCenizaWaveRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Wave number, starting at 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Wave = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Kind;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Count = 1;
};
