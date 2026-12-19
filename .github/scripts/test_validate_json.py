"""CI の JSONC 検証入口と、スキーマの読み込みを確かめる。"""
import copy
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from jsonschema.validators import validator_for

from json_validation.loading import build_schema_registry, build_validation_pairs, load_all_schemas, load_jsonc
from json_validation_test_helper import validate_document
from validate_json import validate_one


class SchemaLoadingValidationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.schema_dir = Path(__file__).resolve().parents[2] / "schema"
        cls.loaded, cls.schema_map = load_all_schemas(cls.schema_dir)
        cls.registry = build_schema_registry(cls.loaded)

    def validate(self, cell, schema_name, registry=None, schema=None, data_updates=None):
        schema_path = self.schema_map[schema_name]
        data = {"version": 1, "legend": {"#": cell}}
        if schema_name == "Quest":
            data.update(id=1, name={"ja": "試験", "en": "Test"}, definition={"type": "KILL_ALL", "level": 1})
        if data_updates:
            data.update(data_updates)
        return validate_document(data, schema_path, schema if schema is not None else self.loaded[schema_path],
                                 registry if registry is not None else self.registry, filename="Test.jsonc")

    def test_shared_schema_is_not_a_data_schema(self):
        shared_path = self.schema_dir / "common/QuestGrid.schema.json"
        self.assertIn(shared_path, self.loaded)
        self.assertNotIn("QuestGrid", self.schema_map)
        with tempfile.TemporaryDirectory() as folder:
            edit_dir = Path(folder)
            (edit_dir / "QuestGrid.jsonc").write_text("{}", encoding="utf-8")
            with self.assertRaisesRegex(RuntimeError, "Missing schemas for: QuestGrid.jsonc"):
                build_validation_pairs(edit_dir, self.schema_map, self.loaded)

    def test_shared_schema_is_in_source_distribution(self):
        makefile = (self.schema_dir.parent / "Makefile.am").read_text(encoding="utf-8")
        schema_files = makefile.split("schema_files =", 1)[1].split("\n\n", 1)[0]
        extra_dist = makefile.split("EXTRA_DIST =", 1)[1].split("\n\n", 1)[0]
        shared_schemas = sorted((self.schema_dir / "common").glob("*.schema.json"))
        self.assertTrue(shared_schemas)
        for shared_schema in shared_schemas:
            with self.subTest(schema=shared_schema.name):
                self.assertIn(f"\tschema/common/{shared_schema.name} \\", schema_files)
        self.assertIn("$(schema_files)", extra_dist)

    def test_validate_one_loads_local_registry_when_not_supplied(self):
        schema_path = self.schema_map["QuestPreferences"]
        with tempfile.TemporaryDirectory() as folder:
            target = Path(folder) / "QuestPreferences.jsonc"
            target.write_text('{"version": 1, "legend": {"#": {"monster": {"cloneOf": 1}}}}', encoding="utf-8")
            ok, message = validate_one((target, schema_path, self.loaded[schema_path]))
            self.assertTrue(ok, message)

    def test_missing_resource_and_broken_pointer_fail_closed(self):
        shared_path = self.schema_dir / "common/QuestGrid.schema.json"
        registry = build_schema_registry({path: schema for path, schema in self.loaded.items() if path != shared_path})
        for schema_name in ("Quest", "QuestPreferences"):
            with self.subTest(schema=schema_name, error="missing resource"):
                ok, message = self.validate({}, schema_name, registry=registry)
                self.assertFalse(ok)
                self.assertIn("Schema Reference Error", message)
            schema = copy.deepcopy(self.loaded[self.schema_map[schema_name]])
            schema["properties"]["legend"]["additionalProperties"]["$ref"] = "common/QuestGrid.schema.json#/$defs/missing"
            with self.subTest(schema=schema_name, error="broken pointer"):
                ok, message = self.validate({}, schema_name, schema=schema)
                self.assertFalse(ok)
                self.assertIn("Schema Reference Error", message)

    def test_remote_reference_is_not_retrieved(self):
        schema = copy.deepcopy(self.loaded[self.schema_map["QuestPreferences"]])
        schema["properties"]["legend"]["additionalProperties"]["$ref"] = "https://example.invalid/grid.json"
        with patch("urllib.request.urlopen", side_effect=AssertionError("HTTP retrieval is forbidden")) as request:
            ok, message = self.validate({}, "QuestPreferences", schema=schema)
        self.assertFalse(ok)
        self.assertIn("Schema Reference Error", message)
        request.assert_not_called()

    def test_malformed_shared_schema_fails_loading(self):
        with tempfile.TemporaryDirectory() as folder:
            schema_dir = Path(folder)
            (schema_dir / "common").mkdir()
            (schema_dir / "common/Broken.schema.json").write_text('{"type": 1}', encoding="utf-8")
            with self.assertRaisesRegex(RuntimeError, "Error loading schema Broken.schema.json"):
                load_all_schemas(schema_dir)

    def test_boolean_schemas_keep_their_validation_contract(self):
        with tempfile.TemporaryDirectory() as folder:
            schema_dir = Path(folder)
            target = schema_dir / "Data.jsonc"
            target.write_text("{}", encoding="utf-8")
            for accepted in (True, False):
                with self.subTest(schema=accepted):
                    schema_path = schema_dir / "Data.schema.json"
                    schema_path.write_text(json.dumps(accepted), encoding="utf-8")
                    loaded, _ = load_all_schemas(schema_dir)
                    registry = build_schema_registry(loaded)
                    ok, message = validate_one((target, schema_path, loaded[schema_path]), registry)
                    self.assertEqual(ok, accepted, message)


class DefinitionVersionValidationTest(unittest.TestCase):
    """reader が読まない version もほかの定義と同じく 1 に限る。"""

    VERSION_KEYS = {
        "ArtifactDefinitions": "version",
        "BaseitemDefinitions": "version",
        "TerrainDefinitions": "version",
        "MonraceDefinitions": "versions",
        "MonsterMessages": "versions",
    }

    @classmethod
    def setUpClass(cls):
        cls.root = Path(__file__).resolve().parents[2]
        cls.loaded, cls.schema_map = load_all_schemas(cls.root / "schema")
        cls.registry = build_schema_registry(cls.loaded)

    def test_version_subschema_accepts_only_one(self):
        # 同梱のデータには 1.0 と書いたものもあり、JSON Schema の const は 1.0 を 1 と等しく扱う。
        for name, key in self.VERSION_KEYS.items():
            schema = self.loaded[self.schema_map[name]]["properties"][key]
            validator = validator_for(schema)(schema)
            for value, accepted in ((1, True), (1.0, True), (2, False), (0, False), (1.5, False), (True, False), ("1", False)):
                with self.subTest(name=name, value=value):
                    self.assertEqual(validator.is_valid(value), accepted)

    def test_bundled_document_with_another_version_is_rejected(self):
        for name, key in self.VERSION_KEYS.items():
            with self.subTest(name=name):
                document = load_jsonc(self.root / "lib/edit" / f"{name}.jsonc")
                document[key] = 2
                schema_path = self.schema_map[name]
                ok, message = validate_document(document, schema_path, self.loaded[schema_path], self.registry)
                self.assertFalse(ok, message)
                self.assertIn(f"Location: {[key]}", message)


if __name__ == "__main__":
    unittest.main()
