"""モンスター種族とモンスターメッセージの意味検査。"""

import re
from pathlib import Path

from jsonschema import ValidationError
from referencing import Registry

from json_validation import companions
from json_validation.companions import load_companion_ids, require_integer
from json_validation.cpp_source import REPOSITORY_ROOT, load_cpp_constant
from json_validation.items import validate_artifact_semantics


# RaceReader は最大の出目（個数×面数）を捕獲したモンスターのHPを持つ short に収める。
MAX_MONRACE_DICE_ROLL = load_cpp_constant(REPOSITORY_ROOT / "src/definitions-reader/race-reader.cpp", "MAX_MONRACE_DICE_ROLL")


def extract_monster_ids(data: dict) -> frozenset[int]:
    """schemaの整数判定を通る小数も、ID集合を作る前に拒否する。"""
    for index, monster in enumerate(data["monsters"]):
        require_integer(monster["id"], ["monsters", index, "id"])
    return frozenset(monster["id"] for monster in data["monsters"])


def load_defined_monster_ids(schema_path: Path, data_path: Path, registry: Registry) -> frozenset[int]:
    return load_companion_ids(schema_path, data_path, registry, "MonraceDefinitions", "monster", extract_monster_ids)


def validate_monster_message_semantics(data: dict, schema_path: Path, data_path: Path, registry: Registry) -> None:
    defined_monrace_ids = load_defined_monster_ids(schema_path, data_path, registry)
    for group_index, group in enumerate(data["groups"]):
        group_path = ["groups", group_index]
        if "id_list" in group:
            for id_index, monster_id in enumerate(group["id_list"]):
                require_integer(monster_id, group_path + ["id_list", id_index])
                # MessageReaderはモンスター種族の定義に無いIDを拒否する。
                if monster_id not in defined_monrace_ids:
                    raise ValidationError("unknown monster ID", path=group_path + ["id_list", id_index])
        # 全メッセージの入力を検証する。
        for message_index, message in enumerate(group["message"]):
            message_path = group_path + ["message", message_index]
            require_integer(message["chance"], message_path + ["chance"])
            languages = message["message"]
            if not languages:
                raise ValidationError("a message must contain ja or en", path=message_path + ["message"])



def validate_monrace_semantics(data: dict, schema_path: Path, data_path: Path, registry: Registry) -> None:
    """Check RaceReader's strict integers, ID order, dice limits and references."""
    # 参照先として読むアーティファクト定義は、元のベースアイテムの実在までは確かめない。
    # アーティファクト定義そのものの検証で確かめるため、ここではIDを集めるのに必要な検証にとどめる。
    artifact_data = companions.load_validated_companion(schema_path, data_path, registry,
                                             "ArtifactDefinitions", "artifact", validate_artifact_semantics)
    defined_artifact_ids = {artifact["id"] for artifact in artifact_data["artifacts"]}
    monraces = data["monsters"]
    defined_monrace_ids = {monrace["id"] for monrace in monraces if type(monrace["id"]) is int}

    def check_dice(value, path):
        # pattern の $ は末尾の改行の前にも一致するため、文字列全体で確かめる。
        if not re.fullmatch(r"[1-9][0-9]*d[1-9][0-9]*", value):
            raise ValidationError("dice must be written as XdY", path=path)
        # 最大の出目(個数×面数)は捕獲したモンスターのHPを保持するshortに収める。
        num, sides = (int(token) for token in value.split("d"))
        if num * sides > MAX_MONRACE_DICE_ROLL:
            raise ValidationError(f"dice maximum roll must not exceed {MAX_MONRACE_DICE_ROLL}", path=path)

    def check_monrace_reference(value, path):
        # ID 0 はプレイヤーを表し、モンスター種族として参照できない。
        if value == 0 or value not in defined_monrace_ids:
            raise ValidationError("unknown monster ID", path=path)

    previous_id = -1
    for index, monrace in enumerate(monraces):
        path = ["monsters", index]
        for field in ("id", "speed", "vision", "armor_class", "alertness", "level", "rarity", "exp",
                      "odds_correction_ratio", "start_hp_percentage"):
            if field in monrace:
                require_integer(monrace[field], path + [field])
        if monrace["id"] <= previous_id:
            raise ValidationError("monster IDs must be strictly increasing", path=path + ["id"])
        previous_id = monrace["id"]

        # RaceReaderは表示文字を1バイトちょうどに限る。
        if len(monrace["symbol"]["character"].encode("utf-8")) != 1:
            raise ValidationError("symbol character must be a single byte", path=path + ["symbol", "character"])
        check_dice(monrace["hit_point"], path + ["hit_point"])
        if "evolve" in monrace:
            for field in ("need_exp", "to"):
                require_integer(monrace["evolve"][field], path + ["evolve", field])
            check_monrace_reference(monrace["evolve"]["to"], path + ["evolve", "to"])
        for artifact_index, artifact in enumerate(monrace.get("artifacts", [])):
            artifact_path = path + ["artifacts", artifact_index]
            for field in ("drop_artifact_id", "drop_probability"):
                require_integer(artifact[field], artifact_path + [field])
            if artifact["drop_artifact_id"] not in defined_artifact_ids:
                raise ValidationError("unknown artifact ID", path=artifact_path + ["drop_artifact_id"])
        for escort_index, escort in enumerate(monrace.get("escorts", [])):
            escort_path = path + ["escorts", escort_index]
            require_integer(escort["escorts_id"], escort_path + ["escorts_id"])
            check_monrace_reference(escort["escorts_id"], escort_path + ["escorts_id"])
            check_dice(escort["escort_num"], escort_path + ["escort_num"])
        for blow_index, blow in enumerate(monrace.get("blows", [])):
            if "damage_dice" in blow:
                check_dice(blow["damage_dice"], path + ["blows", blow_index, "damage_dice"])
        if "skill" in monrace:
            # pattern の $ は末尾の改行の前にも一致するため、文字列全体で確かめる。
            if not re.fullmatch(r"1_IN_([1-9][0-9]?|100)", monrace["skill"]["probability"]):
                raise ValidationError("probability must be written as 1_IN_n", path=path + ["skill", "probability"])
            if "shoot" in monrace["skill"]:
                check_dice(monrace["skill"]["shoot"], path + ["skill", "shoot"])
        for summon_index, summon in enumerate(monrace.get("final_summon", [])):
            summon_path = path + ["final_summon", summon_index]
            for field in ("id", "probability", "min_num", "max_num", "radius"):
                require_integer(summon[field], summon_path + [field])
            check_monrace_reference(summon["id"], summon_path + ["id"])
            if summon["min_num"] > summon["max_num"]:
                raise ValidationError("min_num must not exceed max_num", path=summon_path + ["min_num"])
        for message_index, message in enumerate(monrace.get("message", [])):
            require_integer(message["chance"], path + ["message", message_index, "chance"])
