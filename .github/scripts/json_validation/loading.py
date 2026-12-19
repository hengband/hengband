"""JSONC とスキーマを読み、lib/edit の検証対象と対応付ける。"""

from pathlib import Path
from urllib.parse import urljoin

import pyjson5
from jsonschema import SchemaError
from jsonschema.validators import validator_for
from pyjson5 import Json5Exception
from referencing import Registry, Resource
from referencing.jsonschema import specification_with


def load_jsonc(file_path: Path) -> dict:
    with file_path.open(encoding='utf-8-sig') as f:
        return pyjson5.load(f)


def load_all_schemas(schema_dir: Path) -> tuple[dict[Path, dict], dict[str, Path]]:
    schema_map: dict[str, Path] = {}
    loaded: dict[Path, dict] = {}
    errors: list[str] = []
    for s in sorted(schema_dir.rglob("*.schema.json")):
        # Nested schemas provide shared definitions, not lib/edit data types.
        if s.parent == schema_dir:
            base_name = s.stem.removesuffix(".schema")
            schema_map[base_name] = s
        try:
            schema_obj = load_jsonc(s)
            validator_for(schema_obj).check_schema(schema_obj)
            loaded[s] = schema_obj
        except (IOError, ValueError, SchemaError, Json5Exception) as e:
            errors.append(f"Error loading schema {s.name}: {e}")

    if not errors:
        return loaded, schema_map

    error_messages = ["Error: Failed to load schemas:"]
    error_messages.extend([f"- {err}" for err in errors])
    raise RuntimeError("\n".join(error_messages))


def build_schema_registry(loaded_schemas: dict[Path, dict]) -> Registry:
    """Register local schemas only; unresolved references must never use HTTP."""
    resources = []
    for path, schema in loaded_schemas.items():
        uri = path.resolve().as_uri()
        # Existing schemas have relative IDs (some end in .jsonc). Give each
        # resource an absolute base while retaining those IDs as local aliases.
        absolute_schema = schema if isinstance(schema, bool) else {**schema, "$id": urljoin(uri, schema.get("$id", uri))}
        specification = specification_with(validator_for(schema).META_SCHEMA["$id"])
        resource = Resource.from_contents(absolute_schema, default_specification=specification)
        resources.append((uri, resource))
        if not isinstance(absolute_schema, bool):
            resources.append((absolute_schema["$id"], resource))
    return Registry().with_resources(resources)


def build_validation_pairs(edit_dir: Path, schema_map: dict[str, Path], loaded_schemas: dict[Path, dict]) -> list[tuple[Path, Path, dict]]:
    pairs = []
    missing = []

    for data_file in sorted(edit_dir.glob("*.jsonc")):
        base_name = data_file.stem
        schema_file = schema_map.get(base_name)
        if not schema_file:
            missing.append(data_file.name)
            continue

        pairs.append((data_file, schema_file, loaded_schemas[schema_file]))

    # Per-quest files live one directory down and all share the single "Quest" schema.
    quests_dir = edit_dir / "quests"
    if quests_dir.is_dir():
        quest_schema_file = schema_map.get("Quest")
        if not quest_schema_file:
            raise RuntimeError("Missing schema: Quest.schema.json (required for lib/edit/quests/*.jsonc)")

        for data_file in sorted(quests_dir.glob("*.jsonc")):
            pairs.append((data_file, quest_schema_file, loaded_schemas[quest_schema_file]))

    # Town maps share one schema and live one directory down.
    towns_dir = edit_dir / "towns"
    if towns_dir.is_dir():
        town_map_schema_file = schema_map.get("TownMap")
        if not town_map_schema_file:
            raise RuntimeError("Missing schema: TownMap.schema.json (required for lib/edit/towns/*.jsonc)")

        for data_file in sorted(towns_dir.glob("*.jsonc")):
            pairs.append((data_file, town_map_schema_file, loaded_schemas[town_map_schema_file]))

    if missing:
        raise RuntimeError(f"Missing schemas for: {', '.join(missing)}")

    return pairs
