"""Regression tests for the actual JSONC validation entry point used in CI."""
import copy
import json
import re
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from json_validation_test_helper import baseitem_id_schema_maximum, validate_document
from jsonschema import ValidationError
from jsonschema.validators import validator_for
from json_validation.cpp_source import REPOSITORY_ROOT, load_cpp_constant, load_magic_realm_count
from json_validation.loading import build_schema_registry, build_validation_pairs, load_all_schemas, load_jsonc
from json_validation.map_symbols import is_fixed_map_symbol, is_town_map_symbol
from json_validation.quests import validate_quest_layout_semantics, validate_quest_semantics
from json_validation.towns import (BUILDING_MEMBERSHIP_FIELD_MAXIMUMS, validate_town_map_semantics,
                                   validate_town_preferences_semantics)
from json_validation.vaults import validate_vault_semantics
from json_validation.wilderness import validate_wilderness_semantics
from validate_json import validate_one

# 町のマップの地物の記号が不正な時の文言。':' '/' '\' も印字できる1文字なので、使えない記号を挙げる。
TOWN_FEATURE_SYMBOL_MESSAGE = "feature symbol must be exactly one printable ASCII character other than ':', '/' and '\\'"


class QuestGridValidationTest(unittest.TestCase):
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

    def test_quest_start_requires_a_map(self):
        ok, message = self.validate({}, "Quest", data_updates={"startVariants": []})
        self.assertTrue(ok, message)
        for field in ("start", "startVariants"):
            start = {"y": 0, "x": 0}
            value = start if field == "start" else [start]
            for maps, expected in (({}, False), ({"map": ["."]}, True), ({"mapVariants": [["."], ["."]]}, True)):
                with self.subTest(field=field, maps=maps):
                    ok, message = self.validate({}, "Quest", data_updates={field: value, **maps})
                    self.assertEqual(ok, expected, message)

    def test_integral_floats_are_rejected(self):
        cases = (
            ("QuestPreferences", {"monster": 5.0}, None, ["legend", "#", "monster"]),
            ("Quest", {"monster": {"random": True, "oodLevel": 2.0}}, None, ["legend", "#", "monster", "oodLevel"]),
            ("Quest", {"special": 1.0}, None, ["legend", "#", "special"]),
            ("Quest", {}, {"definition": {"type": "KILL_ALL", "level": 5.0}}, ["definition", "level"]),
            ("Quest", {}, {"definition": {"type": "KILL_ALL", "level": 1, "reward": {"artifacts": [1, 2.0]}}},
             ["definition", "reward", "artifacts", 1]),
            ("Quest", {}, {"map": ["..."], "startVariants": [{"leavingQuest": 6.0, "y": 0, "x": 0}, {"y": 0, "x": 1}]},
             ["startVariants", 0, "leavingQuest"]),
        )
        for schema_name, cell, updates, path in cases:
            with self.subTest(schema=schema_name, path=path):
                ok, message = self.validate(cell, schema_name, data_updates=updates)
                self.assertFalse(ok, message)
                self.assertIn("expected an integer JSON value", message)
                self.assertIn(f"Location: {path}", message)
        for schema_name in ("Quest", "QuestPreferences"):
            with self.subTest(schema=schema_name, value="integer"):
                ok, message = self.validate({"monster": 5, "special": 1}, schema_name)
                self.assertTrue(ok, message)

    def test_object_branch_failure_does_not_report_type_error(self):
        for schema_name in ("Quest", "QuestPreferences"):
            with self.subTest(schema=schema_name):
                ok, message = self.validate({"monster": {"random": True, "bogus": 1}}, schema_name)
                self.assertFalse(ok, message)
                self.assertIn("is not valid under any of the given schemas", message)
                self.assertNotIn("is not of type", message)
                self.assertIn("Location: ['legend', '#', 'monster']", message)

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

    def test_shared_grid_contract(self):
        cases = (
            ({}, True),
            ({"terrain": "*", "caveInfo": ["GLOW", "MARK"], "special": -1}, True),
            ({"monster": 1, "artifact": 1, "trap": "TRAP_PIT"}, True),
            ({"object": 42, "ego": 65}, True),
            ({"object": 42, "ego": {"random": True}}, True),
            ({"monster": {"random": True, "oodLevel": 0}, "object": {"random": True, "oodLevel": 0},
              "artifact": {"random": True, "id": 1}, "trap": {"random": True}}, True),
            ({"monster": {"cloneOf": 1}, "object": {"questReward": True}, "artifact": {"questReward": True}}, True),
            ({"terrain": 1}, False),
            ({"caveInfo": ["GLOW", "GLOW"]}, False),
            ({"caveInfo": ["UNKNOWN"]}, False),
            ({"special": "1"}, False),
            ({"unknown": 1}, False),
        )
        invalid_specs = (0, -1, False, "1", {}, {"random": False}, {"random": True, "unknown": 1})
        for field in ("monster", "object", "ego", "artifact"):
            cases += tuple(({field: value}, False) for value in invalid_specs)
        cases += (({"trap": {}}, False), ({"trap": {"random": False}}, False),
                  ({"monster": {"random": True, "oodLevel": -1}}, False),
                  ({"object": {"random": True, "oodLevel": -1}}, False),
                  ({"monster": {"cloneOf": 0}}, False),
                  ({"ego": {"random": True, "id": 0}}, False),
                  ({"ego": {"random": True, "id": 65}}, False),
                  ({"ego": {"random": False, "id": 65}}, False),
                  ({"ego": {"id": 65}}, False),
                  ({"artifact": {"random": True, "id": 0}}, False))
        for schema_name in ("Quest", "QuestPreferences"):
            # Recreate the former inlined graph and compare acceptance as well
            # as explicit boundaries. Internal refs must keep the shared base.
            inlined_schema = copy.deepcopy(self.loaded[self.schema_map[schema_name]])
            shared_defs = self.loaded[self.schema_dir / "common/QuestGrid.schema.json"]["$defs"]
            inlined_schema.setdefault("$defs", {}).update(shared_defs)
            inlined_schema["properties"]["legend"]["additionalProperties"]["$ref"] = "#/$defs/gridDefinition"
            for cell, valid in cases:
                with self.subTest(schema=schema_name, cell=cell):
                    ok, message = self.validate(cell, schema_name)
                    self.assertEqual(ok, valid, message)
                    old_ok, old_message = self.validate(cell, schema_name, schema=inlined_schema)
                    self.assertEqual(old_ok, ok, old_message)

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


class BaseitemValidationTest(unittest.TestCase):
    def test_id_boundary_matches_reader_and_short_storage(self):
        # BaseitemReader と同じく、IDを扱う型(short)の上限−1までを受け付ける。
        maximum = baseitem_id_schema_maximum()
        root = Path(__file__).resolve().parents[2]
        schema_path = root / "schema/BaseitemDefinitions.schema.json"
        schema = load_jsonc(schema_path)
        example = load_jsonc(root / "lib/edit/BaseitemDefinitions.jsonc")["baseitems"][-1]
        with tempfile.TemporaryDirectory() as folder:
            target = Path(folder) / "BaseitemDefinitions.jsonc"
            for item_id, accepted in ((9999, True), (maximum, True), (maximum + 1, False)):
                with self.subTest(item_id=item_id):
                    target.write_text(json.dumps({"version": 1, "baseitems": [{**example, "id": item_id}]}), encoding="utf-8")
                    ok, message = validate_one((target, schema_path, schema))
                    self.assertEqual(ok, accepted, message)


class VaultValidationTest(unittest.TestCase):
    def setUp(self):
        self.schema_path = Path(__file__).resolve().parents[2] / "schema/VaultDefinitions.schema.json"
        self.schema = load_jsonc(self.schema_path)
        self.record = {
            "id": 0, "name": "Test", "type": 7, "rating": 5,
            "height": 1, "width": 3, "layout": [" % "],
        }

    def validate(self, data):
        """実際の一時JSONファイルでschemaと意味検証を行う。"""
        return validate_document(data, self.schema_path, self.schema, filename="VaultDefinitions.jsonc")

    def test_valid_sparse_ids_and_spaces(self):
        second = {**self.record, "id": 3}
        ok, message = self.validate({"vaults": [self.record, second]})
        self.assertTrue(ok, message)

    def test_id_upper_bound(self):
        # schema の上限と C++ の定数を照合するため、ID の上限はソースから読む。
        maximum = load_cpp_constant(REPOSITORY_ROOT / "src/definitions-reader/definitions-reader-util.h", "MAX_VAULT_ID")
        for value, accepted in ((maximum, True), (maximum + 1, False)):
            with self.subTest(value=value):
                record = {**self.record, "id": value}
                ok, message = self.validate({"vaults": [record]})
                self.assertEqual(ok, accepted, message)

    def test_invalid_roots(self):
        for root in (None, [], {}, {"vaults": None}, {"vaults": {}}, {"vaults": []}):
            with self.subTest(root=root):
                self.assertFalse(self.validate(root)[0])

    def test_duplicate_and_descending_ids(self):
        for ids in ((0, 0), (2, 1)):
            with self.subTest(ids=ids):
                records = [{**self.record, "id": index} for index in ids]
                ok, message = self.validate({"vaults": records})
                self.assertFalse(ok)
                self.assertIn("increasing order", message)
                self.assertIn("['vaults', 1, 'id']", message)

    def test_layout_dimensions(self):
        for layout, reason in (([" % ", " % "], "row count"), (["%"], "row byte length"), (["%%%%"], "row byte length")):
            with self.subTest(layout=layout):
                record = {**self.record, "layout": layout}
                ok, message = self.validate({"vaults": [record]})
                self.assertFalse(ok)
                self.assertIn(reason, message)
                self.assertIn("['vaults', 0, 'layout'", message)

    def test_non_ascii_and_control_characters(self):
        for row in ("%\n", "\u00e9% ", "%\t ", "%\x00 "):
            with self.subTest(row=row):
                record = {**self.record, "layout": [row]}
                self.assertFalse(self.validate({"vaults": [record]})[0])

    def test_integer_representation_matches_reader(self):
        for field in ("id", "type", "rating", "height", "width"):
            with self.subTest(field=field):
                record = copy.deepcopy(self.record)
                record[field] = float(record[field])
                ok, message = self.validate({"vaults": [record]})
                self.assertFalse(ok)
                self.assertIn("integer JSON value", message)

    def test_other_schemas_do_not_require_vault_fields(self):
        with tempfile.TemporaryDirectory() as folder:
            target = Path(folder) / "Other.jsonc"
            target.write_text('{"items": []}', encoding="utf-8")
            schema = {"type": "object", "properties": {"items": {"type": "array"}}}
            ok, message = validate_one((target, Path("Other.schema.json"), schema))
            self.assertTrue(ok, message)


class EgoValidationTest(unittest.TestCase):
    def setUp(self):
        """整数百分率形式の正常なエゴと実際のスキーマを各テスト用に用意する。"""
        self.schema_path = Path(__file__).resolve().parents[2] / "schema/EgoDefinitions.schema.json"
        self.schema = load_jsonc(self.schema_path)
        self.record = {
            "id": 4,
            "name": {"ja": "試験の", "en": "of Testing"},
            "slot": 31,
            "rating": 10,
            "level": 0,
            "rarity": 20,
            "cost": 1000,
            "maximum_bonuses": {"to_hit": 1, "to_damage": 2, "to_ac": 3, "pval": 4},
            "flags": ["STR"],
            "extra_flags": [{"chance": 33, "flags": ["RES_FIRE"]}],
        }

    def validate(self, data):
        """同梱スキーマとエゴ用の意味検証を同じ入口から実行する。"""
        return validate_document(data, self.schema_path, self.schema, filename="EgoDefinitions.jsonc")

    def test_valid_sparse_ids(self):
        """保存範囲内の飛び飛びのIDを受理することを確認する。"""
        second = {**self.record, "id": 8}
        ok, message = self.validate({"version": 2, "egos": [self.record, second]})
        self.assertTrue(ok, message)

    def test_duplicate_ids(self):
        """同じIDが複数回定義された文書を拒否することを確認する。"""
        records = [self.record, {**self.record}]
        ok, message = self.validate({"version": 2, "egos": records})
        self.assertFalse(ok)
        self.assertIn("unique", message)

    def test_descending_ids_are_supported(self):
        """IDの順序は昇順に限定しないことを確認する。"""
        records = [{**self.record, "id": ego_id} for ego_id in (8, 4)]
        ok, message = self.validate({"version": 2, "egos": records})
        self.assertTrue(ok, message)

    def test_integer_representation_matches_reader(self):
        """整数値に見える浮動小数点もreaderと同様に拒否する。"""
        for field in ("id", "slot", "rating", "level", "rarity", "cost"):
            with self.subTest(field=field):
                record = copy.deepcopy(self.record)
                record[field] = float(record[field])
                ok, message = self.validate({"version": 2, "egos": [record]})
                self.assertFalse(ok)
                self.assertIn("integer JSON value", message)

    def test_rarity_matches_byte_storage(self):
        """rarityのbyte上限を受理し、その直外を拒否する。"""
        record = {**self.record, "rarity": 255}
        ok, message = self.validate({"version": 2, "egos": [record]})
        self.assertTrue(ok, message)
        record["rarity"] = 256
        ok, message = self.validate({"version": 2, "egos": [record]})
        self.assertFalse(ok)

    def test_level_is_limited_to_the_deepest_reachable_floor(self):
        """levelは発動の基本難易度で、ベースアイテム・アーティファクトのlevelと同じ127までを受理し、その直外を拒否する。"""
        record = {**self.record, "level": 127}
        ok, message = self.validate({"version": 2, "egos": [record]})
        self.assertTrue(ok, message)
        record["level"] = 128
        ok, message = self.validate({"version": 2, "egos": [record]})
        self.assertFalse(ok)

    def test_known_runtime_tokens_are_accepted_by_ci(self):
        """製品が解釈できる発動・能力・生成フラグをCIでも受理する。"""
        record = copy.deepcopy(self.record)
        record["activation"] = "SUNLIGHT"
        record["flags"] = ["RES_FIRE", "CURSED"]
        record["extra_flags"][0]["flags"] = ["RES_COLD", "HEAVY_CURSE"]
        ok, message = self.validate({"version": 2, "egos": [record]})
        self.assertTrue(ok, message)

    def test_duplicate_flags_are_rejected_by_ci(self):
        """通常能力と追加能力のそれぞれで重複フラグを拒否する。"""
        for path in (("flags",), ("extra_flags", 0, "flags")):
            with self.subTest(path=path):
                record = copy.deepcopy(self.record)
                target = record
                for part in path[:-1]:
                    target = target[part]
                target[path[-1]] = ["RES_FIRE", "RES_FIRE"]
                ok, message = self.validate({"version": 2, "egos": [record]})
                self.assertFalse(ok)
                self.assertIn("non-unique", message)

    def test_unknown_runtime_tokens_are_rejected_by_ci(self):
        """発動・通常能力・追加能力の未知のトークンを拒否する。"""
        for path, value in (
            (("activation",), "UNKNOWN"),
            (("flags", 0), "UNKNOWN"),
            (("extra_flags", 0, "flags", 0), "UNKNOWN"),
        ):
            with self.subTest(path=path):
                record = copy.deepcopy(self.record)
                target = record
                for part in path[:-1]:
                    target = target[part]
                target[path[-1]] = value
                ok, message = self.validate({"version": 2, "egos": [record]})
                self.assertFalse(ok)
                self.assertIn("unknown", message)

    def test_nested_integer_representation_matches_reader(self):
        """ボーナスと確率にも厳密な整数表現を要求する。"""
        for path in (
            ("base_bonuses", "to_hit"),
            ("maximum_bonuses", "pval"),
            ("extra_flags", 0, "chance"),
        ):
            with self.subTest(path=path):
                record = copy.deepcopy(self.record)
                record.setdefault("base_bonuses", {"to_hit": 1, "to_damage": 2, "to_ac": 3})
                target = record
                for part in path[:-1]:
                    target = target[part]
                target[path[-1]] = float(target[path[-1]])
                ok, message = self.validate({"version": 2, "egos": [record]})
                self.assertFalse(ok)

    def test_extra_percentage_endpoints(self):
        """0%・100%と中間の整数百分率を受理する。"""
        for chance in (0, 1, 33, 99, 100):
            with self.subTest(chance=chance):
                record = copy.deepcopy(self.record)
                record["extra_flags"][0]["chance"] = chance
                ok, message = self.validate({"version": 2, "egos": [record]})
                self.assertTrue(ok, message)

    def test_extra_percentage_rejects_invalid_values_and_legacy_formats(self):
        """範囲外・非整数・欠落と、旧分数形式・新旧混在を拒否する。"""
        extras = [{"chance": chance, "flags": ["RES_FIRE"]}
                  for chance in (-1, 101, 2**64 - 1, 33.0, False, None)]
        extras += [{"flags": ["RES_FIRE"]},
                   {"numerator": 1, "denominator": 3, "flags": ["RES_FIRE"]},
                   {"chance": 33, "numerator": 1, "denominator": 3, "flags": ["RES_FIRE"]}]
        for extra in extras:
            with self.subTest(extra=extra):
                record = {**self.record, "extra_flags": [extra]}
                ok, message = self.validate({"version": 2, "egos": [record]})
                self.assertFalse(ok, message)

    def test_percent_format_requires_integer_version_two(self):
        """versionは整数2のみとし、欠落や別の型・値を拒否する。"""
        for version in (1, 3, 2.0, True, None, "2"):
            with self.subTest(version=version):
                self.assertFalse(self.validate({"version": version, "egos": [self.record]})[0])
        self.assertFalse(self.validate({"egos": [self.record]})[0])

    def test_id_save_format_and_equipment_slot_domains(self):
        """保存可能なIDと弾薬・装備slotの境界を確認する。"""
        for field, valid, invalid in (("id", (1, 255), (0, 256, 32767)),
                                      ("slot", range(23, 36), (0, 22, 36, 255))):
            for expected, values in ((True, valid), (False, invalid)):
                for value in values:
                    with self.subTest(field=field, value=value):
                        ok, message = self.validate({"version": 2, "egos": [{**self.record, field: value}]})
                        self.assertEqual(ok, expected, message)

    def test_every_remaining_numeric_domain_boundary(self):
        """残る全スカラーと7種類の符号付きボーナスの境界・直外を確認する。"""
        domains = [(field, 0, {"rating": 100, "level": 127, "rarity": 255, "cost": 67108863}[field])
                   for field in ("rating", "level", "rarity", "cost")]
        domains += [(group + "." + field, -32768, 32767)
                    for group, fields in (("base_bonuses", ("to_hit", "to_damage", "to_ac")),
                                          ("maximum_bonuses", ("to_hit", "to_damage", "to_ac", "pval")))
                    for field in fields]
        for field, low, high in domains:
            for value in (low - 1, low, high, high + 1):
                with self.subTest(field=field, value=value):
                    record = copy.deepcopy(self.record)
                    record["base_bonuses"] = {"to_hit": 0, "to_damage": 0, "to_ac": 0}
                    target = record
                    parts = field.split(".")
                    for part in parts[:-1]:
                        target = target[part]
                    target[parts[-1]] = value
                    ok, message = self.validate({"version": 2, "egos": [record]})
                    self.assertEqual(ok, low <= value <= high, message)


class WildernessValidationTest(unittest.TestCase):
    def setUp(self):
        self.schema_path = Path(__file__).resolve().parents[2] / "schema/WildernessDefinition.schema.json"
        self.schema = load_jsonc(self.schema_path)
        self.data = {
            "version": 1,
            "width": 3,
            "height": 3,
            # 初期化は町1〜5の名前と町1の別名を求める。
            "towns": [{"id": 1, "name": {"ja": "街", "en": "Town"}, "alias": {"ja": "街", "en": "Town"}}]
            + [{"id": town_id, "name": {"ja": "街", "en": "Town"}} for town_id in range(2, 6)],
            "maps": {
                "normal": {
                    "letters": [
                        {"symbol": "#", "terrain": 0},
                        {"symbol": "1", "terrain": 1, "level": {"ja": 30, "en": 20}, "town": 1},
                    ],
                    "layout": ["###", "#1#", "###"],
                    "starting_position": {"x": 1, "y": 1},
                },
                "compact": {
                    "letters": [{"symbol": "#", "terrain": 0}],
                    "layout": ["###", "###", "###"],
                    "starting_position": {"x": 1, "y": 1},
                },
            },
        }

    def validate(self, data):
        return validate_document(data, self.schema_path, self.schema, filename="WildernessDefinition.jsonc")

    def sized(self, width, height):
        data = copy.deepcopy(self.data)
        data["width"] = width
        data["height"] = height
        rows = ["#" * width for _ in range(height)]
        rows[1] = "#1" + "#" * (width - 2)
        data["maps"]["normal"]["layout"] = rows
        return data

    def test_valid_localized_level_and_compact_map(self):
        ok, message = self.validate(self.data)
        self.assertTrue(ok, message)

    def test_duplicate_town_ids_and_symbols(self):
        duplicate_town = copy.deepcopy(self.data)
        duplicate_town["towns"].append(copy.deepcopy(duplicate_town["towns"][0]))
        self.assertFalse(self.validate(duplicate_town)[0])

        duplicate_symbol = copy.deepcopy(self.data)
        duplicate_symbol["maps"]["normal"]["letters"].append({"symbol": "#", "terrain": 0})
        self.assertFalse(self.validate(duplicate_symbol)[0])

    def test_undefined_town_references(self):
        for map_name in ("normal", "compact"):
            with self.subTest(map_name=map_name):
                data = copy.deepcopy(self.data)
                # 町1〜5は定義済みなので、上限内で未定義の町6を参照する。
                data["maps"][map_name]["letters"][0]["town"] = 6
                ok, message = self.validate(data)
                self.assertFalse(ok)
                self.assertIn("undefined town ID", message)

    def test_normal_dimensions_and_defined_symbols(self):
        short_row = copy.deepcopy(self.data)
        short_row["maps"]["normal"]["layout"][1] = "##"
        self.assertFalse(self.validate(short_row)[0])

        undefined_symbol = copy.deepcopy(self.data)
        undefined_symbol["maps"]["normal"]["layout"][1] = "#.#"
        self.assertFalse(self.validate(undefined_symbol)[0])

    def test_starting_position_is_inside_layout(self):
        # 配置図を1列にし、端を除いた内側の範囲のまま配置図の外になる開始位置を与える。
        # 通常の地図は配置図の幅が荒野の幅と一致する必要があるため、縮小の地図で確かめる。
        outside = copy.deepcopy(self.data)
        outside["maps"]["compact"]["layout"] = ["#", "#", "#"]
        outside["maps"]["compact"]["starting_position"] = {"x": 1, "y": 1}
        ok, message = self.validate(outside)
        self.assertFalse(ok, message)
        self.assertIn("starting position must be within the map layout", message)

    def test_starting_position_is_not_on_the_edge(self):
        for map_name in ("normal", "compact"):
            for axis in ("x", "y"):
                with self.subTest(map_name=map_name, axis=axis):
                    data = copy.deepcopy(self.data)
                    data["maps"][map_name]["starting_position"][axis] = 2
                    ok, message = self.validate(data)
                    self.assertFalse(ok, message)
                    self.assertIn("must not be on the wilderness edge", message)

    def test_dimension_limits_match_floor_size(self):
        header = (Path(__file__).resolve().parents[2] / "src/floor/floor-base-definitions.h").read_text(encoding="utf-8")
        limits = {name: int(value) for name, value in re.findall(r"constexpr int (MAX_HGT|MAX_WID) = (\d+);", header)}
        self.assertEqual(self.schema["properties"]["width"]["maximum"], limits["MAX_WID"])
        self.assertEqual(self.schema["properties"]["height"]["maximum"], limits["MAX_HGT"])

    def test_dimensions_fit_the_floor(self):
        for width, height in ((3, 3), (198, 66)):
            with self.subTest(width=width, height=height):
                ok, message = self.validate(self.sized(width, height))
                self.assertTrue(ok, message)
        for width, height, field in ((199, 66, "width"), (198, 67, "height"), (2, 3, "width"), (3, 2, "height")):
            with self.subTest(width=width, height=height):
                ok, message = self.validate(self.sized(width, height))
                self.assertFalse(ok, message)
                self.assertIn(f"Location: ['{field}']", message)

    def test_integer_representation_matches_reader(self):
        for field in ("width", "height"):
            with self.subTest(field=field):
                data = copy.deepcopy(self.data)
                data[field] = float(data[field])
                self.assertFalse(self.validate(data)[0])


class TownPreferencesValidationTest(unittest.TestCase):
    def setUp(self):
        self.schema_path = Path(__file__).resolve().parents[2] / "schema/TownPreferences.schema.json"
        self.schema = load_jsonc(self.schema_path)

    def validate(self, data):
        return validate_document(data, self.schema_path, self.schema, filename="TownPreferences.jsonc")

    def test_reader_integer_types(self):
        data = {"version": 1, "legend": {">": {"terrain": "ENTRANCE", "caveInfo": ["MARK"], "special": 2}}}
        self.assertTrue(self.validate(data)[0])

        for field, value in (("version", 1.0), ("special", 2.0)):
            with self.subTest(field=field):
                invalid = copy.deepcopy(data)
                if field == "version":
                    invalid["version"] = value
                else:
                    invalid["legend"][">"]["special"] = value
                ok, message = self.validate(invalid)
                self.assertFalse(ok)
                self.assertIn("integer JSON value", message)

    def test_legend_symbol_rejects_trailing_newline(self):
        data = {"version": 1, "legend": {"a\n": {"terrain": "ENTRANCE", "caveInfo": ["MARK"]}}}
        ok, message = self.validate(data)
        self.assertFalse(ok, message)
        self.assertIn("['legend']", message)
        # schema の長さの制約が弾く。意味検証も同じ値を保険として拒否する。
        with self.assertRaisesRegex(ValidationError, "legend symbol must be exactly one printable ASCII character"):
            validate_town_preferences_semantics(data, self.schema_path)

    def test_legend_symbol_follows_town_map_symbol_rule(self):
        # TownPreferencesReader は TownMapReader の地物の記号と同じく、空白を含む固定マップの記号のうち : / \ を除いたものを受け付ける。
        for symbol, accepted in ((" ", True), ("!", True), ("~", True), (":", False), ("/", False), ("\\", False),
                                 ("\x1f", False), ("\x7f", False), ("é", False)):
            with self.subTest(symbol=symbol):
                data = {"version": 1, "legend": {symbol: {"terrain": "ENTRANCE", "caveInfo": ["MARK"]}}}
                ok, message = self.validate(data)
                self.assertEqual(ok, accepted, message)
                if accepted:
                    validate_town_preferences_semantics(data, self.schema_path)
                else:
                    self.assertIn("['legend']", message)
                    # schema を通さない意味検証だけでも同じ記号を拒否する。
                    with self.assertRaisesRegex(ValidationError, "legend symbol"):
                        validate_town_preferences_semantics(data, self.schema_path)

    def test_terrain_tags_match_runtime_definitions(self):
        for terrain, valid in (("ENTRANCE", True), ("*", True), ("NOT_A_TERRAIN", False)):
            with self.subTest(terrain=terrain):
                data = {"version": 1, "legend": {">": {"terrain": terrain, "caveInfo": ["MARK"]}}}
                ok, message = self.validate(data)
                self.assertEqual(ok, valid, message)
                if not valid:
                    self.assertIn("unknown terrain tag", message)
                    self.assertIn("['legend', '>', 'terrain']", message)


class TownDefinitionListValidationTest(unittest.TestCase):
    def setUp(self):
        self.schema_path = Path(__file__).resolve().parents[2] / "schema/TownDefinitionList.schema.json"
        self.schema = load_jsonc(self.schema_path)
        self.data = {
            "version": 1,
            "towns": {
                "1": {
                    "lite": "towns/01_Outpost_Lite.jsonc",
                    "normal": "towns/01_Outpost_Full.jsonc",
                    "none": "towns/01_Outpost_OnlyAngband.jsonc",
                },
                "2": "towns/02_Telmora.jsonc",
                # 同梱の荒野の町（1〜5）はすべて一覧に要る。
                "3": "towns/03_Morivant.jsonc",
                "4": "towns/04_Angwil.jsonc",
                "5": "towns/05_Zul.jsonc",
            },
        }

    def validate(self, data):
        return validate_document(data, self.schema_path, self.schema, filename="TownDefinitionList.jsonc")

    def test_valid_map_variants(self):
        ok, message = self.validate(self.data)
        self.assertTrue(ok, message)

    def test_missing_or_unknown_map_file(self):
        for town, mode in (("1", "lite"), ("2", None)):
            with self.subTest(town=town, mode=mode):
                invalid = copy.deepcopy(self.data)
                if mode:
                    invalid["towns"][town][mode] = "towns/Missing.jsonc"
                else:
                    invalid["towns"][town] = "towns/Missing.jsonc"
                ok, message = self.validate(invalid)
                self.assertFalse(ok)
                self.assertIn("town map file does not exist", message)

    def test_object_branch_missing_modes_does_not_report_type_error(self):
        invalid = copy.deepcopy(self.data)
        invalid["towns"]["2"] = {"lite": "towns/a.jsonc"}
        ok, message = self.validate(invalid)
        self.assertFalse(ok, message)
        self.assertIn("is not valid under any of the given schemas", message)
        self.assertNotIn("is not of type", message)
        self.assertIn("Location: ['towns', '2']", message)

    def test_invalid_map_mode_and_path(self):
        for replacement in ({"normal": "towns/01_Outpost_Full.txt"}, "../outside.txt"):
            with self.subTest(replacement=replacement):
                invalid = copy.deepcopy(self.data)
                invalid["towns"]["1"] = replacement
                self.assertFalse(self.validate(invalid)[0])

    def test_reader_integer_version(self):
        invalid = copy.deepcopy(self.data)
        invalid["version"] = 1.0
        ok, message = self.validate(invalid)
        self.assertFalse(ok)
        self.assertIn("integer JSON value", message)


class TownMapValidationTest(unittest.TestCase):
    def setUp(self):
        self.schema_path = Path(__file__).resolve().parents[2] / "schema/TownMap.schema.json"
        self.schema = load_jsonc(self.schema_path)
        self.data = {
            "version": 3,
            "featureRules": [
                {
                    "when": "[EQU $QUEST1 1]",
                    "symbol": "#",
                    "definition": {
                        "terrain": "PERMANENT",
                        "caveInfo": ["MARK", "GLOW"],
                        "trap": "NONE",
                        "special": 0,
                    },
                }
            ],
            "mapVariants": [{"rows": ["###", "#.#", "###"]}],
            "buildingRules": [{"index": 0, "locale": "en", "command": "N", "fields": ["Store", "Owner", "Human"]}],
            "startingPositions": [{"y": 1, "x": 1}],
        }

    def validate(self, data):
        return validate_document(data, self.schema_path, self.schema, filename="TestTown.jsonc")

    def test_valid_map_and_start(self):
        ok, message = self.validate(self.data)
        self.assertTrue(ok, message)

    def test_optional_ego_and_positive_byte_ids(self):
        # 固定の装備品に、定義済みのよいエゴかランダムエゴを指定する。
        for token in (65, {"random": True}):
            with self.subTest(token=token):
                data = copy.deepcopy(self.data)
                data["featureRules"][0]["definition"]["ego"] = token
                data["featureRules"][0]["definition"]["object"] = 42
                ok, message = self.validate(data)
                self.assertTrue(ok, message)
        for token in ("0", "-0", "0000", "256", "-1", "-2147483648", "*0", "*256", "*-1", "**", "+1", "*+1", "!", "c1", None, 0, 256, -1, {"random": True, "id": 1}):
            with self.subTest(token=token):
                data = copy.deepcopy(self.data)
                data["featureRules"][0]["when"] = "0"
                data["featureRules"][0]["definition"]["ego"] = token
                ok, message = self.validate(data)
                self.assertFalse(ok, message)

    def test_ego_validation_ignores_when_and_rejects_unplaced_objects(self):
        for cell in (
            {"object": 42, "ego": 1}, {"object": 42, "ego": 102}, {"ego": 65},
            {"object": {"random": True}, "ego": 65},
            {"object": {"questReward": True}, "ego": 65},
        ):
            with self.subTest(cell=cell):
                data = copy.deepcopy(self.data)
                data["featureRules"][0]["when"] = "0"
                data["featureRules"][0]["definition"].update(cell)
                ok, message = self.validate(data)
                self.assertFalse(ok, message)
                self.assertIn("ego", message)

    def test_v3_constraints_and_positions(self):
        cases = (
            ("caveInfo", 3), ("caveInfo", ["MARK", "MARK"]), ("caveInfo", ["UNKNOWN"]),
            ("trap", "*"), ("trap", ""), ("terrain", ""), ("unknown", 1),
            ("monster", {}), ("monster", {"oodLevel": 1}),
            ("monster", {"random": False}), ("monster", {"random": True, "cloneOf": 1}),
            ("object", {"questReward": False}), ("ego", {"random": True, "id": 1}),
            ("object", 0), ("artifact", 32768), ("special", -32769),
        )
        for field, value in cases:
            with self.subTest(field=field, value=value):
                data = copy.deepcopy(self.data)
                data["featureRules"][0]["definition"][field] = value
                ok, message = self.validate(data)
                self.assertFalse(ok, message)
                self.assertIn("['featureRules', 0, 'definition'", message)

    def test_all_fields_optional_and_common_modes(self):
        for definition in ({}, {"monster": {"cloneOf": 32767}},
                           {"object": {"random": True, "oodLevel": 0}},
                           {"artifact": {"random": True, "id": 32767}},
                           {"trap": {"random": True}},
                           {"object": {"questReward": True}, "artifact": {"questReward": True}}):
            data = copy.deepcopy(self.data)
            data["featureRules"][0]["definition"] = definition
            ok, message = self.validate(data)
            self.assertTrue(ok, message)

    def test_only_integer_version_three(self):
        for version in (2, 4, 3.0, True, None, "3"):
            data = copy.deepcopy(self.data)
            data["version"] = version
            self.assertFalse(self.validate(data)[0])
        data = copy.deepcopy(self.data)
        del data["version"]
        self.assertFalse(self.validate(data)[0])

    def test_start_must_be_inside_layout(self):
        invalid = copy.deepcopy(self.data)
        invalid["startingPositions"][0] = {"y": 3, "x": 1}
        ok, message = self.validate(invalid)
        self.assertFalse(ok)
        self.assertIn("starting position must be within every map variant", message)

    def test_rows_must_have_equal_widths(self):
        invalid = copy.deepcopy(self.data)
        invalid["mapVariants"][0]["rows"][1] = "##"
        ok, message = self.validate(invalid)
        self.assertFalse(ok)
        self.assertIn("map rows must have equal widths", message)

    def test_map_must_fit_runtime_height_limit(self):
        invalid = copy.deepcopy(self.data)
        invalid["mapVariants"][0]["rows"] = ["###"] * 67
        ok, message = self.validate(invalid)
        self.assertFalse(ok)
        self.assertIn("map height exceeds the reader's maximum", message)

    def test_map_must_fit_runtime_width_limit(self):
        invalid = copy.deepcopy(self.data)
        invalid["mapVariants"][0]["rows"] = ["#" * 199]
        ok, message = self.validate(invalid)
        self.assertFalse(ok)
        self.assertIn("map width exceeds the reader's maximum", message)

    def test_invalid_building_command_is_rejected(self):
        invalid = copy.deepcopy(self.data)
        invalid["buildingRules"][0]["command"] = "UNKNOWN"
        self.assertFalse(self.validate(invalid)[0])

    def test_feature_symbol_rejects_trailing_newline(self):
        invalid = copy.deepcopy(self.data)
        invalid["featureRules"][0]["symbol"] = "#\n"
        ok, message = self.validate(invalid)
        self.assertFalse(ok, message)
        self.assertIn("['featureRules', 0, 'symbol']", message)
        # schema の長さの制約が弾く。意味検証も同じ値を保険として拒否する。
        with self.assertRaisesRegex(ValidationError, re.escape(TOWN_FEATURE_SYMBOL_MESSAGE)):
            validate_town_map_semantics(invalid, self.schema_path)

    def test_rows_reject_trailing_newline(self):
        invalid = copy.deepcopy(self.data)
        invalid["mapVariants"][0]["rows"] = ["###\n", "#.#\n", "###\n"]
        ok, message = self.validate(invalid)
        self.assertFalse(ok, message)
        self.assertIn("map rows must contain printable ASCII characters", message)
        self.assertIn("['mapVariants', 0, 'rows', 0]", message)

    def test_trailing_newline_in_a_later_row_is_reported_as_unprintable(self):
        invalid = copy.deepcopy(self.data)
        invalid["mapVariants"][0]["rows"] = ["###", "#.#\n", "###"]
        ok, message = self.validate(invalid)
        self.assertFalse(ok, message)
        self.assertIn("map rows must contain printable ASCII characters", message)
        self.assertIn("['mapVariants', 0, 'rows', 1]", message)

    def test_colon_in_feature_symbol_is_rejected(self):
        invalid = copy.deepcopy(self.data)
        invalid["featureRules"][0]["symbol"] = ":"
        self.assertFalse(self.validate(invalid)[0])

    def test_tokenizer_delimiters_in_feature_symbol_are_rejected(self):
        for symbol in ("/", "\\"):
            with self.subTest(symbol=symbol):
                invalid = copy.deepcopy(self.data)
                invalid["featureRules"][0]["symbol"] = symbol
                self.assertFalse(self.validate(invalid)[0])

    def test_colon_in_building_field_is_rejected(self):
        invalid = copy.deepcopy(self.data)
        invalid["buildingRules"][0]["fields"][0] = "Store: Annex"
        self.assertFalse(self.validate(invalid)[0])

    def test_slash_in_building_field_is_rejected(self):
        invalid = copy.deepcopy(self.data)
        invalid["buildingRules"][0]["fields"][0] = "Buy/Sell"
        self.assertFalse(self.validate(invalid)[0])

    def test_backslash_in_building_field_is_rejected(self):
        invalid = copy.deepcopy(self.data)
        invalid["buildingRules"][0]["fields"][0] = "Action\\"
        self.assertFalse(self.validate(invalid)[0])

    def test_too_many_building_membership_fields_are_rejected(self):
        for command, maximum in BUILDING_MEMBERSHIP_FIELD_MAXIMUMS.items():
            with self.subTest(command=command):
                invalid = copy.deepcopy(self.data)
                invalid["buildingRules"][0].update(command=command, fields=["0"] * (maximum + 1))
                ok, message = self.validate(invalid)
                self.assertFalse(ok)
                self.assertIn("too many fields", message)

    def test_empty_building_membership_fields_are_rejected(self):
        for command in ("C", "M", "R"):
            with self.subTest(command=command):
                invalid = copy.deepcopy(self.data)
                invalid["buildingRules"][0].update(command=command, fields=[])
                ok, message = self.validate(invalid)
                self.assertFalse(ok)
                self.assertIn("requires at least one field", message)

    def test_building_action_index_is_rejected_outside_reader_range(self):
        for index in ("-1", "8"):
            with self.subTest(index=index):
                invalid = copy.deepcopy(self.data)
                invalid["buildingRules"][0].update(command="A", fields=[index, "Action", "0", "0", "a", "0", "0"])
                self.assertFalse(self.validate(invalid)[0])

    def test_colon_in_feature_token_is_rejected(self):
        invalid = copy.deepcopy(self.data)
        invalid["featureRules"][0]["definition"]["monster"] = "1:2"
        self.assertFalse(self.validate(invalid)[0])

    def test_tokenizer_delimiters_in_feature_fields_are_rejected(self):
        for field in ("terrain", "monster", "object", "ego", "artifact", "trap"):
            for delimiter in ("/", "\\"):
                with self.subTest(field=field, delimiter=delimiter):
                    invalid = copy.deepcopy(self.data)
                    invalid["featureRules"][0]["definition"][field] = invalid["featureRules"][0]["definition"].get(field, "1") + delimiter
                    self.assertFalse(self.validate(invalid)[0])

    def test_start_must_fit_every_map_variant(self):
        invalid = copy.deepcopy(self.data)
        invalid["mapVariants"][0]["when"] = "[EQU $QUEST1 0]"
        invalid["mapVariants"].append({"when": "[EQU $QUEST1 1]", "rows": ["##", "##"]})
        invalid["startingPositions"][0] = {"y": 1, "x": 2}
        ok, message = self.validate(invalid)
        self.assertFalse(ok)
        self.assertIn("within every map variant", message)

    def test_multiple_map_variants_require_conditions(self):
        invalid = copy.deepcopy(self.data)
        invalid["mapVariants"].append({"when": "[EQU $QUEST1 1]", "rows": ["###", "#.#", "###"]})
        ok, message = self.validate(invalid)
        self.assertFalse(ok)
        self.assertIn("every map variant requires when", message)

    def test_integer_representation_matches_reader(self):
        cases = {
            "version": lambda data: data.update(version=3.0),
            "starting position y": lambda data: data["startingPositions"][0].update(y=1.0),
            "starting position x": lambda data: data["startingPositions"][0].update(x=1.0),
            "monster": lambda data: data["featureRules"][0]["definition"].update(monster=5.0),
            "oodLevel": lambda data: data["featureRules"][0]["definition"].update(object={"random": True, "oodLevel": 5.0}),
            "id": lambda data: data["featureRules"][0]["definition"].update(artifact={"random": True, "id": 5.0}),
            "cloneOf": lambda data: data["featureRules"][0]["definition"].update(monster={"cloneOf": 5.0}),
            "special": lambda data: data["featureRules"][0]["definition"].update(special=0.0),
            "building index": lambda data: data["buildingRules"][0].update(index=0.0),
        }
        for field, set_float_value in cases.items():
            with self.subTest(field=field):
                invalid = copy.deepcopy(self.data)
                set_float_value(invalid)
                ok, message = self.validate(invalid)
                self.assertFalse(ok)
                self.assertIn("integer JSON value", message)

    def test_building_numeric_fields_fit_reader_integer_range(self):
        cases = (
            ("A", ["0", "Action", "0", "0", "a", "0", "0"], 2),
            ("C", ["0"], 0),
        )
        for command, fields, field_index in cases:
            with self.subTest(command=command):
                invalid = copy.deepcopy(self.data)
                invalid["buildingRules"][0].update(command=command, fields=fields)
                invalid["buildingRules"][0]["fields"][field_index] = "2147483648"
                ok, message = self.validate(invalid)
                self.assertFalse(ok)
                self.assertIn("building field exceeds the reader's integer range", message)

    def test_building_short_fields_reject_overflow_for_inactive_rules_and_all_locales(self):
        cases = (
            ("A", ["0", "Action", "0", "0", "a", "0", "0"], 5),
            ("A", ["0", "Action", "0", "0", "a", "0", "0"], 6),
        ) + tuple((command, ["1", "2"], index) for command in ("C", "R", "M") for index in (0, 1))
        for locale in ("en", "ja"):
            for command, fields, index in cases:
                for number in (-32769, 32768, 65535, -2147483648, 2147483647):
                    with self.subTest(locale=locale, command=command, index=index, number=number):
                        invalid = copy.deepcopy(self.data)
                        rule = invalid["buildingRules"][0]
                        rule.update(command=command, fields=list(fields), locale=locale, when="0")
                        rule["fields"][index] = str(number)
                        ok, message = self.validate(invalid)
                        self.assertFalse(ok, message)
                        self.assertIn("building field exceeds the reader's integer range", message)
                        self.assertIn(f"Location: ['buildingRules', 0, 'fields', {index}]", message)

    def test_building_short_fields_accept_boundaries_and_negative_values(self):
        for locale in ("en", "ja"):
            for command in ("A", "C", "R", "M"):
                for number in ("-32768", "-1", "0", "32767", "-00032768", "00032767"):
                    with self.subTest(locale=locale, command=command, number=number):
                        valid = copy.deepcopy(self.data)
                        fields = ["7", "Action", "-2147483648", "2147483647", "a", number, number] if command == "A" else [number, number]
                        valid["buildingRules"][0].update(command=command, fields=fields, locale=locale, when="0")
                        ok, message = self.validate(valid)
                        self.assertTrue(ok, message)

    def test_building_costs_keep_the_full_signed_integer_range(self):
        for index in (2, 3):
            for number, accepted in ((-2147483648, True), (-1, True), (0, True), (2147483647, True),
                                     (-2147483649, False), (2147483648, False)):
                with self.subTest(index=index, number=number):
                    data = copy.deepcopy(self.data)
                    fields = ["0", "Action", "0", "0", "a", "-32768", "32767"]
                    fields[index] = str(number)
                    data["buildingRules"][0].update(command="A", fields=fields)
                    ok, message = self.validate(data)
                    self.assertEqual(ok, accepted, message)
                    if not accepted:
                        self.assertIn(f"Location: ['buildingRules', 0, 'fields', {index}]", message)

    def test_numeric_tokens_require_ascii_digits(self):
        invalid = copy.deepcopy(self.data)
        invalid["featureRules"][0]["definition"]["monster"] = "١"
        self.assertFalse(self.validate(invalid)[0])

    def test_feature_tokens_match_reader_grammar_and_storage_ranges(self):
        cases = (
            ("monster", "invalid"),
            ("monster", "*x"),
            ("monster", "cX"),
            ("monster", "32768"),
            ("monster", "-32768"),
            ("monster", "*32768"),
            ("monster", "c32768"),
            ("monster", "c-0"),
            ("object", "32768"),
            ("object", "*32768"),
            ("artifact", "32768"),
            ("artifact", "*32768"),
            ("ego", "2147483648"),
            ("artifact", "2147483648"),
        )
        for field, token in cases:
            with self.subTest(field=field, token=token):
                invalid = copy.deepcopy(self.data)
                invalid["featureRules"][0]["definition"][field] = token
                self.assertFalse(self.validate(invalid)[0])


class LegendObjectTrapValidationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.root = Path(__file__).resolve().parents[2]
        cls.loaded, cls.schema_map = load_all_schemas(cls.root / "schema")
        cls.registry = build_schema_registry(cls.loaded)

    def test_all_legend_readers_reject_dropped_placements(self):
        cases = (
            ({"object": 1, "trap": "TRAP_PIT"}, False),
            ({"object": {"questReward": True}, "trap": "TRAP_PIT"}, False),
            ({"object": {"questReward": True}, "trap": {"random": True}}, False),
            ({"object": {"questReward": True}, "trap": "NONE"}, True),
            ({"object": {"random": True}, "trap": "TRAP_PIT"}, False),
            ({"object": 1, "trap": {"random": True}}, False),
            ({"object": {"random": True}, "trap": {"random": True}}, True),
            ({"object": 1, "trap": "NONE"}, True),
            ({"object": {"random": True}, "trap": "NONE"}, True),
            ({"artifact": 1, "trap": "TRAP_PIT"}, True),
            ({"artifact": 1, "trap": {"random": True}}, True),
            # エゴは固定の品に付くので、罠と同じマスなら品と罠の組み合わせとして拒否する。
            ({"object": 42, "ego": 65, "trap": "TRAP_PIT"}, False),
            ({"object": 42, "ego": {"random": True}, "trap": {"random": True}}, False),
        )
        for schema_name in ("Quest", "QuestPreferences", "TownMap", "TownPreferences"):
            for cell, accepted in cases:
                with self.subTest(schema=schema_name, cell=cell):
                    cell = {"terrain": "NONE", "caveInfo": [], **cell}
                    if schema_name == "TownMap":
                        data = {"version": 3, "featureRules": [{"symbol": "#", "when": "0", "definition": cell}],
                                "buildingRules": [], "mapVariants": [{"rows": ["#"]}],
                                "startingPositions": [{"y": 0, "x": 0}]}
                        path = ["featureRules", 0, "definition", "trap"]
                    else:
                        data = {"version": 1, "legend": {"#": cell}}
                        if schema_name == "Quest":
                            data.update(id=1, name={"ja": "Test", "en": "Test"},
                                        definition={"type": "KILL_ALL", "level": 1})
                        path = ["legend", "#", "trap"]
                    schema_path = self.schema_map[schema_name]
                    if schema_name == "TownPreferences":
                        # スキーマは品・罠欄を許可しないが、実行時の追加欄と同じ意味検証も直接確かめる。
                        if accepted:
                            validate_town_preferences_semantics(data, schema_path)
                        else:
                            with self.assertRaisesRegex(ValidationError, "silently ignores one placement") as caught:
                                validate_town_preferences_semantics(data, schema_path)
                            self.assertEqual(list(caught.exception.path), path)
                        continue
                    ok, message = validate_document(data, schema_path, self.loaded[schema_path], self.registry,
                                                    filename="Test.jsonc")
                    self.assertEqual(ok, accepted, message)
                    if not accepted:
                        self.assertIn("silently ignores one placement", message)
                        self.assertIn(f"Location: {path}", message)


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


class CppConstantLoaderTest(unittest.TestCase):
    """C++ の定数を読む load_cpp_constant() が値を読み、読めないときは黙らずに失敗することを確かめる。"""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        (self.root / "src/system").mkdir(parents=True)
        (self.root / "src/system/h-type.h").write_text("""typedef int32_t PRICE; /*!< 金額 */
typedef int16_t SMALL;
""", encoding="utf-8")

    def header(self, text, name="src/limits.h"):
        path = self.root / name
        path.write_text(text, encoding="utf-8")
        return path

    def test_literal_and_expressions_are_read(self):
        path = self.header("""#pragma once
// constexpr int COMMENTED = 1;
constexpr int MAX_HGT = 66; // 高さ
constexpr auto MAX_EGO_ID = std::numeric_limits<uint8_t>::max();
constexpr auto ITEM_COST_MAX = std::numeric_limits<PRICE>::max() / 32;
constexpr auto SMALL_MIN = std::numeric_limits<SMALL>::min();
constexpr int NEGATIVE = -7 / 2;
constexpr size_t VALID_TOWNS = 6; /*!< 町の数 */
""")
        for name, expected in (("MAX_HGT", 66), ("MAX_EGO_ID", 255), ("ITEM_COST_MAX", (2**31 - 1) // 32),
                               ("SMALL_MIN", -32768), ("NEGATIVE", -3), ("VALID_TOWNS", 6)):
            with self.subTest(name=name):
                self.assertEqual(load_cpp_constant(path, name), expected)

    def test_enumerator_reference_is_read(self):
        enum_path = self.header("""enum class PlayerRaceType {
    HUMAN = 0,
    ELF, // 妖精
    MAX,
};
""", "src/race-types.h")
        path = self.header("""constexpr auto MAX_RACES = enum2i(PlayerRaceType::MAX);
constexpr auto CLASS_MAX = static_cast<short>(PlayerRaceType::MAX);
""")
        for name in ("MAX_RACES", "CLASS_MAX"):
            with self.subTest(name=name):
                self.assertEqual(load_cpp_constant(path, name, {"PlayerRaceType": enum_path}), 2)
        with self.assertRaisesRegex(ValueError, "MAX_RACES.*no location given for enum PlayerRaceType"):
            load_cpp_constant(path, "MAX_RACES")

    def test_missing_constant_raises_with_file_and_name(self):
        path = self.header("""// constexpr int MAX_HGT = 66;
constexpr int MAX_HGT_OTHER = 1;
""")
        with self.assertRaises(ValueError) as raised:
            load_cpp_constant(path, "MAX_HGT")
        self.assertIn("MAX_HGT not found", str(raised.exception))
        self.assertIn(str(path), str(raised.exception))

    def test_duplicate_or_unsupported_definition_raises(self):
        path = self.header("""constexpr int TWICE = 1;
constexpr int TWICE = 2;
constexpr int SUFFIX = 1024U;
constexpr auto CALL = std::ssize(TABLE);
constexpr auto UNKNOWN_TYPE = std::numeric_limits<unknown_t>::max();
constexpr int UNDEFINED_ENUM = enum2i(PlayerRaceType::NOTHING);
""")
        enum_path = self.header("""enum class PlayerRaceType {
    HUMAN,
    MAX,
};
""", "src/race-types.h")
        for name, reason in (("TWICE", "defined more than once"), ("SUFFIX", "Cannot evaluate"), ("CALL", "Cannot evaluate"),
                             ("UNKNOWN_TYPE", "Unknown integer type unknown_t"), ("UNDEFINED_ENUM", "PlayerRaceType::NOTHING not found")):
            with self.subTest(name=name):
                with self.assertRaisesRegex(ValueError, reason) as raised:
                    load_cpp_constant(path, name, {"PlayerRaceType": enum_path})
                self.assertIn(name, str(raised.exception))
                self.assertIn(str(path), str(raised.exception))

    def test_magic_realm_count_follows_the_range(self):
        (self.root / "src/realm").mkdir()
        realm_path = self.root / "src/realm/realm-types.h"
        definition = """enum class RealmType {
    NONE = 0,
    LIFE = 1,
    SORCERY = 2,
    CRUSADE = 10,
    MAX,
};

constexpr auto MAGIC_REALM_RANGE = EnumRangeInclusive(RealmType::LIFE, RealmType::CRUSADE);
constexpr auto MAX_MAGIC = std::ssize(MAGIC_REALM_RANGE);
"""
        realm_path.write_text(definition, encoding="utf-8")
        self.assertEqual(load_magic_realm_count(self.root), 10)
        realm_path.write_text(definition.replace("std::ssize(MAGIC_REALM_RANGE)", "10"), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "MAX_MAGIC"):
            load_magic_realm_count(self.root)
        realm_path.write_text(definition.replace("RealmType::CRUSADE)", "RealmType::HEX)"), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "undefined RealmType"):
            load_magic_realm_count(self.root)


class FixedMapSymbolSiteTest(unittest.TestCase):
    """固定マップの記号を確かめる箇所が、どれも is_fixed_map_symbol() で判定することを確かめる。"""

    def setUp(self):
        self.town_map_schema_path = REPOSITORY_ROOT / "schema/TownMap.schema.json"

    def vault(self, row):
        return {"vaults": [{"id": 0, "name": "Test", "type": 7, "rating": 5, "height": 1, "width": len(row), "layout": [row]}]}

    def wilderness(self, symbol):
        letters = [{"symbol": "#", "terrain": 0}, {"symbol": symbol, "terrain": 1}]
        maps = {"letters": letters, "layout": ["###", "###", "###"], "starting_position": {"x": 1, "y": 1}}
        towns = [{"id": 1, "name": {"ja": "街", "en": "Town"}, "alias": {"ja": "街", "en": "Town"}}]
        towns += [{"id": town_id, "name": {"ja": "街", "en": "Town"}} for town_id in range(2, 6)]
        return {"version": 1, "width": 3, "height": 3, "towns": towns, "maps": {"normal": maps}}

    def town_map(self, symbol="#", row="###"):
        return {
            "version": 3,
            "featureRules": [{"symbol": symbol, "definition": {"terrain": "PERMANENT"}}],
            "mapVariants": [{"rows": [row]}],
            "buildingRules": [],
            "startingPositions": [],
        }

    def sites(self, character):
        """記号を1か所に置いた文書を、その検証と組で返す。"""
        return (
            ("vault layout", lambda: validate_vault_semantics(self.vault(f"#{character}#"))),
            ("wilderness symbol", lambda: validate_wilderness_semantics(self.wilderness(character))),
            ("town map row", lambda: validate_town_map_semantics(self.town_map(row=f"#{character}#"), self.town_map_schema_path)),
            ("town map feature symbol", lambda: validate_town_map_semantics(self.town_map(symbol=character, row=f"#{character}#"),
                                                                            self.town_map_schema_path)),
            ("quest map row", lambda: validate_quest_layout_semantics({"map": [f"#{character}#"]})),
        )

    def test_boundaries_follow_dungeon_grid(self):
        # dungeon-grid.h の is_fixed_map_symbol() と同じく、空白から '~' までの印字可能な ASCII を受け付ける。
        for character, accepted in ((" ", True), ("~", True), ("\x1f", False), ("\x7f", False), ("é", False)):
            for site, check in self.sites(character):
                with self.subTest(site=site, character=character):
                    if accepted:
                        check()
                    else:
                        with self.assertRaises(ValidationError):
                            check()

    def test_helper_accepts_exactly_one_character(self):
        # dungeon-grid.h の is_fixed_map_symbol() は1文字を受け取る。範囲内の文字を並べた文字列や空の文字列は記号ではない。
        for symbol, accepted in ((" ", True), ("A", True), ("~", True), ("", False), ("AB", False), ("  ", False), ("~~", False),
                                 ("A\x7f", False)):
            with self.subTest(symbol=symbol):
                self.assertEqual(is_fixed_map_symbol(symbol), accepted)

    def test_quest_legend_symbol_must_be_one_character(self):
        # QuestReader は凡例のキーを parse_fixed_map_symbol() で1文字ちょうどに限る。
        for symbol, accepted in (("A", True), (" ", True), ("", False), ("AB", False)):
            with self.subTest(symbol=symbol):
                document = {"legend": {symbol: {}}}
                if accepted:
                    validate_quest_semantics(document)
                else:
                    with self.assertRaisesRegex(ValidationError, "legend symbol"):
                        validate_quest_semantics(document)

    def test_every_site_uses_the_helper(self):
        # 判定を差し替えると、どの箇所も同じ文字を拒否する（それぞれに範囲を書き写していない）。
        for site, check in self.sites("A"):
            with self.subTest(site=site):
                check()
                with patch("json_validation.map_symbols.is_fixed_map_symbol", lambda character: character != "A"):
                    with self.assertRaises(ValidationError):
                        check()

    def test_town_symbol_helper_matches_readers(self):
        # TownMapReader・TownPreferencesReader と同じく、固定マップの記号から : / \ を除く。
        for symbol in map(chr, range(0x20, 0x7f)):
            with self.subTest(symbol=symbol):
                self.assertEqual(is_town_map_symbol(symbol), symbol not in ":/\\")
        for symbol in ("", "AB", "\x1f", "\x7f", "é"):
            with self.subTest(symbol=symbol):
                self.assertFalse(is_town_map_symbol(symbol))

    def test_town_symbol_sites_use_the_helper(self):
        # 判定を差し替えると、町の地図の地物の記号と共通の凡例のキーの両方が同じ記号を拒否する。
        preferences_path = REPOSITORY_ROOT / "schema/TownPreferences.schema.json"
        preferences = {"version": 1, "legend": {"A": {"terrain": "ENTRANCE", "caveInfo": ["MARK"]}}}
        sites = (
            ("town map feature symbol", lambda: validate_town_map_semantics(self.town_map(symbol="A", row="AAA"),
                                                                            self.town_map_schema_path)),
            ("town preferences legend", lambda: validate_town_preferences_semantics(preferences, preferences_path)),
        )
        for site, check in sites:
            with self.subTest(site=site):
                check()
                with patch("json_validation.map_symbols.is_town_map_symbol", lambda symbol: symbol != "A"):
                    with self.assertRaises(ValidationError):
                        check()

    def test_town_map_feature_symbol_rejects_legacy_delimiters(self):
        # TownMapReader は地物の記号に旧形式の区切りの文字を使わせない。schema を通さずに意味検証だけでも拒否する。
        for symbol in (":", "/", "\\"):
            with self.subTest(symbol=symbol):
                with self.assertRaises(ValidationError) as caught:
                    validate_town_map_semantics(self.town_map(symbol=symbol), self.town_map_schema_path)
                # 印字できる1文字でも拒否されるため、文言は使えない記号を挙げる。
                self.assertEqual(caught.exception.message, TOWN_FEATURE_SYMBOL_MESSAGE)


if __name__ == "__main__":
    unittest.main()
