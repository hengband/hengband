"""地形定義の意味検査。"""

from pathlib import Path

from jsonschema import ValidationError

from json_validation.companions import require_integer
from json_validation.cpp_source import INT_MAX, load_cpp_map_keys
from json_validation.items import require_reader_dice


def extract_terrain_tags(data: dict) -> frozenset[str]:
    return frozenset(terrain["key"] for terrain in data["terrains"])


def validate_terrain_semantics(data: dict, schema_path: Path) -> None:
    """地形の整数・表示・参照・状態数を確認する。重複定義はCIで拒否する。"""
    repository_root = schema_path.resolve().parent.parent
    flags = load_cpp_map_keys(repository_root / "src/definitions-reader/terrain-tokens-table.cpp", "terrain_flags")
    colors = load_cpp_map_keys(repository_root / "src/term/gameterm.cpp", "color_list")
    ids = set()
    tags = set()
    for terrain_index, terrain in enumerate(data["terrains"]):
        path = ["terrains", terrain_index]
        require_integer(terrain["id"], path + ["id"])
        if terrain["id"] in ids:
            raise ValidationError("terrain IDs must be unique; duplicate IDs overwrite definitions", path=path + ["id"])
        ids.add(terrain["id"])
        if terrain["key"] in tags:
            raise ValidationError("terrain tags must be unique; references would be ambiguous", path=path + ["key"])
        tags.add(terrain["key"])
        if terrain["symbol"]["color"] not in colors:
            raise ValidationError("unknown terrain color token", path=path + ["symbol", "color"])
        for flag_index, flag in enumerate(terrain["flags"]):
            if flag and flag not in flags:
                raise ValidationError("unknown terrain flag token", path=path + ["flags", flag_index])
        if terrain.get("map_priority") is not None:
            require_integer(terrain["map_priority"], path + ["map_priority"])
        for field in ("trap", "door", "tunnel"):
            if terrain.get(field) is not None:
                require_integer(terrain[field]["power"], path + [field, "power"])
        conversion = terrain.get("convert")
        if conversion is not None and "stream_index" in conversion:
            require_integer(conversion["stream_index"], path + ["convert", "stream_index"])
        generation = terrain.get("generation")
        if generation is None:
            continue
        probability_sum = 0
        for change_index, change in enumerate(generation["changes"]):
            probability_path = path + ["generation", "changes", change_index, "probability"]
            require_integer(change["probability"], probability_path)
            probability_sum += change["probability"]
            if probability_sum > 100:
                raise ValidationError("generation probability sum must not exceed 100", path=probability_path)

    # 候補文書内の全タグを集めてから参照を確認し、前方参照を許可する。
    def require_tag(tag, reference_path):
        if tag not in tags:
            raise ValidationError("undefined terrain tag", path=reference_path)

    for terrain_index, terrain in enumerate(data["terrains"]):
        path = ["terrains", terrain_index]
        mimic = terrain.get("mimic")
        if mimic:
            require_tag(mimic, path + ["mimic"])
        for change_index, change in enumerate((terrain.get("generation") or {}).get("changes", [])):
            require_tag(change["terrain"], path + ["generation", "changes", change_index, "terrain"])
        state_count = 0
        # nlohmann::jsonのobjectと同じキー順で、9番目の状態を診断する。
        for action, value in sorted((terrain.get("interactions") or {}).items()):
            action_path = path + ["interactions", action]
            if action == "DROP_GOLD":
                # schemaは正のNdMを保証する。書式とintの範囲はアイテムのダイスと同じ規則で確かめる。
                require_reader_dice(value, action_path, 1, INT_MAX)
                continue
            if action == "DESTROYED":
                require_tag(value, action_path)
                continue
            if state_count >= 8:
                raise ValidationError("terrain interactions must not exceed eight states", path=action_path)
            if action not in flags:
                raise ValidationError("unknown terrain action token", path=action_path)
            require_tag(value, action_path)
            state_count += 1
