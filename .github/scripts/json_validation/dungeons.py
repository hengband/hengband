"""ダンジョン定義の意味検査。"""

from pathlib import Path

from jsonschema import ValidationError
from referencing import Registry

from json_validation import companions
from json_validation.companions import require_integer
from json_validation.wilderness import validate_wilderness_semantics


def extract_dungeon_ids(data: dict) -> frozenset[int]:
    for index, dungeon in enumerate(data["dungeons"]):
        require_integer(dungeon["id"], ["dungeons", index, "id"])
    return frozenset(dungeon["id"] for dungeon in data["dungeons"])


def load_dungeon_wilderness_dimensions(schema_path: Path, data_path: Path, registry: Registry) -> tuple[int, int]:
    """入口の検証には隣の候補荒野定義を優先し、なければ同梱定義を使う。"""
    wilderness = companions.load_validated_companion(schema_path, data_path, registry, "WildernessDefinition", "wilderness",
                                          lambda companion: validate_wilderness_semantics(companion, schema_path))
    return wilderness["height"], wilderness["width"]


def validate_dungeon_semantics(data: dict, schema_path: Path, data_path: Path, registry: Registry) -> None:
    """DungeonReaderの整数型・ID順序・地形の重み (百分率) の合計を検証する。"""
    dimensions = None
    if any(dungeon["id"] != 0 for dungeon in data["dungeons"]):
        dimensions = load_dungeon_wilderness_dimensions(schema_path, data_path, registry)
    previous_id = -1
    for index, dungeon in enumerate(data["dungeons"]):
        path = ["dungeons", index]
        require_integer(dungeon["id"], path + ["id"])
        if dungeon["id"] <= previous_id:
            raise ValidationError("dungeon IDs must be strictly increasing", path=path + ["id"])
        previous_id = dungeon["id"]
        fields = {"position": ("wild_y", "wild_x"),
                  "generation": ("minDepth", "maxDepth", "minPlayerLevel", "objGood", "objGreat"),
                  "monsters": ("minCount", "additionalSpawnProbability", "normalMonsterRate"),
                  "floor": ("tunnelRate",)}
        for group, names in fields.items():
            for name in names:
                require_integer(dungeon[group][name], path + [group, name])
        if dungeon["id"] != 0 and dimensions is not None:
            # ダンジョンを出ると荒野の現在地が入口になるため、DungeonReaderは荒野の端を拒否する。
            for field, extent in zip(("wild_y", "wild_x"), dimensions):
                if not 1 <= dungeon["position"][field] <= extent - 2:
                    raise ValidationError("dungeon entrance must be inside the wilderness map excluding the edges", path=path + ["position", field])
        if dungeon["generation"]["minDepth"] > dungeon["generation"]["maxDepth"]:
            raise ValidationError("minDepth must not exceed maxDepth", path=path + ["generation", "minDepth"])
        # 床・壁の地形の重みは百分率で、合計はちょうど100にする (各0～100はschemaで確認する)。
        for group in ("floor", "wall"):
            total = 0
            for tile_index, tile in enumerate(dungeon[group]["tiles"]):
                require_integer(tile["rate"], path + [group, "tiles", tile_index, "rate"])
                total += tile["rate"]
            if total != 100:
                raise ValidationError(f"tile rates are percentages and must total exactly 100 (got {total})", path=path + [group, "tiles"])
        for stream_index, stream in enumerate(dungeon["wall"]["streams"]):
            for name in ("count", "chance", "priority"):
                require_integer(stream[name], path + ["wall", "streams", stream_index, name])
        for name, value in dungeon.get("final_floor", {}).items():
            require_integer(value, path + ["final_floor", name])
