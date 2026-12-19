"""JSONC 定義の検証入口。

意味検査は json_validation の各モジュールにあり、ここはスキーマ検証のあとへ振り分ける。
"""

import sys
from pathlib import Path
from urllib.parse import urljoin

from jsonschema import SchemaError, ValidationError, validate
from pyjson5 import Json5Exception
from referencing import Registry
from referencing.exceptions import Unresolvable

# 読み込みと揃える C++ の定数。定義が見つからなければ、モジュールの import で例外になって CI が止まる。
from json_validation.dungeons import validate_dungeon_semantics
from json_validation.items import load_valid_baseitem_keys, validate_artifact_semantics, validate_baseitem_semantics, validate_ego_semantics
from json_validation.loading import build_schema_registry, build_validation_pairs, load_all_schemas, load_jsonc
from json_validation.magic import validate_class_magic_semantics, validate_class_skill_semantics
from json_validation.monsters import validate_monrace_semantics, validate_monster_message_semantics
from json_validation.quests import validate_quest_file_semantics, validate_quest_preferences_semantics
from json_validation.spells import spell_realm_names, validate_spell_semantics
from json_validation.terrains import validate_terrain_semantics
from json_validation.towns import (validate_town_definition_list_semantics, validate_town_map_semantics,
                                   validate_town_preferences_semantics)
from json_validation.vaults import validate_vault_semantics
from json_validation.wilderness import validate_wilderness_semantics


def validate_one(pair: tuple[Path, Path, dict], registry: Registry | None = None, *,
                 partial_definitions: bool = False) -> tuple[bool, str]:
    """定義 1 つを検査する。

    partial_definitions は、一部だけを書いた見本 (一部の魔法だけの SpellDefinitions、一部の職業だけの
    ClassMagicDefinitions) を通すテスト用。
    """
    data_path, schema_path, schema = pair
    try:
        data = load_jsonc(data_path)
        if registry is None:
            loaded_schemas = load_all_schemas(schema_path.parent)[0] if schema_path.is_file() else {}
            registry = build_schema_registry(loaded_schemas)
        schema_uri = schema_path.resolve().as_uri()
        absolute_schema = schema if isinstance(schema, bool) else {**schema, "$id": urljoin(schema_uri, schema.get("$id", schema_uri))}
        validate(instance=data, schema=absolute_schema, registry=registry)
        semantic_validators = {
            "DungeonDefinitions.schema.json": lambda: validate_dungeon_semantics(data, schema_path, data_path, registry),
            "TerrainDefinitions.schema.json": lambda: validate_terrain_semantics(data, schema_path),
            "VaultDefinitions.schema.json": lambda: validate_vault_semantics(data),
            "EgoDefinitions.schema.json": lambda: validate_ego_semantics(data, schema_path),
            "BaseitemDefinitions.schema.json": lambda: validate_baseitem_semantics(data, schema_path),
            "ArtifactDefinitions.schema.json": lambda: validate_artifact_semantics(data, load_valid_baseitem_keys(schema_path, data_path, registry)),
            "WildernessDefinition.schema.json": lambda: validate_wilderness_semantics(data, schema_path),
            "TownPreferences.schema.json": lambda: validate_town_preferences_semantics(data, schema_path),
            "TownDefinitionList.schema.json": lambda: validate_town_definition_list_semantics(data, schema_path, data_path, registry),
            "TownMap.schema.json": lambda: validate_town_map_semantics(data, schema_path),
            "MonraceDefinitions.schema.json": lambda: validate_monrace_semantics(data, schema_path, data_path, registry),
            "ClassMagicDefinitions.schema.json": lambda: validate_class_magic_semantics(
                data, schema_path, data_path, registry, require_all_classes=not partial_definitions),
            "ClassSkillDefinitions.schema.json": lambda: validate_class_skill_semantics(data),
            "SpellDefinitions.schema.json": lambda: validate_spell_semantics(
                data, None if partial_definitions else spell_realm_names(schema)),
            "MonsterMessages.schema.json": lambda: validate_monster_message_semantics(data, schema_path, data_path, registry),
            "Quest.schema.json": lambda: validate_quest_file_semantics(data, schema_path, data_path, registry),
            "QuestPreferences.schema.json": lambda: validate_quest_preferences_semantics(data, schema_path, data_path, registry),
        }
        semantic_validator = semantic_validators.get(schema_path.name)
        if semantic_validator is not None:
            semantic_validator()
        return True, f"Succeeded: {data_path.name} <= {schema_path.name}"
    except ValidationError as e:
        reason = e.message
        # 子の列挙候補は文字列のときだけまとめ、全分岐が型で失敗した場合だけ型エラーを選ぶ。
        enum_errors = [sub_error for sub_error in e.context if sub_error.validator == "enum"]
        if isinstance(e.instance, str) and enum_errors:
            candidates = [value for sub_error in enum_errors for value in sub_error.validator_value]
            reason = f"{e.instance!r} is not one of {candidates!r}"
        elif not isinstance(e.instance, str):
            type_errors = [sub_error for sub_error in e.context if sub_error.validator == "type"]
            branches = {sub_error.relative_schema_path[0] for sub_error in e.context}
            typed = {sub_error.relative_schema_path[0] for sub_error in type_errors}
            if type_errors and typed == branches:
                reason = type_errors[0].message
        msg = [f"Failed: {data_path.name}", f"Reason: {reason}"]
        error_path = e.absolute_path if schema_path.name == "TownMap.schema.json" else e.path
        if error_path:
            msg.append(f"Location: {list(error_path)}")

        return False, "\n".join(msg)
    except SchemaError as e:
        return False, f"Schema Error in {schema_path.name}: {e.message}"
    except Unresolvable as e:
        return False, f"Schema Reference Error in {schema_path.name}: {e}"
    except (IOError, ValueError, RuntimeError, Json5Exception) as e:
        return False, f"Error: {data_path.name} - {e}"


def main():
    base = Path(__file__).parent.parent.parent
    schema_dir = base / "schema"
    edit_dir = base / "lib" / "edit"
    if not schema_dir.is_dir() or not edit_dir.is_dir():
        print(f"Error: Directory not found. schema: {schema_dir}, edit: {edit_dir}", file=sys.stderr)
        sys.exit(1)

    print(f"Hengband JSONC validation started! Loading schemas...")

    loaded_schemas, schema_map = load_all_schemas(schema_dir)
    registry = build_schema_registry(loaded_schemas)
    pairs = build_validation_pairs(edit_dir, schema_map, loaded_schemas)
    print(f"Validation target: {len(pairs)} files")

    success = 0
    for p in pairs:
        ok, message = validate_one(p, registry)
        print(message, file=sys.stdout if ok else sys.stderr)
        if ok:
            success += 1

    print()
    print(f"Finished! {success}/{len(pairs)} successful")
    sys.exit(0 if success == len(pairs) else 1)


if __name__ == "__main__":
    try:
        main()
    except Exception as e:
        print(f"Error - {e}", file=sys.stderr)
        sys.exit(1)
