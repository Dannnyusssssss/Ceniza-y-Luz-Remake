#include "CenizaAdventureSubsystem.h"
#include "CenizaAmbientSubsystem.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameMapsSettings.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags MapTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	TSharedPtr<FJsonObject> ReadDataJson(const TCHAR* File)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (FFileHelper::LoadFileToString(Text, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), File)))
		{
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
			FJsonSerializer::Deserialize(Reader, Root);
		}
		return Root;
	}

	FString TagKey(const FString& Id, const TCHAR* Kind)
	{
		return Id + TEXT(" [") + Kind + TEXT("]");
	}

	/** The ids of an array of objects (empty if the field is not there). */
	TArray<FString> Ids(const FJsonObject& Object, const TCHAR* Field)
	{
		TArray<FString> Out;
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (Object.TryGetArrayField(Field, List))
		{
			for (const TSharedPtr<FJsonValue>& Value : *List)
			{
				Out.Add(Value->AsObject()->GetStringField(TEXT("id")));
			}
		}
		return Out;
	}

	bool HasMap(const FString& Zone)
	{
		return FPackageName::DoesPackageExist(UCenizaAdventureSubsystem::MapPathForZone(FName(*Zone)));
	}

	/**
	 * The ways to and from a zone whose level is not built yet may or may not be in the map: the exit toward it and the arrival
	 * point only its exits lead to. Once the level exists they are asked for like the rest.
	 */
	void PendingWays(const FJsonObject& Zones, const FString& ZoneId, TSet<FString>& Out)
	{
		TSet<FString> Built;
		TSet<FString> Pending;
		for (const TSharedPtr<FJsonValue>& ZoneValue : Zones.GetArrayField(TEXT("zones")))
		{
			const FJsonObject& Zone = *ZoneValue->AsObject();
			const FString From = Zone.GetStringField(TEXT("id"));
			for (const TSharedPtr<FJsonValue>& Value : Zone.GetArrayField(TEXT("exits")))
			{
				const FJsonObject& Exit = *Value->AsObject();
				const FString To = Exit.GetStringField(TEXT("to"));
				if (From == ZoneId && !HasMap(To))
				{
					Out.Add(TagKey(Exit.GetStringField(TEXT("id")), TEXT("Exit")));
				}
				if (To == ZoneId)
				{
					(HasMap(From) ? Built : Pending).Add(Exit.GetStringField(TEXT("entry")));
				}
			}
		}
		for (const FString& Entry : Pending.Difference(Built))
		{
			Out.Add(TagKey(Entry, TEXT("Entry")));
		}
	}

	/** Every actor the map of a zone must have, from Data/Zones.json and Data/Puzzles.json. */
	bool ExpectedActors(const FString& ZoneId, TSet<FString>& Out, TSet<FString>& Optional)
	{
		const TSharedPtr<FJsonObject> Zones = ReadDataJson(TEXT("Zones.json"));
		const TSharedPtr<FJsonObject> Puzzles = ReadDataJson(TEXT("Puzzles.json"));
		if (!Zones.IsValid() || !Puzzles.IsValid())
		{
			return false;
		}
		TSharedPtr<FJsonObject> Zone;
		for (const TSharedPtr<FJsonValue>& Value : Zones->GetArrayField(TEXT("zones")))
		{
			if (Value->AsObject()->GetStringField(TEXT("id")) == ZoneId)
			{
				Zone = Value->AsObject();
			}
		}
		if (!Zone.IsValid())
		{
			return false;
		}
		PendingWays(*Zones, ZoneId, Optional);
		struct FField
		{
			const TCHAR* Field;
			const TCHAR* Kind;
		};
		for (const FField& Field :
			{FField{TEXT("entries"), TEXT("Entry")}, FField{TEXT("exits"), TEXT("Exit")}, FField{TEXT("enemies"), TEXT("EnemyGroup")},
				FField{TEXT("chests"), TEXT("Chest")}, FField{TEXT("beacons"), TEXT("Beacon")}, FField{TEXT("npcs"), TEXT("Npc")},
				FField{TEXT("signs"), TEXT("Sign")}, FField{TEXT("gates"), TEXT("Gate")}, FField{TEXT("structures"), TEXT("Structure")},
				FField{TEXT("bumps"), TEXT("Bump")}, FField{TEXT("paths"), TEXT("Path")}})
		{
			for (const FString& Id : Ids(*Zone, Field.Field))
			{
				Out.Add(TagKey(Id, Field.Kind));
			}
		}

		// Puzzle pieces; a block of the zone where a mural stands is the mural.
		TArray<FVector2D> Murals;
		for (const TSharedPtr<FJsonValue>& Value : Puzzles->GetArrayField(TEXT("puzzles")))
		{
			const FJsonObject& Puzzle = *Value->AsObject();
			if (Puzzle.GetStringField(TEXT("zone")) != ZoneId)
			{
				continue;
			}
			const FString Id = Puzzle.GetStringField(TEXT("id"));
			for (const FString& Switch : Ids(Puzzle, TEXT("switches")))
			{
				Out.Add(TagKey(Switch, TEXT("Switch")));
			}
			const TSharedPtr<FJsonObject>* Mural = nullptr;
			if (Puzzle.TryGetObjectField(TEXT("mural"), Mural))
			{
				Out.Add(TagKey(Id + TEXT(".Mural"), TEXT("Mural")));
				Murals.Add(FVector2D((*Mural)->GetNumberField(TEXT("X")), (*Mural)->GetNumberField(TEXT("Y"))));
			}
			struct FPieces
			{
				const TCHAR* Field;
				const TCHAR* Name;
				const TCHAR* Kind;
			};
			for (const FPieces& Pieces : {FPieces{TEXT("blocks"), TEXT("Block"), TEXT("PushBlock")},
					 FPieces{TEXT("solids"), TEXT("Solid"), TEXT("Solid")}, FPieces{TEXT("plates"), TEXT("Plate"), TEXT("Plate")}})
			{
				const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
				const int32 Count = Puzzle.TryGetArrayField(Pieces.Field, List) ? List->Num() : 0;
				for (int32 Index = 0; Index < Count; ++Index)
				{
					Out.Add(TagKey(FString::Printf(TEXT("%s.%s%02d"), *Id, Pieces.Name, Index + 1), Pieces.Kind));
				}
			}
			const TSharedPtr<FJsonObject>* Reset = nullptr;
			if (Puzzle.TryGetObjectField(TEXT("reset"), Reset))
			{
				Out.Add(TagKey((*Reset)->GetStringField(TEXT("id")), TEXT("Reset")));
			}
		}
		for (const TSharedPtr<FJsonValue>& Value : Zone->GetArrayField(TEXT("blocks")))
		{
			const FJsonObject& Block = *Value->AsObject();
			const FVector2D Where(Block.GetNumberField(TEXT("X")), Block.GetNumberField(TEXT("Y")));
			if (!Murals.Contains(Where))
			{
				Out.Add(TagKey(Block.GetStringField(TEXT("id")), TEXT("Block")));
			}
		}

		const TSharedPtr<FJsonObject>* Spot = nullptr;
		if (Zone->TryGetObjectField(TEXT("dummy"), Spot))
		{
			Out.Add(TagKey(TEXT("Dummy"), TEXT("Dummy")));
		}
		if (Zone->TryGetObjectField(TEXT("altar"), Spot))
		{
			Out.Add(TagKey(TEXT("Altar"), TEXT("Altar")));
		}
		Out.Add(TagKey(TEXT("PlayerStart"), TEXT("PlayerStart")));
		return true;
	}

	bool CheckZoneMap(FAutomationTestBase& Test, const FString& ZoneId)
	{
		TSet<FString> Expected;
		TSet<FString> Optional;
		if (!Test.TestTrue(TEXT("The data of the zone can be read"), ExpectedActors(ZoneId, Expected, Optional)))
		{
			return false;
		}
		const FString Path = UCenizaAdventureSubsystem::MapPathForZone(FName(*ZoneId));
		const UWorld* World = LoadObject<UWorld>(nullptr, *FString::Printf(TEXT("%s.L_%s"), *Path, *ZoneId));
		if (!Test.TestNotNull(TEXT("The map loads"), World) || !World->PersistentLevel)
		{
			return false;
		}
		TSet<FString> Found;
		TSet<const AActor*> Chests;
		TSet<const AActor*> Lidded;
		for (const AActor* Actor : World->PersistentLevel->Actors)
		{
			if (!Actor || Actor->Tags.Num() < 2 || Actor->Tags[0] == TEXT("Scenery"))
			{
				continue;
			}
			if (Actor->Tags[0] == TEXT("Part"))
			{
				const UStaticMeshComponent* Mesh = Actor->FindComponentByClass<UStaticMeshComponent>();
				const USceneComponent* Root = Actor->GetRootComponent();
				if (Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName() == TEXT("SM_ChestLid") && Root &&
					Root->GetAttachParent())
				{
					Lidded.Add(Root->GetAttachParent()->GetOwner());
				}
				continue;
			}
			const FString Key = TagKey(Actor->Tags[0].ToString(), *Actor->Tags[1].ToString());
			Test.TestFalse(FString::Printf(TEXT("%s is only once"), *Key), Found.Contains(Key));
			Found.Add(Key);
			if (Actor->Tags[1] == TEXT("Chest"))
			{
				Chests.Add(Actor);
			}
		}
		for (const FString& Key : Expected)
		{
			Test.TestTrue(FString::Printf(TEXT("The map has %s"), *Key), Found.Contains(Key) || Optional.Contains(Key));
		}
		for (const FString& Key : Found)
		{
			Test.TestTrue(FString::Printf(TEXT("The data has %s"), *Key), Expected.Contains(Key));
		}
		for (const AActor* Chest : Chests)
		{
			Test.TestTrue(FString::Printf(TEXT("%s has its lid"), *Chest->Tags[0].ToString()), Lidded.Contains(Chest));
		}
		return true;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLumbreMapContentTest, "CenizaYLuz.Data.Maps.LumbreMatchesData", MapTestFlags)
bool FLumbreMapContentTest::RunTest(const FString& Parameters)
{
	return CheckZoneMap(*this, TEXT("Lumbre"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBosqueMapContentTest, "CenizaYLuz.Data.Maps.BosqueMatchesData", MapTestFlags)
bool FBosqueMapContentTest::RunTest(const FString& Parameters)
{
	return CheckZoneMap(*this, TEXT("Bosque"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameStartMapContentTest, "CenizaYLuz.Data.Maps.GameStartsInLumbre", MapTestFlags)
bool FGameStartMapContentTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("The game's default map is Lumbre"), UGameMapsSettings::GetGameDefaultMap().Contains(TEXT("/Game/Maps/L_Lumbre")));
	for (const TCHAR* Zone : {TEXT("Lumbre"), TEXT("Bosque")})
	{
		TestTrue(FString::Printf(TEXT("The map of %s exists"), Zone),
			FPackageName::DoesPackageExist(UCenizaAdventureSubsystem::MapPathForZone(Zone)));
	}
	const UMaterialParameterCollection* Ambient =
		LoadObject<UMaterialParameterCollection>(nullptr, UCenizaAmbientSubsystem::GetCollectionPath());
	if (TestNotNull(TEXT("MPC_Ambient loads"), Ambient))
	{
		for (const FName Name : {UCenizaAmbientSubsystem::ReduceFlickerName, UCenizaAmbientSubsystem::ReduceMotionName})
		{
			TestNotNull(FString::Printf(TEXT("MPC_Ambient has %s"), *Name.ToString()), Ambient->GetScalarParameterByName(Name));
		}
	}
	return true;
}

#endif
