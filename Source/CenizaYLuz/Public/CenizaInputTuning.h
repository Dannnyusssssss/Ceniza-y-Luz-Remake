#pragma once

#include "CoreMinimal.h"

/**
 * Engine and asset facts that are not game balance. Every game number (turn speeds, dead zone, capsule
 * and camera probe sizes) lives in Data/Balance.csv and is read through CenizaBalance.
 */
namespace CenizaInputTuning
{
	/** The engine multiplies raw mouse counts by this (MouseX and MouseY Sensitivity in the engine's BaseInput.ini) before the action sees
	 * them. */
	inline constexpr double EngineMouseScale = 0.07;

	/** Highest speed the engine's walking code lets the character reach, in cm/s: above the fastest dodge (3000 is the data limit). */
	inline constexpr float EngineSpeedCap = 4000.0f;

	/** The skeletal meshes of the twins (exported from Blender) face +X, as the actor: yaw in degrees applied to the mesh. */
	inline constexpr float CharacterMeshYawDegrees = 0.0f;
} // namespace CenizaInputTuning
