"""World data of import_data.py: items, shop, chests, villagers, dialogues, zones and puzzles.

validate() checks Items, Shop, Chests, Npcs and Dialogues (CSV) and Zones.json, Puzzles.json and Guardian.json, and
returns the tables to create as (asset, source, row struct). The CSV tables are imported from their file; zones,
beacons, gates, puzzles, exits, signs, enemy groups, the ground of the zones, altars, boss rooms and the Guardian are
the part of the JSON that the game needs, flattened here into CSV text. No engine calls.
"""
import csv
import io
import json
import os
import re

ID_RE = re.compile(r"^[A-Za-z0-9_.]+$")
COLOR_RE = re.compile(r"^#[0-9A-Fa-f]{6}$")
ROW_STRUCT = "/Script/CenizaYLuz.Ceniza{}Row"

ITEM_COLS = ["Name", "Type", "NameKey", "DescriptionKey", "MaxCount", "Sellable"]
ITEM_TYPES = ("Currency", "Potion", "Temple", "HeartFragment", "Key", "Special")
SINGLE_TYPES = ("Currency", "Potion", "Temple", "HeartFragment")
SHOP_COLS = ["Name", "Vendor", "Item", "Price", "TempleLevel", "Stock", "Order"]
CHEST_COLS = ["Name", "Zone", "Item", "Amount"]
NPC_COLORS = ["SkinColor", "HairColor", "EyesColor", "IrisColor", "OutfitColor", "OutfitDarkColor", "AccentColor",
              "PantsColor", "BootsColor"]
NPC_COLS = ["Name", "NameKey", "RoleKey", "Model", "HeightScale"] + NPC_COLORS
NPC_MODELS = ("Ilse", "Teo", "Mara", "Oren")
DIALOGUE_COLS = ["Name", "Npc", "State", "Line", "Speaker", "TextKeyAlba", "TextKeyCiro"]
STATES = ("Before", "After", "Finished")
FLAGS = ("BladeTaken", "GameCompleted")
PLAYER = "Player"
# Zones.json "relief" of each zone (zones_terrain.py): key -> (lowest, highest), cm; the seed is a whole number.
RELIEF_RANGES = {"amplitude": (0, 25), "wavelength": (1200, 6000), "outerAmplitude": (0, 150), "seed": (0, 2 ** 31 - 1)}


ABILITIES = ("Pulse", "Dash")
BOSSES = ("Guardian",)
CEILING_RANGE = (1200, 3000)
PIECES = ("stone", "torch", "prism")
ATTACKS = ("sweep", "spikes", "shards")
MAX_PATTERN = 16
SHAPE_COLS = ["Name", "Zone", "Kind", "Ref", "X", "Y", "HalfX", "HalfY", "Height"]
# Guardian.json: its numbers and, per attack, the ones of each. The game checks their ranges when it loads them.
GUARDIAN_NUMBERS = ("maxHealth", "radius", "speed", "awaken", "stalk", "stage2Stalk", "stalkMaxFactor", "stalkTurnRate",
                    "windupTurnRate", "windupTrackShare", "sweepApproach", "rangedApproach", "secondStageAt",
                    "shielding", "stagger", "staggerDamageFactor", "armorDownTime", "dissolve", "dashHitMargin",
                    "leaveMargin", "farDistance", "farSpeed", "farStalk", "farSpikesLead")
GUARDIAN_WHOLE = ("sparksMin", "sparksMax")
ATTACK_TIMES = ("windup", "active", "recover", "damage")
ATTACK_NUMBERS = {"sweep": ("reach", "halfArc"), "spikes": ("radius", "count", "spread", "edgeMargin"),
                  "shards": ("count", "arc", "speed", "radius", "lifetime")}


def is_num(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool) and v - v == 0


def column(name):
    """maxHealth -> MaxHealth."""
    return name[:1].upper() + name[1:]


def shape(zone, kind, ref, x, y, half_x=0, half_y=0, height=0):
    return [zone, kind, ref, x, y, half_x, half_y, height]


class _Checker:
    def __init__(self, rep, tools, text_keys, enemies):
        self.rep = rep
        self.read_csv, self.number, self.unique, self.data_dir = tools
        self.texts = text_keys
        self.enemies = enemies

    def rows(self, name, columns):
        rows = self.read_csv(name, columns, self.rep)
        if rows is None:
            return []
        self.unique(self.rep, name, rows)
        for i, r in rows:
            if not ID_RE.match(r["Name"]):
                self.rep.add(name, i, "Name", f"'{r['Name']}' solo puede tener letras, numeros, '_' y '.'")
        return rows

    def text(self, file, row, column, key):
        if key not in self.texts:
            self.rep.add(file, row, column, f"la clave '{key}' no existe en Texts.csv")

    def integer(self, file, row, column, text, low, high=None):
        v = self.number(self.rep, file, row, column, text, integer=True)
        if v is not None and (v < low or (high is not None and v > high)):
            self.rep.add(file, row, column, f"{v} fuera de [{low}, {high if high is not None else '...'}]")
            return None
        return v

    # CSV

    def items(self):
        f = "Items.csv"
        out = {}
        for i, r in self.rows(f, ITEM_COLS):
            if r["Type"] not in ITEM_TYPES:
                self.rep.add(f, i, "Type", f"'{r['Type']}' no es uno de {'|'.join(ITEM_TYPES)}")
            self.text(f, i, "NameKey", r["NameKey"])
            self.text(f, i, "DescriptionKey", r["DescriptionKey"])
            if r["Sellable"] not in ("true", "false"):
                self.rep.add(f, i, "Sellable", "debe ser true o false")
            out[r["Name"]] = (r["Type"], self.integer(f, i, "MaxCount", r["MaxCount"], 1))
        for kind in SINGLE_TYPES:
            if sum(1 for t, _ in out.values() if t == kind) != 1:
                self.rep.add(f, None, "Type", f"debe haber exactamente un objeto de tipo {kind}")
        return out

    def shop(self, items):
        f = "Shop.csv"
        for i, r in self.rows(f, SHOP_COLS):
            item = items.get(r["Item"])
            if item is None:
                self.rep.add(f, i, "Item", f"'{r['Item']}' no esta en Items.csv")
            self.integer(f, i, "Price", r["Price"], 1)
            self.integer(f, i, "Order", r["Order"], 0)
            stock = self.integer(f, i, "Stock", r["Stock"], -1)
            if stock == 0:
                self.rep.add(f, i, "Stock", "debe ser -1 o mayor que 0")
            level = self.integer(f, i, "TempleLevel", r["TempleLevel"], 0)
            if item is None or level is None or item[1] is None:
                continue
            if item[0] == "Temple" and not 2 <= level <= item[1]:
                self.rep.add(f, i, "TempleLevel", f"{level} debe estar en 2-{item[1]}")
            elif item[0] != "Temple" and level != 0:
                self.rep.add(f, i, "TempleLevel", "solo los temples llevan nivel")

    def chests(self, items):
        f = "Chests.csv"
        out = {}
        for i, r in self.rows(f, CHEST_COLS):
            item = items.get(r["Item"])
            if item is None:
                self.rep.add(f, i, "Item", f"'{r['Item']}' no esta en Items.csv")
            self.integer(f, i, "Amount", r["Amount"], 1, item[1] if item else None)
            out[r["Name"]] = r["Zone"]
        return out

    def npcs(self):
        f = "Npcs.csv"
        names = set()
        for i, r in self.rows(f, NPC_COLS):
            names.add(r["Name"])
            self.text(f, i, "NameKey", r["NameKey"])
            self.text(f, i, "RoleKey", r["RoleKey"])
            if r["Model"] not in NPC_MODELS:
                self.rep.add(f, i, "Model", f"'{r['Model']}' no es uno de {'|'.join(NPC_MODELS)}")
            h = self.number(self.rep, f, i, "HeightScale", r["HeightScale"])
            if h is not None and not 0.5 <= h <= 2.0:
                self.rep.add(f, i, "HeightScale", f"{h} fuera de [0.5, 2]")
            for col in NPC_COLORS:
                if not COLOR_RE.match(r[col]):
                    self.rep.add(f, i, col, f"'{r[col]}' no tiene el formato #RRGGBB")
        return names

    def dialogues(self, npcs):
        f = "Dialogues.csv"
        seen = set()
        states = {}
        for i, r in self.rows(f, DIALOGUE_COLS):
            npc = r["Npc"]
            if npc not in npcs:
                self.rep.add(f, i, "Npc", f"'{npc}' no esta en Npcs.csv")
            if r["State"] not in STATES:
                self.rep.add(f, i, "State", f"'{r['State']}' no es uno de {'|'.join(STATES)}")
            line = self.integer(f, i, "Line", r["Line"], 1)
            if (npc, r["State"], line) in seen:
                self.rep.add(f, i, "Line", "numero de linea repetido")
            seen.add((npc, r["State"], line))
            states.setdefault(npc, set()).add(r["State"])
            if r["Speaker"] not in (npc, PLAYER):
                self.rep.add(f, i, "Speaker", f"debe ser '{npc}' o '{PLAYER}'")
            self.text(f, i, "TextKeyAlba", r["TextKeyAlba"])
            self.text(f, i, "TextKeyCiro", r["TextKeyCiro"])
        for npc in sorted(npcs):
            missing = [s for s in STATES if s not in states.get(npc, set())]
            if missing:
                self.rep.add(f, None, None, f"{npc} no tiene lineas para {', '.join(missing)}")

    # JSON

    def relief(self, file, zone, relief):
        where = f"{zone}.relief"
        if not isinstance(relief, dict) or set(relief) != set(RELIEF_RANGES):
            self.rep.add(file, None, where, f"debe tener {', '.join(RELIEF_RANGES)}")
            return
        for key, (low, high) in RELIEF_RANGES.items():
            v = relief[key]
            if not is_num(v) or not low <= v <= high or (key == "seed" and not isinstance(v, int)):
                self.rep.add(file, None, where, f"{key}: {v!r} fuera de [{low}, {high}]")

    def load_json(self, name):
        path = os.path.join(self.data_dir, name)
        if not os.path.isfile(path):
            self.rep.add(name, None, None, f"no existe ({path})")
            return None
        try:
            with open(path, encoding="utf-8-sig") as fh:
                data = json.load(fh)
        except ValueError as e:
            self.rep.add(name, None, None, f"no es JSON valido: {e}")
            return None
        if not isinstance(data, dict):
            self.rep.add(name, None, None, "la raiz debe ser un objeto")
            return None
        return data

    def objects(self, file, where, items, numbers=(), positive=()):
        """The elements of a list that have a valid, unique id and the numbers asked for."""
        if not isinstance(items, list):
            self.rep.add(file, None, where, "debe ser una lista")
            return []
        out, ids = [], set()
        for n, it in enumerate(items):
            if not isinstance(it, dict) or not ID_RE.match(str(it.get("id", ""))) or it["id"] in ids:
                self.rep.add(file, None, where, f"elemento {n}: falta 'id' valido o esta repetido")
                continue
            ids.add(it["id"])
            bad = [k for k in tuple(numbers) + tuple(positive) if not is_num(it.get(k))]
            bad += [k for k in positive if k not in bad and it[k] <= 0]
            if bad:
                self.rep.add(file, None, where, f"{it['id']}: numeros no validos en {', '.join(bad)}")
                continue
            out.append(it)
        return out

    def zones(self, chests, npcs):
        f = "Zones.json"
        data = self.load_json(f)
        world = {"zones": [], "beacons": [], "gates": [], "signs": {}, "puzzles": {}, "exits": [], "signRows": [],
                 "groups": [], "shapes": [], "shrines": [], "bossRooms": []}
        if data is None:
            return world
        zones = self.objects(f, "zones", data.get("zones"))
        entries = {z["id"]: [e["id"] for e in self.objects(f, f"{z['id']}.entries", z.get("entries"), ("X", "Y"))]
                   for z in zones}
        start, entry = data.get("startZone"), data.get("startEntry")
        if entry not in entries.get(start, []):
            self.rep.add(f, None, "startZone", "startZone/startEntry no existen")
        placed, seen_beacons, seen_gates, seen_shrines, seen_bosses = [], set(), set(), set(), set()
        for z in zones:
            zid = z["id"]
            self.text(f, None, f"{zid}.nameKey", z.get("nameKey"))
            self.relief(f, zid, z.get("relief"))
            world["zones"].append((zid, z.get("nameKey"), entries[zid], entry if zid == start else ""))
            self.ground(f, z, world)
            for e in self.objects(f, f"{zid}.entries", z.get("entries"), ("X", "Y")):
                world["shapes"].append(shape(zid, "entry", e["id"], e["X"], e["Y"]))
            self.shrines(f, z, world, seen_shrines)
            self.boss_room(f, z, world, seen_bosses)
            for c in self.objects(f, f"{zid}.chests", z.get("chests"), ("X", "Y")):
                placed.append(c["id"])
                if chests.get(c["id"]) != zid:
                    self.rep.add(f, None, f"{zid}.chests", f"'{c['id']}' no es un cofre de esta zona en Chests.csv")
                world["shapes"].append(shape(zid, "chest", c["id"], c["X"], c["Y"]))
            for b in self.objects(f, f"{zid}.beacons", z.get("beacons"), ("X", "Y")):
                if b.get("entry") not in entries[zid] or b["id"] in seen_beacons:
                    self.rep.add(f, None, f"{zid}.beacons", f"{b['id']}: 'entry' desconocida o faro repetido")
                seen_beacons.add(b["id"])
                world["beacons"].append((b["id"], zid, b.get("entry")))
            for n in self.objects(f, f"{zid}.npcs", z.get("npcs"), ("X", "Y")):
                if n["id"] not in npcs:
                    self.rep.add(f, None, f"{zid}.npcs", f"'{n['id']}' no esta en Npcs.csv")
            for g in self.objects(f, f"{zid}.gates", z.get("gates"), ("X", "Y"), ("halfX", "halfY", "height")):
                opens = g.get("opens") if isinstance(g.get("opens"), dict) else {}
                kind = opens.get("kind")
                if kind in ("flag", "puzzle", "key", "boss"):
                    target = str(opens.get(kind, ""))
                elif kind == "sealed":
                    target = str(opens.get("textKey", ""))
                    self.text(f, None, f"{g['id']}.textKey", target)
                else:
                    target = ""
                if not (kind == "shatter" or (kind in ("flag", "puzzle", "key", "boss", "sealed") and ID_RE.match(target))):
                    self.rep.add(f, None, f"{zid}.gates", f"{g['id']}: 'opens' no valido")
                    continue
                if g["id"] in seen_gates:
                    self.rep.add(f, None, f"{zid}.gates", f"{g['id']}: puerta repetida")
                seen_gates.add(g["id"])
                world["gates"].append((g["id"], zid, kind, target))
                world["shapes"].append(shape(zid, "gate", g["id"], g["X"], g["Y"], g["halfX"], g["halfY"]))
            signs = self.objects(f, f"{zid}.signs", z.get("signs"), ("X", "Y"))
            for s in signs:
                self.text(f, None, f"{s['id']}.textKey", s.get("textKey"))
                world["signRows"].append((s["id"], zid, s.get("textKey")))
            world["signs"][zid] = {s["id"] for s in signs}
            for x in self.objects(f, f"{zid}.exits", z.get("exits"), ("X", "Y"), ("halfX", "halfY")):
                if x.get("entry") not in entries.get(x.get("to"), []):
                    self.rep.add(f, None, f"{zid}.exits", f"{x['id']}: destino desconocido")
                world["exits"].append((x["id"], zid, x.get("to"), x.get("entry")))
                world["shapes"].append(shape(zid, "exit", x["id"], x["X"], x["Y"], x["halfX"], x["halfY"]))
            for e in self.objects(f, f"{zid}.enemies", z.get("enemies"), ("X", "Y", "spread")):
                unknown = [k for k in e.get("kinds", []) if k not in self.enemies]
                if unknown or not e.get("kinds"):
                    self.rep.add(f, None, f"{zid}.enemies", f"{e['id']}: enemigos desconocidos {unknown}")
                    continue
                world["groups"].append((e["id"], zid, e["spread"], ";".join(e["kinds"])))
            for b in self.objects(f, f"{zid}.blocks", z.get("blocks"), ("X", "Y", "height"), ("halfX", "halfY")):
                # A crack (or deep water) is the only block without height.
                crack = b.get("kind") == "crack"
                if (b["height"] != 0) if crack else (b["height"] <= 0):
                    self.rep.add(f, None, f"{zid}.blocks", f"{b['id']}: 'height' es 0 solo en las grietas")
                    continue
                world["shapes"].append(shape(zid, "crack" if crack else "wall", "", b["X"], b["Y"], b["halfX"], b["halfY"]))
            world["puzzles"][zid] = list(z.get("puzzles", []))
        for chest in sorted(set(chests) | set(placed)):
            if placed.count(chest) != 1:
                self.rep.add(f, None, "chests", f"el cofre '{chest}' debe estar colocado una sola vez")
        return world

    def ground(self, file, z, world):
        zid = z["id"]
        half = (z.get("halfX"), z.get("halfY"))
        if not all(is_num(v) and v > 0 for v in half):
            self.rep.add(file, None, zid, "halfX y halfY deben ser numeros positivos")
            return
        ceiling = z.get("ceilingHeight", 0)
        low, high = CEILING_RANGE
        if "ceilingHeight" in z and not (isinstance(ceiling, int) and low <= ceiling <= high):
            self.rep.add(file, None, f"{zid}.ceilingHeight", f"debe ser un entero de {low} a {high}")
            ceiling = 0
        world["shapes"].append(shape(zid, "bounds", "", 0, 0, half[0], half[1], ceiling))

    def shrines(self, file, z, world, seen):
        zid = z["id"]
        for s in self.objects(file, f"{zid}.shrines", z.get("shrines", []), ("X", "Y")):
            if s.get("ability") not in ABILITIES or s["id"] in seen:
                self.rep.add(file, None, f"{zid}.shrines", f"{s['id']}: habilidad desconocida o altar repetido")
                continue
            seen.add(s["id"])
            world["shrines"].append((s["id"], zid, s["ability"], s["X"], s["Y"]))

    def boss_room(self, file, z, world, seen):
        zid, room = z["id"], z.get("bossRoom")
        if room is None:
            return
        where = f"{zid}.bossRoom"
        keys = ("X", "Y", "YawDegrees", "minX", "maxX", "minY", "maxY")
        if not isinstance(room, dict) or room.get("id") not in BOSSES or room["id"] in seen \
                or not all(is_num(room.get(k)) for k in keys):
            self.rep.add(file, None, where, "jefe desconocido o repetido, o numeros no validos")
            return
        if not (room["minX"] < room["maxX"] and room["minY"] < room["maxY"]
                and room["minX"] <= room["X"] <= room["maxX"] and room["minY"] <= room["Y"] <= room["maxY"]):
            self.rep.add(file, None, where, "la sala debe tener min < max y contener al jefe")
            return
        seen.add(room["id"])
        world["bossRooms"].append((room["id"], zid) + tuple(room[k] for k in keys))

    def guardian(self, world):
        """(columns, row) of the Guardian, or None without a room for it."""
        if not world["bossRooms"]:
            return None
        f = "Guardian.json"
        data = self.load_json(f)
        if data is None:
            return None
        self.text(f, None, "nameKey", data.get("nameKey"))
        attacks = data.get("attacks") if isinstance(data.get("attacks"), dict) else {}
        patterns = data.get("patterns") if isinstance(data.get("patterns"), dict) else {}
        cols, row, bad = ["Name"], [data.get("id")], []
        if data.get("id") not in BOSSES:
            bad.append("id")
        for key in GUARDIAN_NUMBERS + GUARDIAN_WHOLE:
            value = data.get(key)
            if not is_num(value) or (key in GUARDIAN_WHOLE and not isinstance(value, int)):
                bad.append(key)
            cols.append(column(key))
            row.append(value)
        for stage in ("stage1", "stage2", "far"):
            names = patterns.get(stage)
            if not isinstance(names, list) or not 1 <= len(names) <= MAX_PATTERN or any(n not in ATTACKS for n in names):
                bad.append("patterns." + stage)
                names = []
            cols.append(column(stage))
            row.append(";".join(names))
        for attack in ATTACKS:
            numbers = attacks.get(attack) if isinstance(attacks.get(attack), dict) else {}
            for key in ATTACK_TIMES + ATTACK_NUMBERS[attack]:
                value = numbers.get(key)
                if not is_num(value) or (key == "count" and not isinstance(value, int)):
                    bad.append(f"attacks.{attack}.{key}")
                cols.append(column(attack) + column(key))
                row.append(value)
        if bad:
            self.rep.add(f, None, None, f"valores no validos en {', '.join(bad)}")
            return None
        return cols, row

    def cells(self, file, pid, where, items, cols, rows):
        out = []
        for c in items if isinstance(items, list) else []:
            col, row = (c.get("col"), c.get("row")) if isinstance(c, dict) else (None, None)
            if not isinstance(col, int) or not isinstance(row, int) or not (0 <= col < cols and 0 <= row < rows):
                self.rep.add(file, None, where, f"{pid}: celda fuera de la rejilla")
                continue
            out.append((col, row))
        return out

    def puzzles(self, world):
        f = "Puzzles.json"
        data = self.load_json(f)
        if data is None:
            return []
        zone_ids = [z[0] for z in world["zones"]]
        out = []
        for p in self.objects(f, "puzzles", data.get("puzzles")):
            pid, zone, kind, hint = p["id"], p.get("zone"), p.get("kind"), p.get("hintSign")
            if zone not in zone_ids or pid not in world["puzzles"].get(zone, []):
                self.rep.add(f, None, "zone", f"{pid}: la zona '{zone}' no existe o no lo lista en 'puzzles'")
            if hint not in world["signs"].get(zone, set()):
                self.rep.add(f, None, "hintSign", f"{pid}: la pista '{hint}' no es un cartel de la zona")
            row = dict.fromkeys(("OriginX", "OriginY", "CellSize", "Cols", "Rows"), 0)
            row.update(Name=pid, Zone=zone, Kind=kind, HintSign=hint, Solids="", Blocks="", Plates="", Switches="", Order="",
                       Symbols="")
            if kind == "sequence":
                switches = self.objects(f, f"{pid}.switches", p.get("switches"), ("X", "Y"))
                ids = [s["id"] for s in switches]
                symbols = [str(s.get("symbol", "")) for s in switches]
                for s in symbols:
                    self.text(f, None, "symbol", "Symbol." + s)
                piece = p.get("piece", "stone")
                if "piece" in p and piece not in PIECES:
                    self.rep.add(f, None, "piece", f"{pid}: 'piece' debe ser stone, torch o prism")
                    piece = "stone"
                for s in switches:
                    world["shapes"].append(shape(zone, piece, s["id"], s["X"], s["Y"]))
                order = p.get("order") if isinstance(p.get("order"), list) else []
                if not ids or not order or any(o not in ids for o in order):
                    self.rep.add(f, None, "order", f"{pid}: el orden debe usar sus interruptores")
                row.update(Switches=";".join(ids), Order=";".join(str(o) for o in order), Symbols=";".join(symbols))
            elif kind == "blocks":
                origin = p.get("origin") if isinstance(p.get("origin"), dict) else {}
                size, cols, rows = p.get("cellSize"), p.get("cols"), p.get("rows")
                if not (is_num(origin.get("X")) and is_num(origin.get("Y")) and is_num(size) and size > 0
                        and isinstance(cols, int) and isinstance(rows, int) and cols > 0 and rows > 0):
                    self.rep.add(f, None, "blocks", f"{pid}: rejilla no valida")
                    continue
                lists = {k: self.cells(f, pid, k, p.get(k), cols, rows) for k in ("solids", "blocks", "plates")}
                if not lists["plates"] or len(lists["plates"]) > len(lists["blocks"]):
                    self.rep.add(f, None, "plates", f"{pid}: hace falta una placa y un bloque para cada una")
                if set(lists["solids"]) & set(lists["blocks"] + lists["plates"]):
                    self.rep.add(f, None, "solids", f"{pid}: una roca pisa un bloque o una placa")
                reset = p.get("reset")
                if not isinstance(reset, dict) or not is_num(reset.get("X")) or not is_num(reset.get("Y")):
                    self.rep.add(f, None, "reset", f"{pid}: falta el boton de reinicio")
                row.update(OriginX=origin["X"], OriginY=origin["Y"], CellSize=size, Cols=cols, Rows=rows,
                           **{k.capitalize(): ";".join(f"{c}:{r}" for c, r in v) for k, v in lists.items()})
            else:
                self.rep.add(f, None, "kind", f"{pid}: 'kind' debe ser blocks o sequence")
            out.append(row)
        known = {row["Name"] for row in out}
        for zone, listed in world["puzzles"].items():
            for pid in listed:
                if pid not in known:
                    self.rep.add(f, None, "puzzles", f"la zona {zone} lista '{pid}', que no existe")
        return out

    def gate_targets(self, world, items, puzzles):
        known = {p["Name"] for p in puzzles}
        for gid, _, kind, target in world["gates"]:
            ok = (kind == "flag" and target in FLAGS) or (kind == "puzzle" and target in known) \
                or (kind == "key" and items.get(target, ("",))[0] == "Key") or kind in ("shatter", "sealed") \
                or (kind == "boss" and target in BOSSES and any(room[0] == target for room in world["bossRooms"]))
            if not ok:
                self.rep.add("Zones.json", None, "gates", f"{gid}: '{target}' no es una marca, puzzle, llave o jefe")


def _csv_text(header, rows):
    out = io.StringIO()
    writer = csv.writer(out, lineterminator="\n")
    writer.writerow(header)
    writer.writerows(rows)
    return out.getvalue()


def validate(rep, tools, text_keys, enemies):
    """tools = (read_csv, number, unique, data_dir) of import_data. Returns [(asset, csv_name, csv_text, struct)]."""
    check = _Checker(rep, tools, text_keys, enemies)
    items = check.items()
    check.shop(items)
    chests = check.chests(items)
    npcs = check.npcs()
    check.dialogues(npcs)
    world = check.zones(chests, npcs)
    puzzles = check.puzzles(world)
    check.gate_targets(world, items, puzzles)
    guardian = check.guardian(world)

    tables = [("DT_" + name, name + ".csv", None, ROW_STRUCT.format(row))
              for name, row in (("Items", "Item"), ("Shop", "Shop"), ("Chests", "Chest"), ("Npcs", "Npc"),
                                ("Dialogues", "Dialogue"))]
    puzzle_cols = ["Name", "Zone", "Kind", "HintSign", "OriginX", "OriginY", "CellSize", "Cols", "Rows", "Solids",
                   "Blocks", "Plates", "Switches", "Order", "Symbols"]
    generated = (
        ("Zones", "Zone", ["Name", "NameKey", "Entries", "StartEntry"],
         [(z, key, ";".join(entries), start) for z, key, entries, start in world["zones"]]),
        ("Beacons", "Beacon", ["Name", "Zone", "Entry"], world["beacons"]),
        ("Gates", "Gate", ["Name", "Zone", "Kind", "Target"], world["gates"]),
        ("Puzzles", "Puzzle", puzzle_cols, [[p[c] for c in puzzle_cols] for p in puzzles]),
        ("Exits", "Exit", ["Name", "Zone", "ToZone", "ToEntry"], world["exits"]),
        ("Signs", "Sign", ["Name", "Zone", "TextKey"], world["signRows"]),
        ("EnemyGroups", "EnemyGroup", ["Name", "Zone", "Spread", "Kinds"], world["groups"]),
    )
    for name, row, header, rows in generated:
        tables.append(("DT_" + name, name + ".json", _csv_text(header, rows), ROW_STRUCT.format(row)))
    # Tables the game treats as optional: only when the data has something for them.
    if world["shapes"]:
        numbered = [[f"{s[0]}.{s[1]}.{n:03d}"] + s for n, s in enumerate(world["shapes"], 1)]
        tables.append(("DT_ZoneShapes", "Zones.json", _csv_text(SHAPE_COLS, numbered), ROW_STRUCT.format("ZoneShape")))
    if world["shrines"]:
        header = ["Name", "Zone", "Ability", "X", "Y"]
        tables.append(("DT_Shrines", "Zones.json", _csv_text(header, world["shrines"]), ROW_STRUCT.format("Shrine")))
    if world["bossRooms"]:
        header = ["Name", "Zone", "X", "Y", "YawDegrees", "MinX", "MaxX", "MinY", "MaxY"]
        tables.append(("DT_BossRooms", "Zones.json", _csv_text(header, world["bossRooms"]), ROW_STRUCT.format("BossRoom")))
    if guardian:
        tables.append(("DT_Guardian", "Guardian.json", _csv_text(guardian[0], [guardian[1]]), ROW_STRUCT.format("Guardian")))
    return tables
