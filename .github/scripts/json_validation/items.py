"""ベースアイテム、エゴ、アーティファクトと、凡例からそれらを引く処理。"""

import re
from pathlib import Path

from jsonschema import ValidationError
from referencing import Registry

from json_validation import companions
from json_validation.companions import require_integer
from json_validation.cpp_source import (INT_MAX, INT_MIN, REPOSITORY_ROOT, load_cpp_constant, load_cpp_enum_values,
                                        load_cpp_map_keys, load_cpp_tokens)


# ベースアイテム・アーティファクトの種別・副種別・価格の上限。
ITEM_TYPE_MAX = load_cpp_constant(REPOSITORY_ROOT / "src/definitions-reader/item-reader-limits.h", "ITEM_TYPE_MAX")
ITEM_SUBTYPE_DEFAULT_MAX = load_cpp_constant(REPOSITORY_ROOT / "src/definitions-reader/item-reader-limits.h", "ITEM_SUBTYPE_DEFAULT_MAX")
ITEM_COST_MAX = load_cpp_constant(REPOSITORY_ROOT / "src/definitions-reader/item-reader-limits.h", "ITEM_COST_MAX")
# BaseitemReader の pval_range() と金貨の価格の上限。
GOLD_COST_MAX = load_cpp_constant(REPOSITORY_ROOT / "src/definitions-reader/baseitem-reader.cpp", "GOLD_COST_MAX")
EQUIPMENT_PVAL_MAX = load_cpp_constant(REPOSITORY_ROOT / "src/definitions-reader/baseitem-reader.cpp", "EQUIPMENT_PVAL_MAX")
DEVICE_CHARGES_MAX = load_cpp_constant(REPOSITORY_ROOT / "src/definitions-reader/baseitem-reader.cpp", "DEVICE_CHARGES_MAX")
ROD_PVAL_MAX = load_cpp_constant(REPOSITORY_ROOT / "src/definitions-reader/baseitem-reader.cpp", "ROD_PVAL_MAX")
PY_FOOD_FULL = load_cpp_constant(REPOSITORY_ROOT / "src/player/digestion-processor.h", "PY_FOOD_FULL")
FUEL_LAMP = load_cpp_constant(REPOSITORY_ROOT / "src/system/gamevalue.h", "FUEL_LAMP")
# ItemKindType の列挙子の名前から値を引く表。種別は番号ではなく列挙子の名前で書く。
ITEM_KINDS = load_cpp_enum_values(REPOSITORY_ROOT / "src/object/tval-types.h", "ItemKindType")


def item_kinds(*names: str) -> set[int]:
    """ItemKindType の列挙子の名前の並びを値の集合にする。tval-types.h に無い名前は例外にする。"""
    missing = [name for name in names if name not in ITEM_KINDS]
    if missing:
        raise ValueError(f"ItemKindType::{', '.join(missing)} not found in {REPOSITORY_ROOT / 'src/object/tval-types.h'}")
    return {ITEM_KINDS[name] for name in names}


def item_kind(name: str) -> int:
    """ItemKindType の列挙子の名前1つを値にする。無い名前は item_kinds() と同じ例外にする。"""
    (value,) = item_kinds(name)
    return value


# 金貨の種別（ItemKindType::GOLD）。凡例のエゴは金貨に付けられない。
ITEM_KIND_GOLD = item_kind("GOLD")


def validate_ego_semantics(data: dict, schema_path: Path) -> None:
    """Check unique IDs, strict integers and integer-percent probabilities."""
    repository_root = schema_path.resolve().parent.parent
    valid_flags = load_cpp_tokens(repository_root / "src/definitions-reader/baseitem-tokens-table.cpp")
    valid_activations = load_cpp_tokens(repository_root / "src/object-enchant/activation-info-table.cpp")
    require_integer(data["version"], ["version"])
    ids = set()
    integer_fields = ("id", "slot", "rating", "level", "rarity", "cost")
    for index, ego in enumerate(data["egos"]):
        path = ["egos", index]
        for field in integer_fields:
            require_integer(ego[field], path + [field])
        if ego["id"] in ids:
            raise ValidationError("IDs must be unique", path=path + ["id"])
        ids.add(ego["id"])
        if "activation" in ego and ego["activation"] not in valid_activations:
            raise ValidationError("unknown activation token", path=path + ["activation"])
        for flag_index, flag in enumerate(ego.get("flags", [])):
            if flag not in valid_flags:
                raise ValidationError("unknown ego flag token", path=path + ["flags", flag_index])
        for group in ("base_bonuses", "maximum_bonuses"):
            for field, value in ego.get(group, {}).items():
                require_integer(value, path + [group, field])
        for extra_index, extra in enumerate(ego.get("extra_flags", [])):
            for flag_index, flag in enumerate(extra["flags"]):
                if flag not in valid_flags:
                    raise ValidationError(
                        "unknown ego flag token",
                        path=path + ["extra_flags", extra_index, "flags", flag_index],
                    )
            require_integer(extra["chance"], path + ["extra_flags", extra_index, "chance"])


def require_reader_dice(value: str, path: list, minimum: int = INT_MIN, maximum: int = INT_MAX) -> None:
    # Dice::parse は「個数d面数」の両方をintの10進数として読み、符号は - だけを受け付ける。
    # pattern の $ は末尾の改行の前にも一致するため、文字列全体で確かめる。
    match = re.fullmatch(r"(-?)([0-9]+)d(-?)([0-9]+)", value)
    if not match:
        raise ValidationError("dice must be written as XdY", path=path)
    for sign, digits in (match.group(1, 2), match.group(3, 4)):
        # 先頭の0を除いてから桁数を見て、Pythonの整数変換の桁数の上限に当たらないようにする。
        digits = digits.lstrip("0") or "0"
        if len(digits) > len(str(INT_MAX)) or not INT_MIN <= int(sign + digits) <= INT_MAX:
            raise ValidationError("dice values must fit in int", path=path)
        if not minimum <= int(sign + digits) <= maximum:
            raise ValidationError(f"dice values must be between {minimum} and {maximum}", path=path)


# セーブではアイテムのダイスの個数・面数をそれぞれ1バイトで書くため、BaseitemReader・ArtifactReaderは0〜255に限る。
ITEM_DICE_RANGE = (0, load_cpp_constant(REPOSITORY_ROOT / "src/definitions-reader/item-reader-limits.h", "ITEM_DICE_MAX"))


INVALID_BASEITEM_NAMES = {"ja": "異常アイテム", "en": "Invalid item"}


def load_rod_type_value(repository_root: Path) -> int:
    """ItemKindType::ROD の値を読む。"""
    path = repository_root / "src/object/tval-types.h"
    match = re.search(r'^\s*ROD\s*=\s*(\d+)\s*,', path.read_text(encoding="utf-8"), re.MULTILINE)
    if not match:
        raise ValueError(f"ItemKindType::ROD not found in {path}")
    return int(match[1])


def validate_baseitem_semantics(data: dict, schema_path: Path) -> None:
    """BaseitemReaderの整数型・ID順序・表示・種別ごとの範囲・ダイス・自然生成と生成情報の併記を検証する。"""
    repository_root = schema_path.resolve().parent.parent
    valid_colors = load_cpp_map_keys(repository_root / "src/term/gameterm.cpp", "color_list")
    kinds = load_cpp_enum_values(repository_root / "src/object/tval-types.h", "ItemKindType")
    valid_keys = {language: set() for language in INVALID_BASEITEM_NAMES}
    previous_id = -1
    for index, baseitem in enumerate(data["baseitems"]):
        path = ["baseitems", index]
        for field in ("id", "parameter_value", "level", "weight", "cost", "base_ac", "hit_bonus", "damage_bonus", "ac_bonus"):
            if field in baseitem:
                require_integer(baseitem[field], path + [field])
        for field in ("type_value", "subtype_value"):
            require_integer(baseitem["itemkind"][field], path + ["itemkind", field])
        if baseitem["id"] <= previous_id:
            raise ValidationError("baseitem IDs must be strictly increasing", path=path + ["id"])
        previous_id = baseitem["id"]

        # BaseitemReaderは表示文字を1バイトちょうどに限る。
        if len(baseitem["symbol"]["character"].encode("utf-8")) != 1:
            raise ValidationError("symbol character must be a single byte", path=path + ["symbol", "character"])
        if baseitem["symbol"]["color"] not in valid_colors:
            raise ValidationError("unknown color", path=path + ["symbol", "color"])
        type_value = baseitem["itemkind"]["type_value"]
        if not 0 <= type_value <= ITEM_TYPE_MAX or type_value not in kinds.values():
            raise ValidationError(f"type_value must be a defined ItemKindType up to {ITEM_TYPE_MAX}", path=path + ["itemkind", "type_value"])
        # 読み込みと同じく、種別・副種別・pval の順に確かめる。
        maximum = baseitem_subtype_max(type_value)
        if not 0 <= baseitem["itemkind"]["subtype_value"] <= maximum:
            raise ValidationError(f"subtype_value must be in 0..{maximum}", path=path + ["itemkind", "subtype_value"])
        minimum, maximum = baseitem_pval_range(type_value)
        if not minimum <= baseitem.get("parameter_value", 0) <= maximum:
            raise ValidationError(f"parameter_value must be in {minimum}..{maximum}", path=path + ["parameter_value"])
        maximum = GOLD_COST_MAX if type_value == kinds["GOLD"] else ITEM_COST_MAX
        if not 0 <= baseitem["cost"] <= maximum:
            raise ValidationError(f"cost must be in 0..{maximum}", path=path + ["cost"])
        if "base_dice" in baseitem:
            require_reader_dice(baseitem["base_dice"], path + ["base_dice"], *ITEM_DICE_RANGE)
        for allocation_index, allocation in enumerate(baseitem.get("allocations", [])):
            for field in ("depth", "rarity"):
                require_integer(allocation[field], path + ["allocations", allocation_index, field])
        # 自然生成しないベースアイテムは生成テーブルを持たないため、BaseitemReaderは
        # natural_generation: false と空でない allocations の併記を拒否する。空の allocations は書かないのと同じ。
        if baseitem.get("natural_generation", True) is False and baseitem.get("allocations"):
            raise ValidationError("baseitem without natural generation must not have allocations", path=path + ["allocations"])
        # 種別・副種別から ID を引く表では後の ID が先の ID を隠すため、BaseitemReaderは
        # 有効なベースアイテムどうしの重複を拒否する。有効かどうかはビルドの言語の名前で決まる。
        key = (baseitem["itemkind"]["type_value"], baseitem["itemkind"]["subtype_value"])
        for language, invalid in INVALID_BASEITEM_NAMES.items():
            if baseitem["name"][language] in ("", invalid):
                continue
            if key in valid_keys[language]:
                raise ValidationError("kind of a valid baseitem must be unique", path=path + ["itemkind"])
            valid_keys[language].add(key)


# BaseitemKey::is_equipement()（is_wearable() と is_ammo() の和）と同じ種別。装備はアーティファクトと同じ補正幅とする。
# 種別の集合は C++ では判定の関数の switch の中にあり、1つの定数ではないため列挙子の名前で手で揃える。
# tval-types.h の TV_WEARABLE_RANGE（BOW〜CARD）は値の範囲で、間の値に列挙子が無いことに頼るため使わない。
WEAPON_KINDS = item_kinds("BOW", "DIGGING", "HAFTED", "POLEARM", "SWORD")
EQUIPMENT_KINDS = item_kinds(
    "SHOT", "ARROW", "BOLT",
    "BOW", "DIGGING", "HAFTED", "POLEARM", "SWORD",
    "BOOTS", "GLOVES", "HELM", "CROWN", "SHIELD", "CLOAK", "SOFT_ARMOR", "HARD_ARMOR", "DRAG_ARMOR",
    "LITE", "AMULET", "RING", "CARD",
)
# BaseitemReader の pval_range() の種別ごとの範囲。上下限の値は C++ の定数から読み、種別との対応は関数の中の
# switch なので手で揃える。箱の上限は chest_traps の要素数−1 で、表の大きさから決まる1つの定数が無いため手で揃える。
BASEITEM_PVAL_RANGES = {
    item_kind("STAFF"): (1, DEVICE_CHARGES_MAX), item_kind("WAND"): (1, DEVICE_CHARGES_MAX), item_kind("ROD"): (1, ROD_PVAL_MAX),
    item_kind("FOOD"): (0, PY_FOOD_FULL), item_kind("POTION"): (-PY_FOOD_FULL, PY_FOOD_FULL), item_kind("FLASK"): (1, FUEL_LAMP),
    item_kind("CHEST"): (0, 63),
}


def baseitem_pval_range(type_value: int) -> tuple[int, int]:
    if type_value in EQUIPMENT_KINDS:
        return -EQUIPMENT_PVAL_MAX, EQUIPMENT_PVAL_MAX
    return BASEITEM_PVAL_RANGES.get(type_value, (0, 0))


# 武器熟練度64要素、fake_spell_flags 4要素、魔道具術師の SV_*_MAX 要素の添え字（baseitem-reader.cpp の item_subtype_max()）。
# どれも表の要素数や通常の enum の終端から決まり、1つの定数ではないため手で揃える。
# 武器は BaseitemKey::is_weapon()、魔法書は BaseitemKey::is_spell_book() と同じ種別（どちらも関数の中の switch）。
# tval-types.h の TV_MAGIC_BOOK_RANGE（LIFE_BOOK〜CRUSADE_BOOK）は歌・必殺技・呪術の書を含まないため使わない。
BOOK_KINDS = item_kinds(
    "LIFE_BOOK", "SORCERY_BOOK", "NATURE_BOOK", "CHAOS_BOOK", "DEATH_BOOK", "TRUMP_BOOK", "ARCANE_BOOK", "CRAFT_BOOK",
    "DEMON_BOOK", "CRUSADE_BOOK", "MUSIC_BOOK", "HISSATSU_BOOK", "HEX_BOOK",
)
BASEITEM_SUBTYPE_MAX = {
    **dict.fromkeys(WEAPON_KINDS, 63), **dict.fromkeys(BOOK_KINDS, 3),
    item_kind("STAFF"): 32, item_kind("WAND"): 31, item_kind("ROD"): 30,
}


def baseitem_subtype_max(type_value: int) -> int:
    return BASEITEM_SUBTYPE_MAX.get(type_value, ITEM_SUBTYPE_DEFAULT_MAX)


def collect_valid_baseitem_keys(baseitem_data: dict) -> set[tuple[int, int]]:
    """日英どちらのビルドでも、有効なベースアイテムがある (種別, 副種別) を集める。"""
    # BaseitemDefinition::is_valid() は、ビルドの言語の名前が空でも「異常アイテム」でもないものを有効とする。
    # 言語ごとに有効な種別を集めて両方にあるものを返す（同じ種別の別の項目が、それぞれの言語で有効でもよい）。
    keys_by_language = [
        {
            (baseitem["itemkind"]["type_value"], baseitem["itemkind"]["subtype_value"])
            for baseitem in baseitem_data["baseitems"]
            if baseitem["name"][language] not in ("", invalid)
        }
        for language, invalid in INVALID_BASEITEM_NAMES.items()
    ]
    return set.intersection(*keys_by_language)


def load_valid_baseitem_keys(schema_path: Path, data_path: Path, registry: Registry) -> set[tuple[int, int]]:
    """アーティファクトの検証には隣の候補ベースアイテム定義を優先し、なければ同梱定義を使う。"""
    baseitem_data = companions.load_validated_companion(schema_path, data_path, registry, "BaseitemDefinitions", "baseitem",
                                             lambda data: validate_baseitem_semantics(data, schema_path))
    return collect_valid_baseitem_keys(baseitem_data)


def validate_artifact_semantics(data: dict, valid_baseitem_keys: set[tuple[int, int]] | None = None) -> None:
    """ArtifactReaderの整数型・ID順序・ダイス・元のベースアイテムを検証する。"""
    for index, artifact in enumerate(data["artifacts"]):
        path = ["artifacts", index]
        for field in ("id", "parameter_value", "level", "rarity", "weight", "cost", "base_ac", "hit_bonus", "damage_bonus", "ac_bonus"):
            if field in artifact:
                require_integer(artifact[field], path + [field])
        for field in ("type_value", "subtype_value"):
            require_integer(artifact["base_item"][field], path + ["base_item", field])
        if not 0 <= artifact["cost"] <= ITEM_COST_MAX:
            raise ValidationError(f"cost must be in 0..{ITEM_COST_MAX}", path=path + ["cost"])
        kind = artifact["base_item"]["type_value"]
        # ArtifactReader は 0 から読むが、元のベースアイテムを有効なベースアイテムから探すため、種別 0（ItemKindType::NONE）は
        # 同梱の定義では「異常アイテム」しか無く、どのアーティファクトも読み込めない。schema と同じく 1 からにする。
        if not 1 <= kind <= ITEM_TYPE_MAX:
            raise ValidationError(f"type_value must be in 1..{ITEM_TYPE_MAX}", path=path + ["base_item", "type_value"])
        maximum = baseitem_subtype_max(kind)
        if not 0 <= artifact["base_item"]["subtype_value"] <= maximum:
            raise ValidationError(f"subtype_value must be in 0..{maximum}", path=path + ["base_item", "subtype_value"])
        # 実行時の記録は 1〜件数の ID だけを作るため、ArtifactReaderは 1 から欠番なく並ぶことを求める。
        if artifact["id"] != index + 1:
            raise ValidationError("artifact IDs must start at 1 and continue without gaps", path=path + ["id"])
        if "base_dice" in artifact:
            require_reader_dice(artifact["base_dice"], path + ["base_dice"], *ITEM_DICE_RANGE)
        # ArtifactReaderは、元のベースアイテムが有効なベースアイテムに無ければ拒否する。
        key = (artifact["base_item"]["type_value"], artifact["base_item"]["subtype_value"])
        if valid_baseitem_keys is not None and key not in valid_baseitem_keys:
            raise ValidationError("base item must be a valid baseitem", path=path + ["base_item"])


def extract_artifact_ids(data: dict) -> frozenset[int]:
    for index, artifact in enumerate(data["artifacts"]):
        require_integer(artifact["id"], ["artifacts", index, "id"])
    return frozenset(artifact["id"] for artifact in data["artifacts"])


def extract_valid_baseitem_ids(data: dict) -> frozenset[int]:
    """日英どちらのビルドでも BaseitemDefinition::is_valid() が真になるベースアイテムのIDを集める。"""
    # is_valid() は、ビルドの言語の名前が空でも「異常アイテム」でもないものを有効とする。
    invalid_names = {"ja": "異常アイテム", "en": "Invalid item"}
    for index, baseitem in enumerate(data["baseitems"]):
        require_integer(baseitem["id"], ["baseitems", index, "id"])
    return frozenset(baseitem["id"] for baseitem in data["baseitems"]
                     if all(baseitem["name"][language] not in ("", invalid) for language, invalid in invalid_names.items()))



def extract_baseitem_attributes(data: dict) -> dict[int, int]:
    valid = extract_valid_baseitem_ids(data)
    return {item["id"]: item["itemkind"]["type_value"] for item in data["baseitems"] if item["id"] in valid}


def extract_ego_attributes(data: dict) -> dict[int, tuple[int, frozenset[str]]]:
    return {ego["id"]: (ego["rating"], frozenset(ego.get("flags", []))) for ego in data["egos"]}


def validate_legend_ego(cell: dict, baseitems: dict, egos: dict, path: list) -> None:
    """JSONだけで判定できる凡例のエゴ指定を照合する。部位の相性はC++に任せる。"""
    ego = cell.get("ego")
    if ego is None:
        return
    if type(ego) is int:
        if ego not in egos:
            raise ValidationError("unknown ego ID", path=path + ["ego"])
        rating, flags = egos[ego]
        if rating == 0 or flags & {"CURSED", "HEAVY_CURSE", "PERMA_CURSE"}:
            raise ValidationError("worthless ego", path=path + ["ego"])
    obj = cell.get("object")
    if type(obj) is not int or obj not in baseitems:
        raise ValidationError("ego requires a fixed placed object", path=path + ["ego"])
    if baseitems[obj] == ITEM_KIND_GOLD:
        raise ValidationError("ego cannot be applied to gold", path=path + ["ego"])


def validate_legend_object_trap(cell: dict, path: list) -> None:
    """配置時に品または罠が無視される指定を拒否する。ランダム同士の抽選は許可する。"""
    obj = cell.get("object")
    trap = cell.get("trap", "NONE")
    random_object = isinstance(obj, dict) and obj.get("random") is True
    fixed_object = (type(obj) is int and obj != 0) or (isinstance(obj, dict) and obj.get("questReward") is True)
    random_trap = isinstance(trap, dict) and trap.get("random") is True
    fixed_trap = isinstance(trap, str) and trap not in ("NONE", "*")
    if (fixed_object and (fixed_trap or random_trap)) or (random_object and fixed_trap):
        raise ValidationError("object/trap combination silently ignores one placement", path=path + ["trap"])
