"""町の共通凡例、町の一覧、町地図の意味検査。"""

import re
from pathlib import Path

from jsonschema import ValidationError
from referencing import Registry

from json_validation import map_symbols
from json_validation import companions
from json_validation.companions import require_integer
from json_validation.cpp_source import (INT16_MAX, INT16_MIN, INT_MAX, INT_MIN, REPOSITORY_ROOT, load_cpp_constant,
                                        load_magic_realm_count)
from json_validation.items import (extract_baseitem_attributes, extract_ego_attributes, validate_legend_ego,
                                   validate_legend_object_trap)
from json_validation.loading import load_jsonc
from json_validation.wilderness import validate_wilderness_semantics


# エゴのIDは定義とセーブで1バイトに収まる範囲とする。
MAX_EGO_ID = load_cpp_constant(REPOSITORY_ROOT / "src/object-enchant/object-ego.h", "MAX_EGO_ID")
# 町の地図はフロアの大きさの上限の中に読み込む。
MAX_HGT = load_cpp_constant(REPOSITORY_ROOT / "src/floor/floor-base-definitions.h", "MAX_HGT")
MAX_WID = load_cpp_constant(REPOSITORY_ROOT / "src/floor/floor-base-definitions.h", "MAX_WID")


# TownMapReader の C・M・R の欄の数の上限（PLAYER_CLASS_TYPE_MAX・MAX_MAGIC・MAX_RACES）。
BUILDING_MEMBERSHIP_FIELD_MAXIMUMS = {
    "C": load_cpp_constant(REPOSITORY_ROOT / "src/player-info/class-types.h", "PLAYER_CLASS_TYPE_MAX",
                           {"PlayerClassType": REPOSITORY_ROOT / "src/player-info/class-types.h"}),
    "M": load_magic_realm_count(REPOSITORY_ROOT),
    "R": load_cpp_constant(REPOSITORY_ROOT / "src/player-info/race-types.h", "MAX_RACES",
                           {"PlayerRaceType": REPOSITORY_ROOT / "src/player-info/race-types.h"}),
}


def validate_town_preferences_semantics(data: dict, schema_path: Path) -> None:
    """Check town legend values against the terrain definitions and reader types."""
    repository_root = schema_path.resolve().parent.parent
    terrain_data = load_jsonc(repository_root / "lib/edit/TerrainDefinitions.jsonc")
    valid_terrain_tags = {terrain["key"] for terrain in terrain_data["terrains"]}

    baseitems = extract_baseitem_attributes(load_jsonc(repository_root / "lib/edit/BaseitemDefinitions.jsonc"))
    egos = extract_ego_attributes(load_jsonc(repository_root / "lib/edit/EgoDefinitions.jsonc"))
    if type(data["version"]) is not int:
        raise ValidationError("expected an integer JSON value", path=["version"])
    for symbol, cell in data["legend"].items():
        # propertyNames の $ は末尾の改行の前にも一致するため、TownPreferencesReaderと同じく1文字ちょうどを確かめる。
        # TownPreferencesReader は TownMapReader の地物の記号と同じ規則（空白を含む固定マップの記号から : / \ を除く）を使う。
        if not map_symbols.is_town_map_symbol(symbol):
            raise ValidationError("legend symbol must be exactly one printable ASCII character other than ':', '/' and '\\'",
                                  path=["legend", symbol])
        validate_legend_ego(cell, baseitems, egos, ["legend", symbol])
        validate_legend_object_trap(cell, ["legend", symbol])
        terrain_tag = cell["terrain"]
        if terrain_tag != "*" and terrain_tag not in valid_terrain_tags:
            raise ValidationError("unknown terrain tag", path=["legend", symbol, "terrain"])
        if "special" in cell and type(cell["special"]) is not int:
            raise ValidationError("expected an integer JSON value", path=["legend", symbol, "special"])


# 荒野の地図に置かない旧海底都市（TownId::RLYEH）の番号。町の定義の一覧には書いてよい。
# C++ の SECRET_TOWN（町の番号5）とは別の町なので、値を揃えない。
RLYEH_TOWN_NUMBER = 6


def validate_town_definition_list_semantics(data: dict, schema_path: Path, data_path: Path | None = None,
                                            registry: Registry | None = None) -> None:
    """Check town map references against the distributed map files and the wilderness towns."""
    if type(data["version"]) is not int:
        raise ValidationError("expected an integer JSON value", path=["version"])

    if data_path is not None:
        # TownDefinitionListReaderは今いる町が一覧に無いと読み込みを失敗させるため、荒野の町はすべて一覧に要る。
        # 一覧のキーは、荒野の町か旧海底都市に限る（ほかのキーは使われない）。
        wilderness = companions.load_validated_companion(schema_path, data_path, registry, "WildernessDefinition", "wilderness",
                                              lambda companion: validate_wilderness_semantics(companion, schema_path))
        town_ids = {town["id"] for town in wilderness["towns"]}
        listed = {int(town) for town in data["towns"]}
        missing = sorted(town_ids - listed)
        if missing:
            raise ValidationError(f"wilderness towns {missing} must have a town map", path=["towns"])
        for town in data["towns"]:
            if int(town) not in town_ids | {RLYEH_TOWN_NUMBER}:
                raise ValidationError("town must be a wilderness town or the obsoleted R'lyeh town", path=["towns", town])

    edit_dir = schema_path.resolve().parent.parent / "lib/edit"
    for town, entry in data["towns"].items():
        maps = entry.items() if isinstance(entry, dict) else ((None, entry),)
        for mode, map_file in maps:
            if not (edit_dir / map_file).is_file():
                path = ["towns", town] + ([mode] if mode else [])
                raise ValidationError("town map file does not exist", path=path)


def validate_town_map_semantics(data: dict, schema_path: Path) -> None:
    """Check town map dimensions and starting coordinates used by the map reader."""
    if type(data["version"]) is not int:
        raise ValidationError("expected an integer JSON value", path=["version"])
    if data["version"] != 3:
        raise ValidationError("expected version 3", path=["version"])

    repository_root = schema_path.resolve().parent.parent
    terrain_data = load_jsonc(repository_root / "lib/edit/TerrainDefinitions.jsonc")
    valid_terrain_tags = {terrain["key"] for terrain in terrain_data["terrains"]}
    baseitems = extract_baseitem_attributes(load_jsonc(repository_root / "lib/edit/BaseitemDefinitions.jsonc"))
    egos = extract_ego_attributes(load_jsonc(repository_root / "lib/edit/EgoDefinitions.jsonc"))
    for rule_index, rule in enumerate(data["featureRules"]):
        # TownMapReader は固定マップの記号のうち、旧形式の区切りの文字（: / \）を拒否する。
        symbol = rule["symbol"]
        if not map_symbols.is_town_map_symbol(symbol):
            raise ValidationError("feature symbol must be exactly one printable ASCII character other than ':', '/' and '\\'",
                                  path=["featureRules", rule_index, "symbol"])
        definition = rule["definition"]
        path = ["featureRules", rule_index, "definition"]
        validate_legend_ego(definition, baseitems, egos, path)
        validate_legend_object_trap(definition, path)
        for field in ("monster", "object", "ego", "artifact", "special"):
            if field not in definition:
                continue
            value = definition[field]
            if isinstance(value, dict):
                for key in ("oodLevel", "id", "cloneOf"):
                    if key in value:
                        require_integer(value[key], path + [field, key])
            else:
                require_integer(value, path + [field])
                if field == "ego" and not 1 <= value <= MAX_EGO_ID:
                    raise ValidationError(f"ego ID outside 1..{MAX_EGO_ID}", path=path + [field])
        for field in ("terrain", "trap"):
            value = definition.get(field, "NONE")
            if not isinstance(value, str):
                continue
            # 地形のタグの文字の規則（TownMapReader の地形の指定）で、地図の記号の規則ではないため is_fixed_map_symbol() を使わない。
            if not value or any(not " " <= c <= "~" or c in ":/\\" for c in value):
                raise ValidationError("feature field must contain printable ASCII characters without delimiters", path=path + [field])
            if field == "trap" and value == "*":
                raise ValidationError("random trap requires a structured random specification", path=path + [field])
            if value != "*" and value not in valid_terrain_tags:
                raise ValidationError("unknown terrain tag", path=path + [field])

    for rule_index, rule in enumerate(data["buildingRules"]):
        if type(rule["index"]) is not int:
            raise ValidationError("expected an integer JSON value", path=["buildingRules", rule_index, "index"])
        fields = rule["fields"]
        for field_index, value in enumerate(fields):
            if ":" in value or "/" in value or "\\" in value or "\r" in value or "\n" in value:
                raise ValidationError("building fields must not contain legacy delimiters or line breaks", path=["buildingRules", rule_index, "fields", field_index])
        if rule["command"] == "N" and len(fields) != 3:
            raise ValidationError("building name command requires three fields", path=["buildingRules", rule_index, "fields"])
        if rule["command"] == "A":
            if len(fields) != 7 or any(re.fullmatch(r"-?[0-9]+", fields[index]) is None for index in (0, 2, 3, 5, 6)):
                raise ValidationError("building action command requires seven valid fields", path=["buildingRules", rule_index, "fields"])
            for field_index in (0, 2, 3, 5, 6):
                minimum, maximum = (INT16_MIN, INT16_MAX) if field_index in (5, 6) else (INT_MIN, INT_MAX)
                if not minimum <= int(fields[field_index]) <= maximum:
                    raise ValidationError("building field exceeds the reader's integer range", path=["buildingRules", rule_index, "fields", field_index])
            # C++ は town-map-reader.cpp で is_integer_in_range(..., 0, 7) と直接書き、名前の付いた定数が無いため手で揃える。
            if not 0 <= int(fields[0]) < 8:
                raise ValidationError("building action index is outside the reader's range", path=["buildingRules", rule_index, "fields", 0])
        if rule["command"] in ("C", "M", "R") and not fields:
            raise ValidationError("building membership command requires at least one field", path=["buildingRules", rule_index, "fields"])
        if rule["command"] in ("C", "M", "R") and any(re.fullmatch(r"-?[0-9]+", value) is None for value in fields):
            raise ValidationError("building membership fields must be integers", path=["buildingRules", rule_index, "fields"])
        if rule["command"] in ("C", "M", "R"):
            max_fields = BUILDING_MEMBERSHIP_FIELD_MAXIMUMS[rule["command"]]
            if len(fields) > max_fields:
                raise ValidationError("too many fields for building membership command", path=["buildingRules", rule_index, "fields"])
            for field_index, value in enumerate(fields):
                if not INT16_MIN <= int(value) <= INT16_MAX:
                    raise ValidationError("building field exceeds the reader's integer range", path=["buildingRules", rule_index, "fields", field_index])

    map_dimensions = []
    require_conditions = len(data["mapVariants"]) > 1
    for map_index, variant in enumerate(data["mapVariants"]):
        if require_conditions and "when" not in variant:
            raise ValidationError("every map variant requires when when multiple variants are defined", path=["mapVariants", map_index])
        rows = variant["rows"]
        if len(rows) > MAX_HGT:
            raise ValidationError("map height exceeds the reader's maximum", path=["mapVariants", map_index, "rows"])
        width = len(rows[0])
        if width > MAX_WID:
            raise ValidationError("map width exceeds the reader's maximum", path=["mapVariants", map_index, "rows", 0])
        for row_index, row in enumerate(rows):
            # pattern の $ は末尾の改行の前にも一致するため、TownMapReaderと同じく行全体を確かめる。
            # 末尾の改行で幅が食い違ったときに原因を指すよう、幅より先に確かめる。
            if not all(map_symbols.is_fixed_map_symbol(character) for character in row):
                raise ValidationError("map rows must contain printable ASCII characters", path=["mapVariants", map_index, "rows", row_index])
            if len(row) != width:
                raise ValidationError("map rows must have equal widths", path=["mapVariants", map_index, "rows", row_index])
        map_dimensions.append((len(rows), width))

    for start_index, position in enumerate(data["startingPositions"]):
        for field in ("y", "x"):
            if type(position[field]) is not int:
                raise ValidationError("expected an integer JSON value", path=["startingPositions", start_index, field])
        if map_dimensions and not all(position["y"] < height and position["x"] < width for height, width in map_dimensions):
            raise ValidationError("starting position must be within every map variant", path=["startingPositions", start_index])
