#pragma once

#include "CoreMinimal.h"

#include "CenizaAnimSelector.h"
#include "CenizaCamera.h"
#include "CenizaCameraShake.h"
#include "CenizaFace.h"
#include "CenizaHit.h"
#include "CenizaPlayerMotion.h"

class UDataTable;

/** Input numbers from DT_Balance (group Input): how fast the view turns and where the sticks start to count. */
struct CENIZAYLUZ_API FCenizaInputTuning
{
	/** Radians of camera turn per raw mouse count at sensitivity 1. */
	double MouseRadiansPerCount = 0.0;
	/** Radians per second the camera turns with a full stick or the camera keys at sensitivity 1. */
	double LookRadiansPerSecond = 0.0;
	/** Stick dead zone as a fraction of its travel. */
	float StickDeadZone = 0.0f;
};

/** The numbers of the player's motion, combo and camera, read from DT_Balance (Data/Balance.csv). */
struct CENIZAYLUZ_API FCenizaPlayerTuning
{
	Ceniza::FPlayerParams Player;
	Ceniza::FCameraParams Camera;
	FCenizaInputTuning Input;
	/** Collision radius and half height of the character, in cm. */
	float CapsuleRadius = 0.0f;
	float CapsuleHalfHeight = 0.0f;
	/** Height above the feet of the point the camera orbits, in cm. */
	float CameraTargetHeight = 0.0f;
	/** Radius of the sphere that checks what is behind the camera, in cm. */
	float CameraProbeRadius = 0.0f;
};

/** Hit feedback numbers from DT_Balance (group Feedback). */
struct CENIZAYLUZ_API FCenizaFeedbackTuning
{
	/** Flashes allowed per second (the limiter clamps it to 3). */
	int32 MaxFlashesPerSecond = 0;
	/** How long the hit tint takes to fade, in seconds. */
	double FlashDuration = 0.0;
	Ceniza::FShakeParams Shake;
	/** Short freeze when a blow lands, in seconds (read, not applied yet). */
	double HitStop = 0.0;
};

/** Animation and face numbers from DT_Balance (groups Anim, Face and the speeds of Player). */
struct CENIZAYLUZ_API FCenizaAnimTuning
{
	/** Fades and speeds; the game layer fills ClipLength from the clips. */
	Ceniza::FAnimParams Anim;
	Ceniza::FFaceParams Face;
};

namespace CenizaBalance
{
	/** Where DT_Balance lives. */
	CENIZAYLUZ_API extern const TCHAR* const BalanceTablePath;

	/**
	 * Fills Out from the table. Every row it needs must exist; the names of the missing rows go to OutMissing (if
	 * given). Returns false if any is missing: Out is then only partly filled and must not be used.
	 */
	CENIZAYLUZ_API bool LoadPlayerTuning(const UDataTable* Table, FCenizaPlayerTuning& Out, TArray<FName>* OutMissing = nullptr);

	/** Loads DT_Balance (synchronously; call it when the level starts, not every frame) and reads the tuning. */
	CENIZAYLUZ_API bool LoadPlayerTuning(FCenizaPlayerTuning& Out);

	CENIZAYLUZ_API bool LoadInputTuning(const UDataTable* Table, FCenizaInputTuning& Out, TArray<FName>* OutMissing = nullptr);
	CENIZAYLUZ_API bool LoadInputTuning(FCenizaInputTuning& Out);

	CENIZAYLUZ_API bool LoadDummyParams(const UDataTable* Table, Ceniza::FDummyParams& Out, TArray<FName>* OutMissing = nullptr);
	CENIZAYLUZ_API bool LoadDummyParams(Ceniza::FDummyParams& Out);

	CENIZAYLUZ_API bool LoadFeedbackTuning(const UDataTable* Table, FCenizaFeedbackTuning& Out, TArray<FName>* OutMissing = nullptr);
	CENIZAYLUZ_API bool LoadFeedbackTuning(FCenizaFeedbackTuning& Out);

	CENIZAYLUZ_API bool LoadAnimTuning(const UDataTable* Table, FCenizaAnimTuning& Out, TArray<FName>* OutMissing = nullptr);
	CENIZAYLUZ_API bool LoadAnimTuning(FCenizaAnimTuning& Out);

	/** Names of every DT_Balance row each loader needs (for the data tests). */
	CENIZAYLUZ_API TConstArrayView<const TCHAR*> GetRequiredPlayerRows();
	CENIZAYLUZ_API TConstArrayView<const TCHAR*> GetRequiredInputRows();
	CENIZAYLUZ_API TConstArrayView<const TCHAR*> GetRequiredDummyRows();
	CENIZAYLUZ_API TConstArrayView<const TCHAR*> GetRequiredFeedbackRows();
	CENIZAYLUZ_API TConstArrayView<const TCHAR*> GetRequiredAnimRows();
} // namespace CenizaBalance
