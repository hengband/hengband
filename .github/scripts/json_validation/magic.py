"""職業魔法と技能の意味検査。"""

import re
from pathlib import Path

from jsonschema import ValidationError
from referencing import Registry

from json_validation import companions
from json_validation.companions import require_integer
from json_validation.cpp_source import load_cpp_enum_values, strip_cpp_comments
from json_validation.spells import (MAX_BOOKS_IN_REALM, SPELLS_IN_BOOK, SPELL_BASE_FIELDS, collect_spell_books,
                                    collect_spell_tags, validate_spell_semantics)


def load_class_ids(repository_root: Path) -> dict[str, int]:
    """Read the class magic tokens table and PlayerClassType values, not map order."""
    enum_ids = load_cpp_enum_values(repository_root / "src/player-info/class-types.h", "PlayerClassType")
    reader_path = repository_root / "src/definitions-reader/magic-tokens-table.cpp"
    tokens = re.findall(r'\{\s*"([A-Z][A-Z0-9_]*)"\s*,\s*PlayerClassType::([A-Z][A-Z0-9_]*)\s*\}',
                        reader_path.read_text(encoding="utf-8"))
    if not tokens or any(name not in enum_ids for _, name in tokens):
        raise ValueError(f"Invalid class token mapping in {reader_path}")
    return {token: enum_ids[name] for token, name in tokens}


# 魔法の 10 領域 (ClassMagicDefinitions に書く領域。歌・武芸・呪術の技能領域は書かない)
MAGIC_REALM_TOKENS = ("LIFE", "SORCERY", "NATURE", "CHAOS", "DEATH", "TRUMP", "ARCANE", "CRAFT", "DEMON", "CRUSADE")


def load_realm_choices(repository_root: Path) -> tuple[dict[str, tuple[set[str], set[str]]], set[str]]:
    """職業ごとの第一・第二領域の選択肢と、全領域を使う職業を C++ のソースから読む (MagicReader::check_realm_choices と同じ表)。"""
    class_names = {name: token for token, name in re.findall(
        r'\{\s*"([A-Z][A-Z0-9_]*)"\s*,\s*PlayerClassType::([A-Z][A-Z0-9_]*)\s*\}',
        (repository_root / "src/definitions-reader/magic-tokens-table.cpp").read_text(encoding="utf-8"))}
    realm_names = {name: token for token, name in re.findall(
        r'\{\s*"([A-Z][A-Z0-9_]*)"\s*,\s*RealmType::([A-Z][A-Z0-9_]*)\s*\}',
        (repository_root / "src/system/spell-info-list.h").read_text(encoding="utf-8"))}
    realm_path = repository_root / "src/player/player-realm.cpp"
    realm_source = strip_cpp_comments(realm_path.read_text(encoding="utf-8"))
    choices = {}
    for position, table in enumerate(("realm1_choices", "realm2_choices")):
        block = re.search(rf"std::map<PlayerClassType,\s*RealmChoices>\s+{table}\s*=\s*\{{(.*?)\n\}};", realm_source, re.DOTALL)
        if block is None:
            raise ValueError(f"{table} is not found in {realm_path}")
        for class_name, realms in re.findall(r"\{\s*PlayerClassType::(\w+)\s*,\s*\{([^}]*)\}\s*\}", block.group(1)):
            if class_name not in class_names:
                raise ValueError(f"Unknown class {class_name} in {table} of {realm_path}")
            realm_tokens = set()
            for realm_name in re.findall(r"RealmType::(\w+)", realms):
                if realm_name not in realm_names:
                    raise ValueError(f"Unknown realm {realm_name} in {table} of {realm_path}")
                realm_tokens.add(realm_names[realm_name])
            choices.setdefault(class_names[class_name], (set(), set()))[position].update(realm_tokens)
    class_path = repository_root / "src/player-base/player-class.cpp"
    every_magic = re.search(r"bool PlayerClass::is_every_magic\(PlayerClassType pclass\)\s*\{(.*?)\n\}",
                            strip_cpp_comments(class_path.read_text(encoding="utf-8")), re.DOTALL)
    if every_magic is None:
        raise ValueError(f"PlayerClass::is_every_magic is not found in {class_path}")
    every_magic_classes = {class_names[name] for name in re.findall(r"PlayerClassType::(\w+)", every_magic.group(1))}
    if not every_magic_classes:
        raise ValueError(f"No class in PlayerClass::is_every_magic of {class_path}")
    return choices, every_magic_classes


def load_spell_definitions(schema_path: Path, data_path: Path, registry: Registry) -> dict:
    """Use adjacent candidate definitions, or the schema repository's bundled data."""
    return companions.load_validated_companion(schema_path, data_path, registry,
                                    "SpellDefinitions", "spell", validate_spell_semantics)


MAX_CLASS_MAGIC_MANA_COST = 2047
# src/system/player/player-level.h の PLAYER_MAX_MAX_LEVEL と同じ値にする。
PLAYER_MAX_MAX_LEVEL = 50


def round_half_away_from_zero(numerator: int, denominator: int) -> int:
    """符号つきの割り算を 0 から遠い側へ四捨五入する (magic-aptitude.cpp と同じ)。"""
    quotient = (abs(numerator) * 2 + denominator) // (denominator * 2)
    return quotient if numerator >= 0 else -quotient


def derive_magic_by_aptitude(base: tuple[int, ...], steps: dict, aptitude: int) -> tuple[int, ...] | None:
    """基準値 (習得レベル・消費MP・難易度・初回経験値倍率) と段階から職業別の値を求める。範囲外なら None (MagicReader の読み込みエラー)。"""
    learn_level, mana_cost, difficulty, exp_rate = base
    mana_percent = 100 - steps["mana_cost_percent"] * aptitude
    if mana_percent < 1:
        return None
    derived_mana = max(1, (mana_cost * mana_percent + 50) // 100)
    if derived_mana > MAX_CLASS_MAGIC_MANA_COST:
        return None
    move = round_half_away_from_zero(learn_level * (PLAYER_MAX_MAX_LEVEL - learn_level) * steps["learn_level_percent"] * aptitude, PLAYER_MAX_MAX_LEVEL * 100)
    derived_level = min(PLAYER_MAX_MAX_LEVEL, max(1, learn_level - move))
    derived_difficulty = min(100, max(0, difficulty - steps["difficulty"] * aptitude))
    return derived_level, derived_mana, derived_difficulty, exp_rate


def validate_class_magic_semantics(data: dict, schema_path: Path, data_path: Path, registry: Registry,
                                   require_all_classes: bool = True) -> None:
    """Check MagicReader's strict integers, class order, realm spell references and derived values.

    require_all_classes が真なら、全職業のレコードがそろっていることも確かめる。
    読み込みは、抜けた職業があると起動時にエラーにする (MagicReader::validate_all_defined)。
    """
    # info_validate_version は 2.0 を整数として受け付けない。
    require_integer(data["version"], ["version"])
    steps = data["aptitude_steps"]
    for field, value in steps.items():
        require_integer(value, ["aptitude_steps", field])
    class_ids = load_class_ids(schema_path.resolve().parent.parent)
    realm_choices, every_magic_classes = load_realm_choices(schema_path.resolve().parent.parent)
    spells = load_spell_definitions(schema_path, data_path, registry)
    spell_tags = collect_spell_tags(spells)
    spell_books = collect_spell_books(spells)
    # 呪文タグが空の魔法も値を求めるので、(領域, 呪文ID) で基準値を引く
    spell_entries = [(realm["name"], spell["spell_id"], spell["spell_tag"], tuple(spell[field] for field in SPELL_BASE_FIELDS))
                     for realm in spells["realms"] for book in realm["books"] for spell in book["spells"]]
    previous_id = -1
    defined_ids = set()
    for class_index, record in enumerate(data["classes"]):
        path = ["classes", class_index]
        class_id = class_ids.get(record["name"])
        if class_id is None:
            raise ValidationError("unknown class token", path=path + ["name"])
        if class_id <= previous_id:
            raise ValidationError("class IDs must be in strictly increasing order", path=path + ["name"])
        previous_id = class_id
        defined_ids.add(class_id)
        for field in ("first_spell_level", "armour_weight_limit"):
            if field in record:
                require_integer(record[field], path + [field])
        # 魔法書を使う職業は MP と覚えられる魔法の数を求めるのに使うので省略できない (魔法を使わない職業は省略する)
        if record["spell_type"] != "NONE" and "first_spell_level" not in record:
            raise ValidationError("first_spell_level is required for classes with spellbooks", path=path)
        # 職業が選べる魔法領域 (全領域を使う職業は 10 領域すべて) を過不足なく書く
        first_choices, second_choices = realm_choices.get(record["name"], (set(), set()))
        if record["name"] in every_magic_classes:
            choosable = set(MAGIC_REALM_TOKENS)
        else:
            choosable = (first_choices | second_choices) & set(MAGIC_REALM_TOKENS)
        realm_names = set()
        for realm_index, realm in enumerate(record["realms"]):
            realm_path = path + ["realms", realm_index]
            if realm["name"] in realm_names:
                raise ValidationError("realm is listed twice in the class", path=realm_path + ["name"])
            realm_names.add(realm["name"])
            if realm["name"] not in choosable:
                raise ValidationError(f"realm {realm['name']} cannot be chosen by {record['name']}", path=realm_path + ["name"])
            if "aptitude_as_second" in realm and not (realm["name"] in first_choices and realm["name"] in second_choices):
                raise ValidationError(f"aptitude_as_second is allowed only for realms that can be both the first and the second realm",
                                      path=realm_path + ["aptitude_as_second"])
            max_book = realm.get("max_book", MAX_BOOKS_IN_REALM)
            if "max_book" in realm:
                require_integer(max_book, realm_path + ["max_book"])
                if max_book == MAX_BOOKS_IN_REALM:
                    raise ValidationError(f"max_book {MAX_BOOKS_IN_REALM} is the default and must be omitted", path=realm_path + ["max_book"])
            aptitude = realm.get("aptitude", 0)
            if "aptitude" in realm:
                require_integer(aptitude, realm_path + ["aptitude"])
            aptitude_as_second = realm.get("aptitude_as_second", aptitude)
            if "aptitude_as_second" in realm:
                require_integer(aptitude_as_second, realm_path + ["aptitude_as_second"])
                if aptitude_as_second == aptitude:
                    raise ValidationError("aptitude_as_second is the same as aptitude and must be omitted", path=realm_path + ["aptitude_as_second"])
            listed = set()

            def check_listed_spell(tag: str, tag_path: list) -> None:
                """unlearnable と overrides に書いた魔法が、この領域の習得できる巻に 1 度だけあることを確かめる"""
                if tag not in spell_tags.get(realm["name"], set()):
                    raise ValidationError("unknown spell tag in this realm", path=tag_path)
                if tag in listed:
                    raise ValidationError("spell is listed twice in unlearnable or overrides", path=tag_path)
                if spell_books[realm["name"], tag] > max_book:
                    raise ValidationError(f"spells after book {max_book} are unlearnable and must not be listed", path=tag_path)
                listed.add(tag)

            unlearnable = set(realm.get("unlearnable", []))
            for tag_index, tag in enumerate(realm.get("unlearnable", [])):
                check_listed_spell(tag, realm_path + ["unlearnable", tag_index])
            overrides = {}
            for override_index, override in enumerate(realm.get("overrides", [])):
                override_path = realm_path + ["overrides", override_index]
                check_listed_spell(override["spell_tag"], override_path + ["spell_tag"])
                require_integer(override["aptitude"], override_path + ["aptitude"])
                if override["aptitude"] == aptitude and override["aptitude"] == aptitude_as_second:
                    raise ValidationError("aptitude of the spell is the same as the realm and must be omitted", path=override_path + ["aptitude"])
                overrides[override["spell_tag"]] = override["aptitude"]
            # MagicReader と同じ式で職業別の値を求め、範囲外になる段階を読み込みの前に止める
            for realm_name, spell_id, tag, base_values in spell_entries:
                if realm_name != realm["name"] or spell_id // SPELLS_IN_BOOK + 1 > max_book or tag in unlearnable:
                    continue
                for spell_aptitude in {overrides.get(tag, aptitude), overrides.get(tag, aptitude_as_second)}:
                    if derive_magic_by_aptitude(base_values, steps, spell_aptitude) is None:
                        raise ValidationError(f"derived values of spell {spell_id} ({tag}) are out of range at aptitude {spell_aptitude}", path=realm_path)
        missing = sorted(choosable - realm_names, key=MAGIC_REALM_TOKENS.index)
        if missing:
            raise ValidationError(f"realm {missing[0]} that {record['name']} can choose must be listed", path=path + ["realms"])
    if require_all_classes:
        # 読み込みと同じく、名前の表ではなく PlayerClassType の全値を見る (名前の表に無い職業は番号で出す)
        enum_ids = load_cpp_enum_values(schema_path.resolve().parent.parent / "src/player-info/class-types.h", "PlayerClassType")
        tokens = {class_id: token for token, class_id in class_ids.items()}
        missing_ids = sorted(class_id for name, class_id in enum_ids.items() if name != "MAX" and class_id not in defined_ids)
        if missing_ids:
            raise ValidationError(f"class {tokens.get(missing_ids[0], missing_ids[0])} must be defined", path=["classes"])


def validate_class_skill_semantics(data: dict) -> None:
    """Check SkillReader's strict integers, sequential IDs and start limits."""
    for class_index, record in enumerate(data["classes"]):
        path = ["classes", class_index]
        require_integer(record["id"], path + ["id"])
        if record["id"] != class_index:
            raise ValidationError("class IDs must be sequential starting at 0", path=path + ["id"])
        for name, weapon in record["weapons"].items():
            weapon_path = path + ["weapons", name]
            for field in ("start_ranks", "max_ranks"):
                for rank_index, rank in enumerate(weapon[field]):
                    require_integer(rank, weapon_path + [field, rank_index])
            for rank_index, (start, maximum) in enumerate(zip(weapon["start_ranks"], weapon["max_ranks"])):
                if start > maximum:
                    raise ValidationError("start rank must not exceed maximum rank", path=weapon_path + ["start_ranks", rank_index])
        for name, skill in record["skills"].items():
            skill_path = path + ["skills", name]
            for field in ("start_exp", "max_exp"):
                require_integer(skill[field], skill_path + [field])
            if skill["start_exp"] > skill["max_exp"]:
                raise ValidationError("start experience must not exceed maximum experience", path=skill_path + ["start_exp"])
