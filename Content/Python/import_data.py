"""Validates Data/*.csv and imports them as DataTables and a String Table.

Run by ./Scripts/import.ps1 -DataOnly (inside the editor). The validation is plain Python and runs first;
nothing is created if any check fails. The data folder can be replaced with the CENIZA_DATA_DIR
environment variable (used to test the validation with broken files).

Creates in /Game/Data: DT_Balance, DT_Characters, DT_Quality (row structs in CenizaDataRows.h) and ST_Texts.
"""
import csv
import io
import os
import re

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


def validate_all():
    rep = Report()
    keys = validate_texts(rep)
    validate_balance(rep)
    validate_characters(rep, keys)
    validate_quality(rep)
    return rep.errors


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


def import_data_table(unreal, asset_name, csv_name, struct_path):
    path = f"{DEST}/{asset_name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        table = unreal.EditorAssetLibrary.load_asset(path)
    else:
        factory = unreal.DataTableFactory()
        factory.set_editor_property("struct", unreal.load_object(None, struct_path))
        table = unreal.AssetToolsHelpers.get_asset_tools().create_asset(asset_name, DEST, unreal.DataTable, factory)
    if table is None:
        raise RuntimeError(f"No se pudo crear {path}.")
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
    errors = validate_all()
    if errors:
        for e in errors:
            log_error("Datos invalidos: " + e)
        raise RuntimeError(f"La validacion de Data/*.csv fallo con {len(errors)} errores; no se importo nada.")
    log(f"Validacion correcta de {DATA_DIR}")
    import unreal
    unreal.EditorAssetLibrary.make_directory(DEST)
    import_data_table(unreal, "DT_Balance", "Balance.csv", "/Script/CenizaYLuz.CenizaBalanceRow")
    import_data_table(unreal, "DT_Characters", "Characters.csv", "/Script/CenizaYLuz.CenizaCharacterRow")
    import_data_table(unreal, "DT_Quality", "Quality.csv", "/Script/CenizaYLuz.CenizaQualityRow")
    import_string_table(unreal)
    log("Datos importados.")


main()
