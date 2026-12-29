#include "CenizaCatalogShapeCheck.h"

#include "CenizaCatalog.h"
#include "CenizaGeometry.h"

namespace Ceniza
{
	namespace
	{
		constexpr double MinCeiling = 1200.0;
		constexpr double MaxCeiling = 3000.0;

		struct FShapeCheck
		{
			const FGameCatalog& Catalog;
			TArray<FString>& Errors;

			void Expect(bool bCondition, const TCHAR* Table, FName Id, const TCHAR* Problem)
			{
				if (!bCondition)
				{
					Errors.Add(FString::Printf(TEXT("%s %s: %s"), Table, *Id.ToString(), Problem));
				}
			}

			/** Written so that NaN fails. */
			void InRange(const TCHAR* Field, double Value, double Min, double Max)
			{
				Expect(Value >= Min && Value <= Max, TEXT("Ability"), FName(Field), TEXT("out of range"));
			}

			void CheckAbilities()
			{
				const bool bUsed = !Catalog.Shrines.IsEmpty() ||
								   Catalog.Puzzles.ContainsByPredicate([](const FPuzzleDef& Puzzle) { return Puzzle.NeedsPulse(); });
				if (!bUsed)
				{
					return;
				}
				const FPulseParams& Pulse = Catalog.Pulse;
				InRange(TEXT("Pulse.Cooldown"), Pulse.Cooldown, 0.2, 10.0);
				InRange(TEXT("Pulse.CombatCooldown"), Pulse.CombatCooldown, FMath::Max(Pulse.Cooldown, 0.2), 10.0);
				InRange(TEXT("Pulse.Speed"), Pulse.Speed, 500.0, 6000.0);
				InRange(TEXT("Pulse.Range"), Pulse.Range, 500.0, 4000.0);
				InRange(TEXT("Pulse.Radius"), Pulse.Radius, 5.0, 100.0);
				InRange(TEXT("Pulse.Damage"), Pulse.Damage, 1.0, 200.0);
				InRange(TEXT("Pulse.AimHalfAngle"), Pulse.AimHalfAngle, 0.0, 0.8);
				InRange(TEXT("Pulse.PieceRadius"), Pulse.PieceRadius, 20.0, 150.0);
				InRange(TEXT("Pulse.ShotHeight"), Pulse.ShotHeight, 30.0, 200.0);
				const FDashParams& Dash = Catalog.Dash;
				InRange(TEXT("Dash.Cooldown"), Dash.Cooldown, 0.2, 10.0);
				InRange(TEXT("Dash.Distance"), Dash.Distance, 500.0, 1000.0);
				InRange(TEXT("Dash.Duration"), Dash.Duration, 0.05, 1.0);
				InRange(TEXT("Dash.MinDistance"), Dash.MinDistance, 0.0, 200.0);
				InRange(TEXT("Player.Radius"), Catalog.PlayerRadius, 10.0, 100.0);
			}

			/** The charges, the perfect dodge and the counter are there everywhere, also in the arena. */
			void CheckCombatKit()
			{
				const FCombatKitParams& Kit = Catalog.Kit;
				InRange(TEXT("Charges.Max"), Kit.Charges.Max, 1.0, 6.0);
				InRange(TEXT("Charges.HitsPerCharge"), Kit.Charges.HitsPerCharge, 1.0, 10.0);
				InRange(TEXT("Charges.PerfectDodgeGain"), Kit.Charges.PerfectDodgeGain, 0.0, 3.0);
				InRange(TEXT("Charges.CalmRefillDelay"), Kit.Charges.CalmRefillDelay, 0.0, 15.0);
				InRange(TEXT("PerfectDodge.Window"), Kit.PerfectDodge.Window, 0.05, 0.5);
				InRange(TEXT("PerfectDodge.HitStop"), Kit.PerfectDodge.HitStop, 0.0, 0.2);
				InRange(TEXT("Counter.Duration"), Kit.Counter.Duration, 0.5, 10.0);
				InRange(TEXT("Counter.DamageFactor"), Kit.Counter.DamageFactor, 1.0, 4.0);
			}

			/** Only data with talismans needs their numbers. */
			void CheckTalismans()
			{
				const bool bUsed = Catalog.Items.ContainsByPredicate([](const FItemDef& Item) { return Item.Type == EItemType::Special; });
				if (!bUsed)
				{
					return;
				}
				const FTalismanRules& Rules = Catalog.Talismans;
				InRange(TEXT("Talisman.Slots"), Rules.Slots, 1.0, MaxTalismanSlots);
				InRange(TEXT("Talisman.DodgeCooldownFactor"), Rules.DodgeCooldownFactor, 0.1, 1.0);
				InRange(TEXT("Talisman.ChargeBonus"), Rules.ChargeBonus, 0.0, 3.0);
				InRange(TEXT("Talisman.ChargeHitsPerCharge"), Rules.ChargeHitsPerCharge, 1.0, 10.0);
				InRange(TEXT("Talisman.PotionGuardTime"), Rules.PotionGuardTime, 0.0, 5.0);
				InRange(TEXT("Talisman.SparkFactor"), Rules.SparkFactor, 1.0, 3.0);
				InRange(TEXT("Talisman.CounterDamageFactor"), Rules.CounterDamageFactor, 1.0, 4.0);
				InRange(TEXT("Talisman.BreakArmorDownBonus"), Rules.BreakArmorDownBonus, 0.0, 10.0);
				InRange(TEXT("Talisman.BreakStaggerBonus"), Rules.BreakStaggerBonus, 0.0, 5.0);
				InRange(TEXT("Charges.Max+Talisman.ChargeBonus"), Catalog.Kit.Charges.Max + Rules.ChargeBonus, 1.0, 6.0);
				for (const FItemDef& Item : Catalog.Items)
				{
					// Never sold: what is worn is always owned.
					Expect(Item.Type != EItemType::Special || (Item.MaxCount == 1 && !Item.bSellable), TEXT("Item"), Item.Id,
						TEXT("a talisman is only one and is not sold"));
				}
			}

			void CheckShrinesAndBosses()
			{
				TSet<FName> Seen;
				for (const FShrineDef& Shrine : Catalog.Shrines)
				{
					bool bRepeated = false;
					Seen.Add(Shrine.Id, &bRepeated);
					Expect(!bRepeated && !Shrine.Id.IsNone(), TEXT("Shrine"), Shrine.Id, TEXT("id empty or repeated"));
					Expect(Catalog.FindZone(Shrine.Zone) != nullptr, TEXT("Shrine"), Shrine.Id, TEXT("unknown zone"));
					Expect(IsAbility(Shrine.Ability), TEXT("Shrine"), Shrine.Id, TEXT("unknown ability"));
					Expect(IsInZone(Shrine.Zone, Shrine.Position), TEXT("Shrine"), Shrine.Id, TEXT("outside its zone"));
				}
				if (Catalog.bHasGuardian)
				{
					ValidateGuardian(Catalog.Guardian, Errors);
					ValidateGuardianEncounter(Catalog.Encounter, Errors);
				}
				Seen.Reset();
				for (const FBossRoomDef& Room : Catalog.BossRooms)
				{
					bool bRepeated = false;
					Seen.Add(Room.Id, &bRepeated);
					Expect(!bRepeated && IsBoss(Room.Id), TEXT("BossRoom"), Room.Id, TEXT("unknown or repeated boss"));
					Expect(Catalog.bHasGuardian, TEXT("BossRoom"), Room.Id, TEXT("no numbers of the boss"));
					Expect(Catalog.FindZone(Room.Zone) != nullptr, TEXT("BossRoom"), Room.Id, TEXT("unknown zone"));
					const bool bArea = IsUsableBox(Room.Area) && Room.Area.Min.X < Room.Area.Max.X && Room.Area.Min.Y < Room.Area.Max.Y;
					Expect(bArea && IsFinitePoint(Room.Position) && Room.Area.IsInsideOrOn(Room.Position) && FMath::IsFinite(Room.Yaw),
						TEXT("BossRoom"), Room.Id, TEXT("bad room or place"));
					Expect(!bArea || (IsInZone(Room.Zone, Room.Area.Min) && IsInZone(Room.Zone, Room.Area.Max)), TEXT("BossRoom"), Room.Id,
						TEXT("the room leaves the zone"));
				}
			}

			/** True if the zone has no shape or the point is finite and inside it. */
			bool IsInZone(FName Zone, const FVector2D& Point) const
			{
				const FZoneDef* Def = Catalog.FindZone(Zone);
				return !Def || !Def->HasShape() || (IsFinitePoint(Point) && Def->Bounds.IsInsideOrOn(Point));
			}

			void CheckZones()
			{
				for (const FZoneDef& Zone : Catalog.Zones)
				{
					Expect(Zone.CeilingHeight == 0.0 || (Zone.CeilingHeight >= MinCeiling && Zone.CeilingHeight <= MaxCeiling),
						TEXT("Zone"), Zone.Id, TEXT("ceiling height out of range"));
					if (!Zone.HasShape())
					{
						continue;
					}
					Expect(IsUsableBox(Zone.Bounds), TEXT("Zone"), Zone.Id, TEXT("bad size"));
					CheckGround(Zone);
					CheckThings(Zone);
				}
			}

			void CheckGround(const FZoneDef& Zone)
			{
				for (const FBox2D& Wall : Zone.Walls)
				{
					Expect(IsUsableBox(Wall), TEXT("Zone"), Zone.Id, TEXT("bad wall"));
				}
				for (const FBox2D& Crack : Zone.Cracks)
				{
					Expect(IsUsableBox(Crack), TEXT("Zone"), Zone.Id, TEXT("bad crack"));
				}
				if (!Zone.EntryPositions.Num() || Zone.EntryPositions.Num() != Zone.Entries.Num())
				{
					Expect(false, TEXT("Zone"), Zone.Id, TEXT("every arrival point needs its place"));
					return;
				}
				for (int32 Index = 0; Index < Zone.Entries.Num(); ++Index)
				{
					const FVector2D& Point = Zone.EntryPositions[Index];
					Expect(IsInZone(Zone.Id, Point) && !CircleOverlapsAny(Point, Catalog.PlayerRadius, Zone.Walls) &&
							   !CircleOverlapsAny(Point, Catalog.PlayerRadius, Zone.Cracks),
						TEXT("Entry"), Zone.Entries[Index], TEXT("outside the zone, in a wall or over a crack"));
				}
			}

			void CheckThings(const FZoneDef& Zone)
			{
				for (const FGateDef& Gate : Catalog.Gates)
				{
					if (Gate.Zone != Zone.Id)
					{
						continue;
					}
					Expect(IsUsableBox(Gate.Area), TEXT("Gate"), Gate.Id, TEXT("no place"));
					Expect(Gate.Kind != EGateKind::Boss || Catalog.FindBossRoom(Gate.Target), TEXT("Gate"), Gate.Id,
						TEXT("the boss has no room"));
				}
				for (const FExitDef& Exit : Catalog.Exits)
				{
					Expect(Exit.Zone != Zone.Id || IsUsableBox(Exit.Area), TEXT("Exit"), Exit.Id, TEXT("no place"));
				}
				for (const FChestDef& Chest : Catalog.Chests)
				{
					Expect(Chest.Zone != Zone.Id || (Chest.bPlaced && IsInZone(Zone.Id, Chest.Position)), TEXT("Chest"), Chest.Id,
						TEXT("no place in its zone"));
				}
				for (const FPuzzleDef& Puzzle : Catalog.Puzzles)
				{
					Expect(Puzzle.Zone != Zone.Id || Puzzle.Kind != EPuzzleKind::Sequence ||
							   Puzzle.SwitchPositions.Num() == Puzzle.Switches.Num(),
						TEXT("Puzzle"), Puzzle.Id, TEXT("every switch needs its place"));
				}
			}
		};
	} // namespace

	void CheckCatalogShapes(const FGameCatalog& Catalog, TArray<FString>& Errors)
	{
		FShapeCheck Check{Catalog, Errors};
		Check.CheckAbilities();
		Check.CheckCombatKit();
		Check.CheckTalismans();
		Check.CheckShrinesAndBosses();
		Check.CheckZones();
	}
} // namespace Ceniza
