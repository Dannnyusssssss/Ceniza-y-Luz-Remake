#include "Dom/JsonObject.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/Csv/CsvParser.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags SafetyFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Kind of enemy to how far it sees, from Data/Enemies.csv. */
	bool ReadDetectRanges(TMap<FString, double>& Out)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("Enemies.csv"))))
		{
			return false;
		}
		const FCsvParser Parser(MoveTemp(Text));
		const FCsvParser::FRows& Rows = Parser.GetRows();
		if (Rows.IsEmpty())
		{
			return false;
		}
		int32 Column = INDEX_NONE;
		for (int32 Index = 0; Index < Rows[0].Num(); ++Index)
		{
			if (FCString::Stricmp(Rows[0][Index], TEXT("DetectRange")) == 0)
			{
				Column = Index;
			}
		}
		if (Column == INDEX_NONE)
		{
			return false;
		}
		for (int32 Row = 1; Row < Rows.Num(); ++Row)
		{
			if (Rows[Row].IsValidIndex(Column) && FCString::IsNumeric(Rows[Row][Column]))
			{
				Out.Add(Rows[Row][0], FCString::Atod(Rows[Row][Column]));
			}
		}
		return !Out.IsEmpty();
	}

	TSharedPtr<FJsonObject> ReadZonesJson()
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (FFileHelper::LoadFileToString(Text, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("Zones.json"))))
		{
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
			FJsonSerializer::Deserialize(Reader, Root);
		}
		return Root;
	}

	FVector2D SpotOf(const FJsonObject& Object)
	{
		return FVector2D(Object.GetNumberField(TEXT("X")), Object.GetNumberField(TEXT("Y")));
	}

	/**
	 * No arrival point nor beacon of a zone is seen by a group of enemies standing at its places. The game puts each enemy of a
	 * group `spread` away from its centre, in a direction of its own (Ceniza::GroupPosition), so the nearest any of them can be
	 * to a spot is the distance to the centre less the spread. Returns how many pairs of spot and group were checked.
	 */
	int32 CheckArrivals(FAutomationTestBase& Test, const FJsonObject& Zone, const TMap<FString, double>& Ranges)
	{
		const FString ZoneId = Zone.GetStringField(TEXT("id"));
		int32 Checked = 0;
		for (const TSharedPtr<FJsonValue>& GroupValue : Zone.GetArrayField(TEXT("enemies")))
		{
			const FJsonObject& Group = *GroupValue->AsObject();
			const FString GroupId = Group.GetStringField(TEXT("id"));
			double Farthest = 0.0;
			FString FarSighted;
			for (const TSharedPtr<FJsonValue>& Kind : Group.GetArrayField(TEXT("kinds")))
			{
				const double* Range = Ranges.Find(Kind->AsString());
				if (!Test.TestNotNull(FString::Printf(TEXT("%s: %s is in Enemies.csv"), *GroupId, *Kind->AsString()), Range))
				{
					return Checked;
				}
				if (*Range > Farthest)
				{
					Farthest = *Range;
					FarSighted = Kind->AsString();
				}
			}
			const double Seen = Group.GetNumberField(TEXT("spread")) + Farthest;
			for (const TCHAR* Field : {TEXT("entries"), TEXT("beacons")})
			{
				for (const TSharedPtr<FJsonValue>& Value : Zone.GetArrayField(Field))
				{
					const FJsonObject& Spot = *Value->AsObject();
					const double Distance = FVector2D::Distance(SpotOf(Spot), SpotOf(Group));
					++Checked;
					Test.TestTrue(
						FString::Printf(TEXT("%s: %s of %s is out of sight of %s, %s (%.0f > %.0f of range + %.0f of spread)"), *ZoneId,
							*Spot.GetStringField(TEXT("id")), Field, *GroupId, *FarSighted, Distance, Farthest, Seen - Farthest),
						Distance > Seen);
				}
			}
		}
		Test.TestTrue(FString::Printf(TEXT("%s has arrival points"), *ZoneId), !Zone.GetArrayField(TEXT("entries")).IsEmpty());
		return Checked;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FZoneArrivalSafetyTest, "CenizaYLuz.Data.World.ArrivalsAreOutOfSight", SafetyFlags)
bool FZoneArrivalSafetyTest::RunTest(const FString& Parameters)
{
	TMap<FString, double> Ranges;
	const TSharedPtr<FJsonObject> Root = ReadZonesJson();
	if (!TestTrue(TEXT("Enemies.csv can be read"), ReadDetectRanges(Ranges)) || !TestTrue(TEXT("Zones.json can be read"), Root.IsValid()))
	{
		return false;
	}
	// Every zone of the data is checked. These must be there, and all but the village have enemies to check against.
	TArray<FString> Missing = {TEXT("Lumbre"), TEXT("Bosque"), TEXT("Cienaga"), TEXT("Cueva")};
	const TArray<FString> Wild = {TEXT("Bosque"), TEXT("Cienaga"), TEXT("Cueva")};
	for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("zones")))
	{
		const FJsonObject& Zone = *Value->AsObject();
		const FString ZoneId = Zone.GetStringField(TEXT("id"));
		Missing.Remove(ZoneId);
		const int32 Checked = CheckArrivals(*this, Zone, Ranges);
		if (Wild.Contains(ZoneId))
		{
			TestTrue(FString::Printf(TEXT("%s has groups to check"), *ZoneId), Checked > 0);
		}
	}
	TestEqual(TEXT("Every zone asked for is in the data"), Missing.Num(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
