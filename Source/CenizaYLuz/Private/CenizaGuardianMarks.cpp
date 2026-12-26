#include "CenizaGuardianActor.h"

#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

DEFINE_LOG_CATEGORY_STATIC(LogCenizaGuardianMarks, Log, All);

using namespace Ceniza;

/*
 * The warnings on the ground: decals whose outer edge is the limit of the harm (the same numbers as the rules). The material does
 * not use the clock of the engine: nothing on them blinks or moves by itself.
 */

namespace
{
	/** Half depth of the box of a decal: enough for the relief of the slabs. */
	constexpr double MarkDepth = 60.0;
	/** Over the other decals of the ground. */
	constexpr int32 MarkSortOrder = 10;
} // namespace

UDecalComponent* ACenizaGuardian::MakeMark(
	const TCHAR* Path, double Radius, TArray<TObjectPtr<UMaterialInstanceDynamic>>& Out, int32& Missing)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Path);
	UMaterialInstanceDynamic* Material = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
	Out.Add(Material);
	if (!Material)
	{
		++Missing;
		UE_LOG(LogCenizaGuardianMarks, Error, TEXT("A warning of the Guardian was not found (%s): it will not be painted."), Path);
		return nullptr;
	}
	Material->SetScalarParameterValue(TEXT("Radius"), static_cast<float>(Radius));
	UDecalComponent* Mark = NewObject<UDecalComponent>(this);
	Mark->SetupAttachment(Capsule);
	Mark->SetUsingAbsoluteLocation(true);
	Mark->SetUsingAbsoluteRotation(true);
	Mark->SetUsingAbsoluteScale(true);
	Mark->DecalSize = FVector(MarkDepth, Radius, Radius);
	Mark->SetFadeScreenSize(0.0f);
	Mark->SetSortOrder(MarkSortOrder);
	Mark->SetDecalMaterial(Material);
	Mark->SetVisibility(false);
	Mark->RegisterComponent();
	return Mark;
}

void ACenizaGuardian::PlaceMark(
	UDecalComponent& Mark, UMaterialInstanceDynamic& Material, const FGuardianMark& State, const FVector& Where, double Yaw, bool bCalm)
{
	// The decal looks down and takes "forward" from its yaw.
	Mark.SetWorldLocationAndRotation(Where, FRotator(-90.0, Yaw, 0.0));
	Material.SetScalarParameterValue(TEXT("Progress"), static_cast<float>(State.Progress));
	Material.SetScalarParameterValue(TEXT("Active"), State.bActive ? 1.0f : 0.0f);
	Material.SetScalarParameterValue(TEXT("Opacity"), static_cast<float>(State.Opacity));
	Material.SetScalarParameterValue(TEXT("Calm"), bCalm ? 1.0f : 0.0f);
	Mark.SetVisibility(true);
}

void ACenizaGuardian::ShowMarks(const FGuardian& Boss, const FVector& Ground, double Yaw, const FCenizaGuardianFrame& Frame)
{
	const FGuardianMark State = GetGuardianMark(Boss, View);
	const EGuardianAttack Attack = Boss.GetAttack();
	const bool bSweep = State.bShown && Attack == EGuardianAttack::Sweep;
	const bool bShards = State.bShown && Attack == EGuardianAttack::Shards;
	const bool bSpikes = State.bShown && Attack == EGuardianAttack::Spikes;

	// Sweep and shards start at its feet and turn with it while the rules let it turn.
	const auto Show = [this, &State, &Ground, Yaw, &Frame](UDecalComponent* Mark, UMaterialInstanceDynamic* Material, bool bOn)
	{
		if (Mark && Material && bOn)
		{
			PlaceMark(*Mark, *Material, State, Ground, Yaw, Frame.bCalmMarks);
		}
		else if (Mark)
		{
			Mark->SetVisibility(false);
		}
	};
	Show(SweepMark, MarkMaterials.IsValidIndex(0) ? MarkMaterials[0].Get() : nullptr, bSweep);
	Show(ShardsMark, MarkMaterials.IsValidIndex(1) ? MarkMaterials[1].Get() : nullptr, bShards);

	const TConstArrayView<FVector2D> Points = Boss.GetSpikes();
	for (int32 Index = 0; Index < SpikeMarks.Num(); ++Index)
	{
		UDecalComponent* Mark = SpikeMarks[Index];
		UMaterialInstanceDynamic* Material = MarkMaterials.IsValidIndex(Index + 2) ? MarkMaterials[Index + 2].Get() : nullptr;
		if (Mark && Material && bSpikes && Points.IsValidIndex(Index))
		{
			const FVector2D& Point = Points[Index];
			PlaceMark(*Mark, *Material, State, FVector(Point.X, Point.Y, FloorAt(Point)), 0.0, Frame.bCalmMarks);
		}
		else if (Mark)
		{
			Mark->SetVisibility(false);
		}
	}
}

int32 ACenizaGuardian::GetVisibleMarkCount() const
{
	if (IsHidden())
	{
		return 0;
	}
	int32 Count = 0;
	for (const UDecalComponent* Mark : {SweepMark.Get(), ShardsMark.Get()})
	{
		Count += Mark && Mark->IsVisible() ? 1 : 0;
	}
	for (const UDecalComponent* Mark : SpikeMarks)
	{
		Count += Mark && Mark->IsVisible() ? 1 : 0;
	}
	return Count;
}
