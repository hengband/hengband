"""荒野定義の意味検査。"""

from pathlib import Path

from jsonschema import ValidationError

from json_validation import map_symbols
from json_validation.cpp_source import REPOSITORY_ROOT, load_cpp_constant


# TownList::is_all_initialized() が名前を求める町（1〜VALID_TOWNS-1）。町1には別名も要る。
REQUIRED_TOWN_IDS = range(1, load_cpp_constant(REPOSITORY_ROOT / "src/system/floor/town-list.h", "VALID_TOWNS"))


def count_town_files(repository_root: Path) -> int:
    """TownList と同じく、町の定義ファイル名の先頭2文字（町の番号）の種類を数える。"""
    return len({path.name[:2] for path in (repository_root / "lib/edit/towns").glob("*.jsonc")})


def validate_wilderness_semantics(data: dict, schema_path: Path | None = None) -> None:
    """Check cross-field constraints used by WildernessReader."""
    for field in ("version", "width", "height"):
        if type(data[field]) is not int:
            raise ValidationError("expected an integer JSON value", path=[field])

    town_ids = set()
    town_file_count = count_town_files(schema_path.resolve().parent.parent) if schema_path is not None else None
    for index, town in enumerate(data["towns"]):
        if type(town["id"]) is not int:
            raise ValidationError("expected an integer JSON value", path=["towns", index, "id"])
        if town["id"] in town_ids:
            raise ValidationError("town IDs must be unique", path=["towns", index, "id"])
        town_ids.add(town["id"])
        # 初期化は町の定義ファイルより後の番号の町を拒否して終了する。
        if town_file_count is not None and town["id"] > town_file_count:
            raise ValidationError("town ID must have a town definition file", path=["towns", index, "id"])
    for town_id in REQUIRED_TOWN_IDS:
        if town_id not in town_ids:
            raise ValidationError(f"town {town_id} must be defined", path=["towns"])
    if not any(town["id"] == 1 and "alias" in town for town in data["towns"]):
        raise ValidationError("town 1 must have an alias", path=["towns"])

    width = data["width"]
    height = data["height"]
    for map_name, wilderness_map in data["maps"].items():
        map_path = ["maps", map_name]
        symbols = set()
        for index, letter in enumerate(wilderness_map["letters"]):
            for field in ("terrain", "town", "road"):
                if field in letter and type(letter[field]) is not int:
                    raise ValidationError("expected an integer JSON value", path=map_path + ["letters", index, field])
            if "level" in letter:
                levels = letter["level"].values() if isinstance(letter["level"], dict) else (letter["level"],)
                if any(type(level) is not int for level in levels):
                    raise ValidationError("expected an integer JSON value", path=map_path + ["letters", index, "level"])
            if letter.get("town", 0) != 0 and letter["town"] not in town_ids:
                raise ValidationError("letter references an undefined town ID", path=map_path + ["letters", index, "town"])
            symbol = letter["symbol"]
            if not all(map_symbols.is_fixed_map_symbol(c) for c in symbol):
                raise ValidationError("symbol must be printable ASCII", path=map_path + ["letters", index, "symbol"])
            if symbol in symbols:
                raise ValidationError("symbols must be unique within a map", path=map_path + ["letters", index, "symbol"])
            symbols.add(symbol)

        layout = wilderness_map["layout"]
        if len(layout) > height:
            raise ValidationError("row count must not exceed height", path=map_path + ["layout"])
        if map_name == "normal" and len(layout) != height:
            raise ValidationError("normal row count must equal height", path=map_path + ["layout"])
        letters_by_symbol = {letter["symbol"]: letter for letter in wilderness_map["letters"]}
        for row_index, row in enumerate(layout):
            if len(row) > width or (map_name == "normal" and len(row) != width):
                raise ValidationError("normal row width must equal width" if map_name == "normal" else "row width must not exceed width", path=map_path + ["layout", row_index])
            for column, symbol in enumerate(row):
                if symbol not in symbols:
                    raise ValidationError("layout contains an undefined symbol", path=map_path + ["layout", row_index, column])
                # 外周が通れると、荒野の端の区画に入ったときに範囲外を引いて落ちるため、WildernessReaderは
                # 外周を外周の地形（terrain 0）で町も道も無いマスに限る。レイアウトに無いマスは外周の地形になる。
                if row_index in (0, height - 1) or column in (0, width - 1):
                    letter = letters_by_symbol[symbol]
                    if letter["terrain"] != 0 or letter.get("town", 0) != 0 or letter.get("road", 0) != 0:
                        raise ValidationError("wilderness edge must be impassable edge terrain without town or road",
                                              path=map_path + ["layout", row_index, column])

        position = wilderness_map["starting_position"]
        for field in ("x", "y"):
            if type(position[field]) is not int:
                raise ValidationError("expected an integer JSON value", path=map_path + ["starting_position", field])
        # 地上の生成では現在地の周囲8マスを生成するため、WildernessReaderは荒野の端を拒否する。
        if position["x"] > width - 2 or position["y"] > height - 2:
            raise ValidationError("starting position must not be on the wilderness edge", path=map_path + ["starting_position"])
        if position["y"] >= len(layout) or position["x"] >= len(layout[position["y"]]):
            raise ValidationError("starting position must be within the map layout", path=map_path + ["starting_position"])
