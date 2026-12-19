"""クエスト本文と共通凡例の意味検査。"""

from pathlib import Path

from jsonschema import ValidationError
from pyjson5 import Json5Exception
from referencing import Registry

from json_validation import map_symbols
from json_validation.companions import load_companion_ids, require_integer
from json_validation.dungeons import extract_dungeon_ids
from json_validation.items import (extract_artifact_ids, extract_baseitem_attributes, extract_ego_attributes,
                                   validate_legend_ego, validate_legend_object_trap)
from json_validation.loading import load_jsonc
from json_validation.monsters import extract_monster_ids
from json_validation.terrains import extract_terrain_tags


def validate_quest_semantics(data: dict) -> None:
    """Reject integral floats such as 5.0 and legend symbols which QuestReader rejects."""
    # Quest・QuestPreferences の schema に number 型の項目は無く、数値はすべて整数として読む。
    def walk(value, path):
        if isinstance(value, float):
            raise ValidationError("expected an integer JSON value", path=path)
        if isinstance(value, dict):
            for key, child in value.items():
                walk(child, path + [key])
        elif isinstance(value, list):
            for index, child in enumerate(value):
                walk(child, path + [index])

    walk(data, [])
    for symbol in data.get("legend", {}):
        # propertyNames の maxLength は文字数で数えるため、QuestReaderと同じく印字可能なASCIIの1文字ちょうどを確かめる。
        if not map_symbols.is_fixed_map_symbol(symbol):
            raise ValidationError("legend symbol must be exactly one printable ASCII character", path=["legend", symbol])


def select_quest_maps(data: dict) -> list[tuple[list, list[str]]]:
    """QuestReaderが使う地図を、診断用の位置と組で返す。map があれば mapVariants は読まない。"""
    if "map" in data:
        return [(["map"], data["map"])]
    return [(["mapVariants", index], rows) for index, rows in enumerate(data.get("mapVariants", []))]


def select_quest_starts(data: dict) -> list[tuple[list, dict]]:
    """QuestReaderが使う開始位置を、診断用の位置と組で返す。start があれば startVariants は読まない。"""
    if "start" in data:
        return [(["start"], data["start"])]
    return [(["startVariants", index], start) for index, start in enumerate(data.get("startVariants", []))]


def validate_quest_layout_semantics(data: dict) -> None:
    """QuestReaderと同じく、地図の行と開始位置を検証する。"""
    maps = select_quest_maps(data)
    for map_path, rows in maps:
        # 行数と行の長さの上限は schema が持つ。行の長さは文字数で数えるため、印字可能なASCIIに限ってバイト数と揃える。
        for row_index, row in enumerate(rows):
            for column, character in enumerate(row):
                if not map_symbols.is_fixed_map_symbol(character):
                    raise ValidationError("map rows must contain printable ASCII characters", path=map_path + [row_index, column])
            # 生成側は最終行の長さからフロア幅を決めるため、QuestReaderは行幅が揃わない地図を拒否する。
            if len(row) != len(rows[0]):
                raise ValidationError("map rows must have the same width", path=map_path + [row_index])
    for start_path, start in select_quest_starts(data):
        # 開始位置は条件に関係なく、すべての地図の候補の中に収まる必要がある。
        if not maps or not all(start["y"] < len(rows) and start["x"] < len(rows[0]) for _, rows in maps):
            raise ValidationError("start position must be within every map variant", path=start_path)


def quest_companion_anchor(data_path: Path) -> Path:
    """付随定義を探す基準のパスを返す（find_companion_path はこのパスと同じディレクトリを探す）。"""
    # クエストは lib/edit/quests/ に置かれるため、付随定義は親の lib/edit の候補を優先し、なければ同梱定義を使う。
    return data_path.parent if data_path.parent.name == "quests" else data_path


def load_quest_references(schema_path: Path, data_path: Path, registry: Registry) -> dict:
    """QuestListが照合する定義のIDと生成属性を返す。"""
    anchor = quest_companion_anchor(data_path)
    return {
        "monster": load_companion_ids(schema_path, anchor, registry, "MonraceDefinitions", "monster", extract_monster_ids),
        "object": load_companion_ids(schema_path, anchor, registry, "BaseitemDefinitions", "baseitem", extract_baseitem_attributes),
        "ego": load_companion_ids(schema_path, anchor, registry, "EgoDefinitions", "ego", extract_ego_attributes),
        "artifact": load_companion_ids(schema_path, anchor, registry, "ArtifactDefinitions", "artifact", extract_artifact_ids),
        "dungeon": load_companion_ids(schema_path, anchor, registry, "DungeonDefinitions", "dungeon", extract_dungeon_ids),
        "terrain": load_companion_ids(schema_path, anchor, registry, "TerrainDefinitions", "terrain", extract_terrain_tags),
    }


def extract_quest_preference_symbols(data: dict) -> frozenset[str]:
    validate_quest_semantics(data)
    return frozenset(data["legend"])


def find_undefined_map_symbol(maps: list[tuple[list, list[str]]], *legends) -> tuple[list, str] | None:
    """どの凡例にも無い最初の記号を、診断用の位置と組で返す。"""
    for map_path, rows in maps:
        for row_index, row in enumerate(rows):
            for column, symbol in enumerate(row):
                if not any(symbol in legend for legend in legends):
                    return map_path + [row_index, column], symbol
    return None


def validate_quest_map_symbols(data: dict, schema_path: Path, data_path: Path, registry: Registry) -> None:
    """QuestListと同じく、地図の記号がクエストの凡例か共通凡例にあることを確かめる。"""
    # 生成時はどちらにも無い記号の凡例を上書きしないため、前に生成した町やクエストの凡例がそのまま使われる。
    base_symbols = load_companion_ids(schema_path, quest_companion_anchor(data_path), registry,
                                      "QuestPreferences", "quest preference",
                                      extract_quest_preference_symbols)
    undefined = find_undefined_map_symbol(select_quest_maps(data), data.get("legend", {}), base_symbols)
    if undefined is not None:
        raise ValidationError("map symbol is defined neither in the quest legend nor in the shared legend", path=undefined[0])


def validate_quest_preference_map_symbols(data: dict, data_path: Path) -> None:
    """共通凡例から記号を消しても、それを使うクエストの地図が CI で分かるようにする。"""
    # 共通凡例を使うのは同じ lib/edit の quests/ のクエストだけなので、隣に quests/ が無ければ照合しない。
    quests_dir = data_path.parent / "quests"
    if not quests_dir.is_dir():
        return
    for quest_path in sorted(quests_dir.glob("*.jsonc")):
        quest = load_sibling_quest(quest_path)
        # 読めない・形の壊れたクエストは、そのファイル自身の検証で拒否される。
        if not isinstance(quest, dict) or not isinstance(quest.get("legend", {}), dict):
            continue
        if not isinstance(quest.get("map", []), list) or not isinstance(quest.get("mapVariants", []), list):
            continue
        maps = [(path, rows) for path, rows in select_quest_maps(quest)
                if isinstance(rows, list) and all(isinstance(row, str) for row in rows)]
        undefined = find_undefined_map_symbol(maps, quest.get("legend", {}), data["legend"])
        if undefined is not None:
            raise ValidationError(f"map symbol {undefined[1]!r} at {undefined[0]} in {quest_path.name} "
                                  "is defined neither in its legend nor in the shared legend", path=["legend"])


def load_sibling_quest(quest_path: Path):
    """隣のクエストを読む。読めないファイルは None を返し、そのファイル自身の検証で拒否させる。"""
    try:
        return load_jsonc(quest_path)
    except (OSError, ValueError, Json5Exception):
        return None


def load_quest_ids(quests_dir: Path) -> frozenset[int]:
    """QuestListと同じく、クエストのディレクトリにある全 .jsonc のIDを集める。"""
    ids = set()
    for quest_path in sorted(quests_dir.glob("*.jsonc")):
        quest = load_sibling_quest(quest_path)
        # 読めない・形の壊れたクエストは、そのファイル自身の検証で拒否される。
        if isinstance(quest, dict) and type(quest.get("id")) is int:
            ids.add(quest["id"])
    return frozenset(ids)


def validate_quest_legend_references(legend: dict, references: dict[str, frozenset]) -> None:
    """QuestListと同じく、凡例の地形と固定の参照を照合する。"""
    # ランダム生成の深さ補正と受託時の報酬指定は固定IDではない。ランダムなアーティファクトの id は固定の参照として使われる。
    # special は配置後の地形で意味が決まるため、起動時の照合に任せる。
    for symbol, cell in legend.items():
        path = ["legend", symbol]
        validate_legend_ego(cell, references["object"], references["ego"], path)
        if cell.get("terrain", "*") != "*" and cell["terrain"] not in references["terrain"]:
            raise ValidationError("unknown terrain tag", path=path + ["terrain"])
        if isinstance(cell.get("trap"), str) and cell["trap"] not in references["terrain"]:
            raise ValidationError("unknown terrain tag", path=path + ["trap"])
        validate_legend_object_trap(cell, path)
        # 整数で書いた固定IDと、オブジェクトの中のIDを (位置, 種類, 値, 理由) で並べる。
        fixed_references = []
        for field, kind, nested, reason in (("monster", "monster", "cloneOf", "unknown monster ID"),
                                            ("object", "object", None, "unknown or invalid baseitem ID"),
                                            ("artifact", "artifact", "id", "unknown artifact ID")):
            value = cell.get(field)
            if type(value) is int:
                fixed_references.append((path + [field], kind, value, reason))
            elif isinstance(value, dict) and nested is not None and nested in value:
                fixed_references.append((path + [field, nested], kind, value[nested], reason))
        for reference_path, kind, value, reason in fixed_references:
            if value not in references[kind]:
                raise ValidationError(reason, path=reference_path)


def validate_quest_references(data: dict, schema_path: Path, data_path: Path, registry: Registry) -> None:
    """QuestListと同じく、対象モンスター・ダンジョン・報酬・退出元のクエスト・凡例の参照を照合する。"""
    references = load_quest_references(schema_path, data_path, registry)
    definition = data["definition"]
    # 対象モンスターは省略時も 0 として照合される。0 以外の dungeon だけを照合する（0 は指定なし）。
    if definition.get("monster", 0) not in references["monster"]:
        raise ValidationError("unknown monster ID", path=["definition", "monster"])
    if definition.get("dungeon", 0) != 0 and definition["dungeon"] not in references["dungeon"]:
        raise ValidationError("unknown dungeon ID", path=["definition", "dungeon"])
    reward = definition.get("reward", {})
    if "artifact" in reward and reward["artifact"] not in references["artifact"]:
        raise ValidationError("unknown artifact ID", path=["definition", "reward", "artifact"])
    for index, candidate in enumerate(reward.get("artifacts", [])):
        if candidate not in references["artifact"]:
            raise ValidationError("unknown artifact ID", path=["definition", "reward", "artifacts", index])
    quest_ids = None
    for start_path, start in select_quest_starts(data):
        if start.get("leavingQuest", 0) == 0:
            continue
        if quest_ids is None:
            quest_ids = load_quest_ids(data_path.parent)
        if start["leavingQuest"] not in quest_ids:
            raise ValidationError("unknown quest ID", path=start_path + ["leavingQuest"])
    validate_quest_legend_references(data.get("legend", {}), references)


def validate_quest_file_semantics(data: dict, schema_path: Path, data_path: Path, registry: Registry) -> None:
    validate_quest_semantics(data)
    validate_quest_layout_semantics(data)
    validate_quest_references(data, schema_path, data_path, registry)
    validate_quest_map_symbols(data, schema_path, data_path, registry)


def validate_quest_preferences_semantics(data: dict, schema_path: Path, data_path: Path, registry: Registry) -> None:
    validate_quest_semantics(data)
    validate_quest_legend_references(data["legend"], load_quest_references(schema_path, data_path, registry))
    validate_quest_preference_map_symbols(data, data_path)
