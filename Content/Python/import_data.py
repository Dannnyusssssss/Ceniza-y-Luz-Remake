"""Validates Data/*.csv and imports them as DataTables and a String Table.

Run by ./Scripts/import.ps1 -DataOnly (inside the editor). The validation is plain Python and runs first;
nothing is created if any check fails. The data folder can be replaced with the CENIZA_DATA_DIR
environment variable (used to test the validation with broken files).

Creates in /Game/Data: DT_Balance, DT_Characters, DT_Quality, DT_Enemies, DT_Waves (row structs in CenizaDataRows.h),
the world tables (world_data.py: DT_Items, DT_Shop, DT_Chests, DT_Npcs, DT_Dialogues and, from Zones.json and
Puzzles.json, DT_Zones, DT_Beacons, DT_Gates, DT_Puzzles; row structs in CenizaWorldRows.h) and ST_Texts.
Data/Arena.json is only validated (the map assembly reads it; it is not an asset).
"""
import csv
import io
import json
import os
import re
import sys

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import world_data  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
DATA_DIR = os.environ.get("CENIZA_DATA_DIR") or os.path.join(REPO, "Data")
DEST = "/Game/Data"

COLOR = re.compile(r"^#[0-9A-Fa-f]{6}$")
HAIR = ("LongLoose", "ShortSpiky")
ACCESSORY = ("Cape", "Scarf")
BOOLS = ("true", "false")
FLOAT_RE = re.compile(r"^[-+]?(\d+\.?\d*|\.\d+)([eE][-+]?\d+)?$")
INT_RE = re.compile(r"^[-+]?\d+$")

BALANCE_COLS = ["Name", "Group", "Value", "Min", "Max", "Unit"]
COLOR_COLS = ["SkinColor", "HairColor", "EyesColor", "IrisColor", "OutfitColor", "OutfitDarkColor",
              "AccentColor", "ClothColor", "PantsColor", "BootsColor", "BladeColor", "HiltColor", "GuardColor"]
CHAR_COLS = ["Name", "NameKey", "TaglineKey", "SiblingId", "HairStyle", "Accessory", "HeightScale"] + COLOR_COLS
QUALITY_COLS = ["Name", "Level", "HardwareScaling", "MaxRenderHeight", "ShadowMapSize", "SoftShadows", "Bloom",
                "MsaaSamples", "Fxaa", "LightShafts"]
QUALITY_NAMES = ["Low", "Medium", "High", "Epic"]
TEXT_COLS = ["Key", "SourceString"]
BEHAVIORS = ("Charger", "Circler", "Brute", "Shooter")
ENEMY_COLS = ["Name", "NameKey", "Behavior", "MaxHealth", "Radius", "Speed", "DetectRange", "AttackRange", "Windup", "Active",
              "ImpactDelay", "Recover", "Damage", "HitRadius", "Staggerable", "KnockbackTaken", "SparksMin", "SparksMax", "LungeSpeed",
              "CircleRadius", "CircleTimeMin", "CircleTimeMax", "DashSpeed", "SlamReach", "PreferredRangeMin",
              "PreferredRangeMax", "ProjectileSpeed", "ProjectileRadius", "ProjectileLifetime", "BodyColor", "AccentColor",
              "GlowColor"]
ENEMY_INT_COLS = ("Damage", "SparksMin", "SparksMax")
ENEMY_BOOL_COLS = ("Staggerable",)
ENEMY_TEXT_COLS = ("Name", "NameKey", "Behavior", "BodyColor", "AccentColor", "GlowColor")
WAVE_COLS = ["Name", "Wave", "Kind", "Count"]


class Report:
    def __init__(self):
        self.errors = []

    def add(self, file, row, column, message):
        where = file + (f", fila {row}" if row else "") + (f", columna {column}" if column else "")
        self.errors.append(f"{where}: {message}")


def read_csv(name, columns, rep):
    """Returns the data rows as (line number, dict); records errors for a missing file or wrong header."""
    path = os.path.join(DATA_DIR, name)
    if not os.path.isfile(path):
        rep.add(name, None, None, f"no existe ({path})")
        return None
    with open(path, encoding="utf-8-sig", newline="") as f:
        rows = list(csv.reader(f))
    if not rows or rows[0] != columns:
        rep.add(name, 1, None, "columnas incorrectas; se esperaba " + ",".join(columns)
                + " y hay " + (",".join(rows[0]) if rows else "(archivo vacio)"))
        return None
    out = []
    for i, r in enumerate(rows[1:], start=2):
        if not r:
            continue
        if len(r) != len(columns):
            rep.add(name, i, None, f"tiene {len(r)} columnas y deberia tener {len(columns)}")
            continue
        out.append((i, dict(zip(columns, r))))
    return out


def number(rep, file, row, col, text, integer=False):
    ok = INT_RE.match(text) if integer else FLOAT_RE.match(text)
    if not ok:
        rep.add(file, row, col, f"'{text}' no es un numero {'entero ' if integer else ''}valido")
        return None
    return int(text) if integer else float(text)


def unique(rep, file, rows, col="Name"):
    seen = {}
    for i, r in rows:
        n = r[col]
        if not n.strip():
            rep.add(file, i, col, "vacio")
        elif n in seen:
            rep.add(file, i, col, f"'{n}' repetido (ya en la fila {seen[n]})")
        else:
            seen[n] = i


def validate_texts(rep):
    rows = read_csv("Texts.csv", TEXT_COLS, rep)
    keys = set()
    if rows is not None:
        unique(rep, "Texts.csv", rows, "Key")
        for i, r in rows:
            if not r["SourceString"].strip():
                rep.add("Texts.csv", i, "SourceString", "vacio")
            keys.add(r["Key"])
    return keys


def validate_balance(rep):
    f = "Balance.csv"
    rows = read_csv(f, BALANCE_COLS, rep)
    if rows is None:
        return
    unique(rep, f, rows)
    for i, r in rows:
        group = r["Name"].split(".")[0]
        if "." not in r["Name"] or r["Group"] != group:
            rep.add(f, i, "Group", f"debe ser '{group}' (nombre de fila 'Grupo.Parametro')")
        if not r["Unit"].strip():
            rep.add(f, i, "Unit", "vacio")
        v, lo, hi = (number(rep, f, i, c, r[c]) for c in ("Value", "Min", "Max"))
        if None in (v, lo, hi):
            continue
        if lo > hi:
            rep.add(f, i, "Min", f"Min ({lo}) es mayor que Max ({hi})")
        elif not lo <= v <= hi:
            rep.add(f, i, "Value", f"{r['Name']}: valor {v} fuera del rango [{lo}, {hi}]")


def validate_characters(rep, text_keys):
    f = "Characters.csv"
    rows = read_csv(f, CHAR_COLS, rep)
    if rows is None:
        return
    unique(rep, f, rows)
    names = {r["Name"] for _, r in rows}
    for i, r in rows:
        for col in ("NameKey", "TaglineKey"):
            if r[col] not in text_keys:
                rep.add(f, i, col, f"la clave '{r[col]}' no existe en Texts.csv")
        if r["SiblingId"] not in names or r["SiblingId"] == r["Name"]:
            rep.add(f, i, "SiblingId", f"'{r['SiblingId']}' debe ser el nombre de la otra fila")
        if r["HairStyle"] not in HAIR:
            rep.add(f, i, "HairStyle", f"'{r['HairStyle']}' no es uno de {'|'.join(HAIR)}")
        if r["Accessory"] not in ACCESSORY:
            rep.add(f, i, "Accessory", f"'{r['Accessory']}' no es uno de {'|'.join(ACCESSORY)}")
        h = number(rep, f, i, "HeightScale", r["HeightScale"])
        if h is not None and not 0.5 <= h <= 2.0:
            rep.add(f, i, "HeightScale", f"{h} fuera de [0.5, 2]")
        for col in COLOR_COLS:
            if not COLOR.match(r[col]):
                rep.add(f, i, col, f"'{r[col]}' no tiene el formato #RRGGBB")


def validate_quality(rep):
    f = "Quality.csv"
    rows = read_csv(f, QUALITY_COLS, rep)
    if rows is None:
        return
    unique(rep, f, rows)
    present = {r["Name"] for _, r in rows}
    for n in QUALITY_NAMES:
        if n not in present:
            rep.add(f, None, "Name", f"falta la fila '{n}'")
    for i, r in rows:
        if r["Name"] not in QUALITY_NAMES:
            rep.add(f, i, "Name", f"'{r['Name']}' no es uno de {'|'.join(QUALITY_NAMES)}")
        lv = number(rep, f, i, "Level", r["Level"], integer=True)
        if lv is not None and (not 0 <= lv <= 3 or (r["Name"] in QUALITY_NAMES and lv != QUALITY_NAMES.index(r["Name"]))):
            rep.add(f, i, "Level", f"{lv} debe estar en 0-3 y coincidir con la fila ({r['Name']})")
        hs = number(rep, f, i, "HardwareScaling", r["HardwareScaling"])
        if hs is not None and not 1.0 <= hs <= 4.0:
            rep.add(f, i, "HardwareScaling", f"{hs} fuera de [1, 4]")
        mh = number(rep, f, i, "MaxRenderHeight", r["MaxRenderHeight"], integer=True)
        if mh is not None and not 0 <= mh <= 4320:
            rep.add(f, i, "MaxRenderHeight", f"{mh} fuera de [0, 4320]")
        sm = number(rep, f, i, "ShadowMapSize", r["ShadowMapSize"], integer=True)
        if sm is not None and (sm < 256 or sm > 8192 or sm & (sm - 1)):
            rep.add(f, i, "ShadowMapSize", f"{sm} debe ser potencia de 2 entre 256 y 8192")
        ms = number(rep, f, i, "MsaaSamples", r["MsaaSamples"], integer=True)
        if ms is not None and ms not in (1, 2, 4, 8):
            rep.add(f, i, "MsaaSamples", f"{ms} debe ser 1, 2, 4 u 8")
        for col in ("SoftShadows", "Bloom", "Fxaa", "LightShafts"):
            if r[col] not in BOOLS:
                rep.add(f, i, col, f"'{r[col]}' debe ser true o false")


def validate_enemies(rep, text_keys):
    """Returns the set of enemy names (for the waves)."""
    f = "Enemies.csv"
    rows = read_csv(f, ENEMY_COLS, rep)
    if rows is None:
        return set()
    unique(rep, f, rows)
    for i, r in rows:
        if r["NameKey"] not in text_keys:
            rep.add(f, i, "NameKey", f"la clave '{r['NameKey']}' no existe en Texts.csv")
        if r["Behavior"] not in BEHAVIORS:
            rep.add(f, i, "Behavior", f"'{r['Behavior']}' no es uno de {'|'.join(BEHAVIORS)}")
        for col in ENEMY_COLS:
            if col in ENEMY_TEXT_COLS:
                continue
            if col in ENEMY_BOOL_COLS:
                if r[col] not in BOOLS:
                    rep.add(f, i, col, f"'{r[col]}' debe ser true o false")
                continue
            v = number(rep, f, i, col, r[col], integer=col in ENEMY_INT_COLS)
            if v is not None and v < 0:
                rep.add(f, i, col, f"{v} no puede ser negativo")
        for col in ("BodyColor", "AccentColor", "GlowColor"):
            if not COLOR.match(r[col]):
                rep.add(f, i, col, f"'{r[col]}' no tiene el formato #RRGGBB")
        for lo, hi in (("SparksMin", "SparksMax"), ("CircleTimeMin", "CircleTimeMax"), ("PreferredRangeMin", "PreferredRangeMax")):
            a, b = number(rep, f, i, lo, r[lo]), number(rep, f, i, hi, r[hi])
            if a is not None and b is not None and a > b:
                rep.add(f, i, lo, f"{lo} ({a}) es mayor que {hi} ({b})")
        mh = number(rep, f, i, "MaxHealth", r["MaxHealth"])
        if mh is not None and mh <= 0:
            rep.add(f, i, "MaxHealth", "debe ser mayor que 0")
    return {r["Name"] for _, r in rows}


def validate_waves(rep, enemies):
    f = "Waves.csv"
    rows = read_csv(f, WAVE_COLS, rep)
    if rows is None:
        return
    unique(rep, f, rows)
    for i, r in rows:
        if r["Kind"] not in enemies:
            rep.add(f, i, "Kind", f"'{r['Kind']}' no es un enemigo de Enemies.csv")
        w = number(rep, f, i, "Wave", r["Wave"], integer=True)
        if w is not None and w < 1:
            rep.add(f, i, "Wave", f"{w} debe ser 1 o mayor")
        c = number(rep, f, i, "Count", r["Count"], integer=True)
        if c is not None and c < 1:
            rep.add(f, i, "Count", f"{c} debe ser 1 o mayor")


def validate_arena(rep):
    """Data/Arena.json: valid JSON with blocks (id, X, Y, halfX, halfY, height) and spawn points (id, X, Y)."""
    f = "Arena.json"
    path = os.path.join(DATA_DIR, f)
    if not os.path.isfile(path):
        rep.add(f, None, None, f"no existe ({path})")
        return
    try:
        with open(path, encoding="utf-8-sig") as fh:
            data = json.load(fh)
    except ValueError as e:
        rep.add(f, None, None, f"no es JSON valido: {e}")
        return
    if not isinstance(data, dict):
        rep.add(f, None, None, "la raiz debe ser un objeto")
        return

    def is_num(v):
        return isinstance(v, (int, float)) and not isinstance(v, bool)

    for key, fields in (("blocks", ("X", "Y", "halfX", "halfY", "height")), ("spawnPoints", ("X", "Y"))):
        items = data.get(key)
        if not isinstance(items, list) or not items:
            rep.add(f, None, key, "debe ser una lista no vacia")
            continue
        ids = set()
        for n, it in enumerate(items):
            if not isinstance(it, dict) or not isinstance(it.get("id"), str) or it["id"] in ids:
                rep.add(f, None, key, f"elemento {n}: falta 'id' de texto o esta repetido")
                continue
            ids.add(it["id"])
            for fld in fields:
                if not is_num(it.get(fld)):
                    rep.add(f, None, key, f"{it['id']}: '{fld}' debe ser un numero")
            for fld in ("halfX", "halfY", "height"):
                if fld in it and is_num(it[fld]) and it[fld] <= 0:
                    rep.add(f, None, key, f"{it['id']}: '{fld}' debe ser positivo")
    if not is_num(data.get("halfSize")) or data.get("halfSize", 0) <= 0:
        rep.add(f, None, "halfSize", "debe ser un numero positivo")
    ps = data.get("playerStart")
    if not isinstance(ps, dict) or not is_num(ps.get("X")) or not is_num(ps.get("Y")):
        rep.add(f, None, "playerStart", "debe tener X e Y numericos")


def validate_all():
    """Returns (errors, world tables)."""
    rep = Report()
    keys = validate_texts(rep)
    validate_balance(rep)
    validate_characters(rep, keys)
    validate_quality(rep)
    enemies = validate_enemies(rep, keys)
    validate_waves(rep, enemies)
    validate_arena(rep)
    tables = world_data.validate(rep, (read_csv, number, unique, DATA_DIR), keys, enemies)
    return rep.errors, tables


def log_error(msg):
    try:
        import unreal
        unreal.log_error(msg)
    except ImportError:
        print("ERROR " + msg)


def log(msg):
    try:
        import unreal
        unreal.log(msg)
    except ImportError:
        print(msg)


def import_data_table(unreal, asset_name, csv_name, struct_path, text=None):
    """text: the CSV to import when it is generated; otherwise the file Data/csv_name."""
    path = f"{DEST}/{asset_name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        table = unreal.EditorAssetLibrary.load_asset(path)
    else:
        factory = unreal.DataTableFactory()
        factory.set_editor_property("struct", unreal.load_object(None, struct_path))
        table = unreal.AssetToolsHelpers.get_asset_tools().create_asset(asset_name, DEST, unreal.DataTable, factory)
    if table is None:
        raise RuntimeError(f"No se pudo crear {path}.")
    if text is None:
        with open(os.path.join(DATA_DIR, csv_name), encoding="utf-8-sig", newline="") as f:
            text = f.read()
    if not unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(table, text):
        raise RuntimeError(f"{csv_name} -> {asset_name}: el motor rechazo el CSV (ver LogDataTable en el log).")
    unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    log(f"Importado {path} ({len(unreal.DataTableFunctionLibrary.get_data_table_row_names(table))} filas)")


def import_string_table(unreal):
    path = f"{DEST}/ST_Texts"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        table = unreal.EditorAssetLibrary.load_asset(path)
    else:
        table = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "ST_Texts", DEST, unreal.StringTable, unreal.StringTableFactory())
    if table is None:
        raise RuntimeError(f"No se pudo crear {path}.")
    table_id = unreal.StringTableLibrary.get_table_id(table)
    if not unreal.StringTableLibrary.import_table_from_csv_file(table_id, os.path.join(DATA_DIR, "Texts.csv")):
        raise RuntimeError("No se pudo importar Texts.csv en la String Table ST_Texts.")
    unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    n = len(unreal.StringTableLibrary.get_keys_from_string_table(table_id))
    log(f"Importado {path} ({n} claves)")


def main():
    errors, world_tables = validate_all()
    if errors:
        for e in errors:
            log_error("Datos invalidos: " + e)
        raise RuntimeError(f"La validacion de Data/ fallo con {len(errors)} errores; no se importo nada.")
    log(f"Validacion correcta de {DATA_DIR}")
    import unreal
    unreal.EditorAssetLibrary.make_directory(DEST)
    import_data_table(unreal, "DT_Balance", "Balance.csv", "/Script/CenizaYLuz.CenizaBalanceRow")
    import_data_table(unreal, "DT_Characters", "Characters.csv", "/Script/CenizaYLuz.CenizaCharacterRow")
    import_data_table(unreal, "DT_Quality", "Quality.csv", "/Script/CenizaYLuz.CenizaQualityRow")
    import_data_table(unreal, "DT_Enemies", "Enemies.csv", "/Script/CenizaYLuz.CenizaEnemyRow")
    import_data_table(unreal, "DT_Waves", "Waves.csv", "/Script/CenizaYLuz.CenizaWaveRow")
    for asset_name, source, text, struct_path in world_tables:
        import_data_table(unreal, asset_name, source, struct_path, text)
    import_string_table(unreal)
    log("Datos importados.")


main()
