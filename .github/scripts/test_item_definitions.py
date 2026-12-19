"""ベースアイテム・アーティファクト定義の schema と意味検証が reader の受理範囲と一致することを確かめる。"""
import copy
import json
import re
from pathlib import Path
import tempfile
import unittest
from jsonschema import ValidationError
from jsonschema.validators import validator_for

from json_validation_test_helper import baseitem_id_schema_maximum, fixed_artifact_id_schema_maximum, validate_document
from json_validation.cpp_source import load_cpp_enum_values, load_cpp_tokens
from json_validation.items import (baseitem_subtype_max, collect_valid_baseitem_keys, item_kind, item_kinds,
                                   load_rod_type_value, validate_artifact_semantics, validate_baseitem_semantics)
from json_validation.loading import build_schema_registry, load_all_schemas, load_jsonc
import json_validation.items as item_definitions
from json_validation.towns import validate_town_preferences_semantics
from validate_json import validate_one


class BaseitemDefinitionValidationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root = Path(__file__).resolve().parents[2]
        cls.loaded, cls.schema_map = load_all_schemas(root / "schema")
        cls.registry = build_schema_registry(cls.loaded)
        cls.document = load_jsonc(root / "lib/edit/BaseitemDefinitions.jsonc")
        baseitems = cls.document["baseitems"]
        cls.sample = next(item for item in baseitems if {"parameter_value", "base_dice", "allocations"} <= item.keys())
        rod_type_value = load_rod_type_value(root)
        cls.rod = next(item for item in baseitems if item["itemkind"]["type_value"] == rod_type_value)

    def validate(self, *baseitems):
        schema_path = self.schema_map["BaseitemDefinitions"]
        document = {"version": self.document["version"], "baseitems": list(baseitems)}
        return validate_document(document, schema_path, self.loaded[schema_path], self.registry)

    def check(self, record, accepted, location=None, reason=None):
        ok, message = self.validate(record)
        self.assertEqual(ok, accepted, message)
        if location is not None:
            self.assertIn(f"Location: {location}", message)
        if reason is not None:
            self.assertIn(reason, message)

    def changed(self, base, path, value):
        record = copy.deepcopy(base)
        target = record
        for part in path[:-1]:
            target = target[part]
        target[path[-1]] = value
        return record

    def test_bundled_definitions(self):
        ok, message = self.validate(*self.document["baseitems"])
        self.assertTrue(ok, message)

    def test_integer_representation_matches_reader(self):
        paths = [[field] for field in ("id", "parameter_value", "level", "weight", "cost")]
        paths += [["itemkind", "type_value"], ["itemkind", "subtype_value"], ["allocations", 0, "depth"], ["allocations", 0, "rarity"]]
        for path in paths:
            with self.subTest(path=path):
                value = copy.deepcopy(self.sample)
                for part in path[:-1]:
                    value = value[part]
                record = self.changed(self.sample, path, float(value[path[-1]]))
                self.check(record, False, ["baseitems", 0] + path, "integer JSON value")
        for field in ("base_ac", "hit_bonus", "damage_bonus", "ac_bonus"):
            with self.subTest(field=field):
                self.check(self.changed(self.sample, [field], 1.0), False, ["baseitems", 0, field], "integer JSON value")

    def test_id_maximum_matches_baseitem_id_storage(self):
        # ベースアイテムIDの上限は、IDを扱う型(BaseitemList の short)の上限−1とする。
        maximum = baseitem_id_schema_maximum()
        schema = self.loaded[self.schema_map["BaseitemDefinitions"]]
        self.assertEqual(schema["properties"]["baseitems"]["items"]["properties"]["id"]["maximum"], maximum)

    def test_ids_must_be_strictly_increasing(self):
        for second_id in (self.sample["id"], self.sample["id"] - 1):
            with self.subTest(second_id=second_id):
                ok, message = self.validate(self.sample, {**self.sample, "id": second_id})
                self.assertFalse(ok, message)
                self.assertIn("Location: ['baseitems', 1, 'id']", message)
        # 種別・副種別の重複は別の規則で拒否するため、2件目は副種別を変える。
        later = self.changed({**self.sample, "id": self.sample["id"] + 2}, ["itemkind", "subtype_value"], self.sample["itemkind"]["subtype_value"] + 1)
        ok, message = self.validate(self.sample, later)
        self.assertTrue(ok, message)

    def test_symbol_and_level_are_required(self):
        for field in ("symbol", "level"):
            with self.subTest(field=field):
                record = copy.deepcopy(self.sample)
                del record[field]
                self.check(record, False, reason=f"'{field}' is a required property")

    def test_symbol_matches_reader(self):
        for character, accepted in (("\\", True), ("~", True), ("", False), ("ab", False), ("é", False)):
            with self.subTest(character=character):
                record = self.changed(self.sample, ["symbol", "character"], character)
                self.check(record, accepted, None if accepted else ["baseitems", 0, "symbol", "character"])
        for color, accepted in (("Light Brown", True), ("Black", True), ("Brown ", False), ("Pink", False)):
            with self.subTest(color=color):
                record = self.changed(self.sample, ["symbol", "color"], color)
                self.check(record, accepted, None if accepted else ["baseitems", 0, "symbol", "color"])

    def test_rod_parameter_value_must_be_positive(self):
        self.check(self.changed(self.rod, ["parameter_value"], 1), True)
        self.check(self.changed(self.rod, ["parameter_value"], 0), False, ["baseitems", 0, "parameter_value"])
        record = copy.deepcopy(self.rod)
        del record["parameter_value"]
        self.check(record, False)
        self.check(self.changed(self.sample, ["parameter_value"], 0), True)

    def check_range_record(self, record, accepted):
        # schema と意味検証をそれぞれ通し、schema だけで拒否される場合も CI の規則自体を試す。
        self.check(record, accepted)
        schema_path = self.schema_map["BaseitemDefinitions"]
        document = {"baseitems": [record]}
        if accepted:
            validate_baseitem_semantics(document, schema_path)
        else:
            with self.assertRaises(ValidationError):
                validate_baseitem_semantics(document, schema_path)

    def range_record(self, kind):
        record = copy.deepcopy(self.sample)
        record["itemkind"] = {"type_value": kind, "subtype_value": 0}
        record["parameter_value"] = 1 if kind in (55, 65, 66, 77) else 0
        record["cost"] = 0
        return record

    def test_pval_boundaries_for_every_defined_kind(self):
        root = Path(__file__).resolve().parents[2]
        kinds = load_cpp_enum_values(root / "src/object/tval-types.h", "ItemKindType")
        equipment = {16, 17, 18, 19, 20, 21, 22, 23, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 45, 50}
        ranges = {55: (1, 127), 65: (1, 127), 66: (1, 1000), 80: (0, 10000),
                  75: (-10000, 10000), 77: (1, 15000), 7: (0, 63)}
        for kind in kinds.values():
            low, high = (-128, 128) if kind in equipment else ranges.get(kind, (0, 0))
            for value in (low - 1, low, high, high + 1):
                with self.subTest(kind=kind, value=value):
                    record = self.range_record(kind)
                    record["parameter_value"] = value
                    self.check_range_record(record, low <= value <= high)
            with self.subTest(kind=kind, omitted=True):
                record = self.range_record(kind)
                del record["parameter_value"]
                self.check_range_record(record, low <= 0 <= high)

    def test_only_defined_kinds_up_to_127_are_accepted(self):
        root = Path(__file__).resolve().parents[2]
        kinds = set(load_cpp_enum_values(root / "src/object/tval-types.h", "ItemKindType").values())
        for kind in range(-1, 130):
            with self.subTest(kind=kind):
                self.check_range_record(self.range_record(kind), kind in kinds and 0 <= kind <= 127)

    def test_reader_kind_table_matches_cpp_enum(self):
        root = Path(__file__).resolve().parents[2]
        kinds = load_cpp_enum_values(root / "src/object/tval-types.h", "ItemKindType")
        source = (root / "src/definitions-reader/baseitem-reader.cpp").read_text(encoding="utf-8")
        table = source.split("DEFINED_ITEM_KINDS[] = {", 1)[1].split("};", 1)[0]
        self.assertEqual(set(re.findall(r"ItemKindType::([A-Z_]+)", table)), set(kinds))

    def test_kind_tables_resolve_to_pinned_numbers(self):
        # 列挙子の名前で書いた種別の表が、番号で書いていた時と同じ値になることを固定する。
        self.assertEqual(item_definitions.EQUIPMENT_KINDS, {*range(16, 24), *range(30, 41), 45, 50})
        self.assertEqual(item_definitions.WEAPON_KINDS, set(range(19, 24)))
        self.assertEqual(item_definitions.BOOK_KINDS, {*range(90, 100), 105, 106, 107})
        self.assertEqual(item_definitions.ITEM_KIND_GOLD, 127)
        self.assertEqual(item_definitions.BASEITEM_PVAL_RANGES, {
            55: (1, item_definitions.DEVICE_CHARGES_MAX), 65: (1, item_definitions.DEVICE_CHARGES_MAX), 66: (1, item_definitions.ROD_PVAL_MAX),
            80: (0, item_definitions.PY_FOOD_FULL), 75: (-item_definitions.PY_FOOD_FULL, item_definitions.PY_FOOD_FULL),
            77: (1, item_definitions.FUEL_LAMP), 7: (0, 63),
        })
        self.assertEqual(item_definitions.BASEITEM_SUBTYPE_MAX, {
            **dict.fromkeys(range(19, 24), 63), **dict.fromkeys({*range(90, 100), 105, 106, 107}, 3), 55: 32, 65: 31, 66: 30,
        })

    def test_unknown_kind_name_is_rejected(self):
        with self.assertRaises(ValueError):
            item_kinds("SWORD", "NO_SUCH_KIND")

    def test_unknown_single_kind_name_is_rejected_like_item_kinds(self):
        # 1つの種別を引く表も、item_kinds() と同じ分かりやすい例外で止まることを固定する。
        with self.assertRaisesRegex(ValueError, r"ItemKindType::NO_SUCH_KIND not found"):
            item_kind("NO_SUCH_KIND")
        self.assertEqual(item_kind("STAFF"), 55)

    def test_subtype_boundaries_per_kind(self):
        limits = {**dict.fromkeys((19, 20, 21, 22, 23), 63),
                  **dict.fromkeys((90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 105, 106, 107), 3),
                  55: 32, 65: 31, 66: 30, 16: 128, 30: 128, 1: 128}
        for kind, maximum in limits.items():
            for value in (-1, 0, maximum, maximum + 1):
                with self.subTest(kind=kind, value=value):
                    record = self.range_record(kind)
                    record["itemkind"]["subtype_value"] = value
                    self.check_range_record(record, 0 <= value <= maximum)

    def test_cost_boundaries_and_gold_cap(self):
        for kind, maximum in ((1, 67108863), (127, 1024)):
            for value in (-1, 0, maximum, maximum + 1):
                with self.subTest(kind=kind, value=value):
                    record = self.range_record(kind)
                    record["cost"] = value
                    self.check_range_record(record, 0 <= value <= maximum)

    def test_dice_matches_reader(self):
        # from_chars は先頭の0をいくつでも読み飛ばす。セーブでは個数・面数を1バイトで書くため0〜255に限る。
        for dice in ("1d4", "0d0", "007d08", "255d255", "0" * 5000 + "1d4"):
            with self.subTest(dice=dice[-8:]):
                self.check(self.changed(self.sample, ["base_dice"], dice), True)
        for dice in ("d", "1d", "d4", "1d4\n", "1d2d3", "+1d4", "1D4", " 1d4", "xd5y", "2147483648d1", "1d-2147483649",
                     "1" + "0" * 5000 + "d4", "-1d2", "1d-1", "256d1", "1d256", "2147483647d1"):
            with self.subTest(dice=dice[:16]):
                self.check(self.changed(self.sample, ["base_dice"], dice), False, ["baseitems", 0, "base_dice"])

    def test_allocations_fit_reader_tables(self):
        allocation = {"depth": 1, "rarity": 1}
        self.check(self.changed(self.sample, ["allocations"], [allocation] * 4), True)
        self.check(self.changed(self.sample, ["allocations"], [allocation] * 5), False, ["baseitems", 0, "allocations"])
        self.check(self.changed(self.sample, ["allocations"], [1]), False, ["baseitems", 0, "allocations", 0])

    def test_ac_and_bonuses_fit_ranges_whose_equipment_sums_do_not_overflow(self):
        # ベースACと修正値は絶対値が255以下の小さな数に限る (装備の合計の見積もりは item-reader-limits.h)。ベースACは負の値を認めない。
        for field, minimum in (("base_ac", 0), ("hit_bonus", -255), ("damage_bonus", -255), ("ac_bonus", -255)):
            with self.subTest(field=field):
                self.check(self.changed(self.sample, [field], minimum), True)
                self.check(self.changed(self.sample, [field], 255), True)
                self.check(self.changed(self.sample, [field], minimum - 1), False, ["baseitems", 0, field])
                self.check(self.changed(self.sample, [field], 256), False, ["baseitems", 0, field])

    def test_allocation_depth_fits_generation_table(self):
        # 出現階層は生成の表で要素数 MAX_DEPTH の配列の添え字になるため、BaseitemReader は MAX_DEPTH - 1 まで受け付ける。
        self.check(self.changed(self.sample, ["allocations"], [{"depth": 127, "rarity": 1}]), True)
        self.check(self.changed(self.sample, ["allocations"], [{"depth": 128, "rarity": 1}]), False, ["baseitems", 0, "allocations", 0, "depth"])
        self.check(self.changed(self.sample, ["allocations"], [{"depth": -1, "rarity": 1}]), False, ["baseitems", 0, "allocations", 0, "depth"])

    def test_natural_generation_false_excludes_allocations(self):
        # 自然生成しないベースアイテムは生成テーブルを持たないため、BaseitemReader は空でない allocations との併記を拒否する。
        without_allocations = copy.deepcopy(self.sample)
        del without_allocations["allocations"]
        for natural_generation in (True, False):
            with self.subTest(natural_generation=natural_generation):
                self.check({**without_allocations, "natural_generation": natural_generation}, True)
                self.check({**without_allocations, "natural_generation": natural_generation, "allocations": []}, True)
        self.check({**self.sample, "natural_generation": True}, True)
        self.check({**self.sample, "natural_generation": False}, False, ["baseitems", 0, "allocations"], "must not have allocations")
        for value in (0, 1, "false", []):
            with self.subTest(value=value):
                self.check({**without_allocations, "natural_generation": value}, False, ["baseitems", 0, "natural_generation"])

    def test_reader_tokens_and_rarity_boundary_are_accepted(self):
        for flag in ("ACTIVATE", "IM_LITE"):
            with self.subTest(flag=flag):
                self.check(self.changed(self.sample, ["flags"], [flag]), True)
        self.check(self.changed(self.sample, ["activate"], "DARKNESS"), True)
        # 出現率は 100÷希少度なので 101 以上はどれも 0 になり、0 は欄が無いのと同じになる。BaseitemReader は 1〜100 を受け付ける。
        for rarity, accepted in ((1, True), (100, True), (0, False), (101, False)):
            with self.subTest(rarity=rarity):
                record = self.changed(self.sample, ["allocations"], [{"depth": 1, "rarity": rarity}])
                self.check(record, accepted, None if accepted else ["baseitems", 0, "allocations", 0, "rarity"])

    def test_kinds_of_valid_baseitems_must_be_unique(self):
        # 種別・副種別から ID を引く表では後の ID が先の ID を隠すため、有効なベースアイテムどうしの重複を拒否する。
        second = {**self.sample, "id": self.sample["id"] + 1}
        ok, message = self.validate(self.sample, second)
        self.assertFalse(ok, message)
        self.assertIn("Location: ['baseitems', 1, 'itemkind']", message)
        other = self.changed(second, ["itemkind", "subtype_value"], self.sample["itemkind"]["subtype_value"] + 1)
        ok, message = self.validate(self.sample, other)
        self.assertTrue(ok, message)
        # 名前が空か「異常アイテム」のベースアイテムは、その言語のビルドで表に載らないので重なってもよい。
        for names in ({"ja": "異常アイテム", "en": "Invalid item"}, {"ja": "", "en": ""}):
            with self.subTest(names=names):
                ok, message = self.validate(self.sample, {**second, "name": names})
                self.assertTrue(ok, message)
        # 片方の言語だけ無効なら、もう片方の言語のビルドでは重なる。
        for language, invalid in (("ja", "異常アイテム"), ("en", "Invalid item")):
            with self.subTest(language=language):
                ok, message = self.validate(self.sample, {**second, "name": {**second["name"], language: invalid}})
                self.assertFalse(ok, message)
                self.assertIn("Location: ['baseitems', 1, 'itemkind']", message)


class ArtifactDefinitionValidationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root = Path(__file__).resolve().parents[2]
        cls.loaded, cls.schema_map = load_all_schemas(root / "schema")
        cls.registry = build_schema_registry(cls.loaded)
        cls.document = load_jsonc(root / "lib/edit/ArtifactDefinitions.jsonc")
        sample = next(artifact for artifact in cls.document["artifacts"]
                      if {"parameter_value", "base_ac", "base_dice", "hit_bonus", "damage_bonus", "ac_bonus"} <= artifact.keys())
        # 単独の定義として検証するため、ID は先頭の 1 にする。
        cls.sample = {**sample, "id": 1}
        cls.monraces = load_jsonc(root / "lib/edit/MonraceDefinitions.jsonc")
        cls.baseitem_document = load_jsonc(root / "lib/edit/BaseitemDefinitions.jsonc")

    def validate(self, *artifacts):
        schema_path = self.schema_map["ArtifactDefinitions"]
        document = {"version": self.document["version"], "artifacts": list(artifacts)}
        return validate_document(document, schema_path, self.loaded[schema_path], self.registry)

    def check(self, record, accepted, location=None, reason=None):
        ok, message = self.validate(record)
        self.assertEqual(ok, accepted, message)
        if location is not None:
            self.assertIn(f"Location: {location}", message)
        if reason is not None:
            self.assertIn(reason, message)

    def test_bundled_definitions(self):
        ok, message = self.validate(*self.document["artifacts"])
        self.assertTrue(ok, message)

    def test_integer_representation_matches_reader(self):
        for field in ("id", "parameter_value", "level", "rarity", "weight", "cost", "base_ac", "hit_bonus", "damage_bonus", "ac_bonus"):
            with self.subTest(field=field):
                self.check({**self.sample, field: float(self.sample[field])}, False, ["artifacts", 0, field], "integer JSON value")
        for field in ("type_value", "subtype_value"):
            with self.subTest(field=field):
                base_item = {**self.sample["base_item"], field: float(self.sample["base_item"][field])}
                self.check({**self.sample, "base_item": base_item}, False, ["artifacts", 0, "base_item", field], "integer JSON value")

    def test_ac_and_bonuses_fit_ranges_whose_equipment_sums_do_not_overflow(self):
        # ベースACと修正値は絶対値が255以下の小さな数に限る (装備の合計の見積もりは item-reader-limits.h)。ベースACは負の値を認めない。
        for field, minimum in (("base_ac", 0), ("hit_bonus", -255), ("damage_bonus", -255), ("ac_bonus", -255)):
            with self.subTest(field=field):
                self.check({**self.sample, field: minimum}, True)
                self.check({**self.sample, field: 255}, True)
                self.check({**self.sample, field: minimum - 1}, False, ["artifacts", 0, field])
                self.check({**self.sample, field: 256}, False, ["artifacts", 0, field])

    def test_id_maximum_matches_fixed_artifact_id_storage(self):
        # 固定アーティファクトIDの上限は、IDを格納する型(FixedArtifactId)の上限−1とする。
        maximum = fixed_artifact_id_schema_maximum()
        schema = self.loaded[self.schema_map["ArtifactDefinitions"]]
        self.assertEqual(schema["properties"]["artifacts"]["items"]["properties"]["id"]["maximum"], maximum)
        self.check({**self.sample, "id": maximum + 1}, False, ["artifacts", 0, "id"])

    def test_ids_must_start_at_one_without_gaps(self):
        # 実行時の記録は 1〜件数の ID だけを作るため、0・欠番・重複・逆順を拒否する。
        for first_id in (2, 32766):
            with self.subTest(first_id=first_id):
                self.check({**self.sample, "id": first_id}, False, ["artifacts", 0, "id"], "start at 1")
        self.check({**self.sample, "id": 0}, False, ["artifacts", 0, "id"])
        for second_id in (1, 3, 0):
            with self.subTest(second_id=second_id):
                ok, message = self.validate(self.sample, {**self.sample, "id": second_id})
                self.assertFalse(ok, message)
                self.assertIn("Location: ['artifacts', 1, 'id']", message)
        ok, message = self.validate(self.sample, {**self.sample, "id": 2})
        self.assertTrue(ok, message)

    def test_dice_matches_reader(self):
        for dice in ("1d4", "0d0", "255d255", "0" * 5000 + "1d4"):
            with self.subTest(dice=dice[-8:]):
                self.check({**self.sample, "base_dice": dice}, True)
        for dice in ("d", "1d", "1d4\n", "1d2d3", "+1d4", "2147483648d1", "-1d2", "1d-1", "256d1", "1d256"):
            with self.subTest(dice=dice):
                self.check({**self.sample, "base_dice": dice}, False, ["artifacts", 0, "base_dice"])

    def validate_with_baseitems(self, artifact, baseitems):
        schema_path = self.schema_map["ArtifactDefinitions"]
        document = {"version": self.document["version"], "artifacts": [artifact]}
        companion = {"version": self.baseitem_document["version"], "baseitems": baseitems}
        return validate_document(document, schema_path, self.loaded[schema_path], self.registry,
                                 companions={"BaseitemDefinitions.jsonc": companion})

    def test_base_item_must_be_a_valid_baseitem(self):
        # 生成・鑑定では元のベースアイテムを種別・副種別から引き、無ければ例外で落ちる。
        for field, value in (("type_value", 128), ("subtype_value", 128)):
            with self.subTest(field=field):
                base_item = {**self.sample["base_item"], field: value}
                if field == "type_value":
                    self.check({**self.sample, "base_item": base_item}, False, ["artifacts", 0, "base_item", field])
                else:
                    self.check({**self.sample, "base_item": base_item}, False, ["artifacts", 0, "base_item"], "Reason: base item must be a valid baseitem")

        key = self.sample["base_item"]
        baseitem = next(item for item in self.baseitem_document["baseitems"]
                        if (item["itemkind"]["type_value"], item["itemkind"]["subtype_value"]) == (key["type_value"], key["subtype_value"]))
        ok, message = self.validate_with_baseitems(self.sample, [{**baseitem, "id": 1}])
        self.assertTrue(ok, message)
        # 隣の候補のベースアイテム定義を優先し、同梱定義にあっても候補に無ければ拒否する。
        other = {**baseitem, "id": 1, "itemkind": {"type_value": 127, "subtype_value": 0}, "parameter_value": 0, "cost": 0}
        ok, message = self.validate_with_baseitems(self.sample, [other])
        self.assertFalse(ok, message)
        self.assertIn("Reason: base item must be a valid baseitem", message)
        # どちらかの言語の名前が無効なベースアイテムは、そのビルドで実在しない扱いになる。
        for language, invalid in (("ja", "異常アイテム"), ("en", "Invalid item"), ("ja", ""), ("en", "")):
            with self.subTest(language=language, name=invalid):
                renamed = {**baseitem, "id": 1, "name": {**baseitem["name"], language: invalid}}
                ok, message = self.validate_with_baseitems(self.sample, [renamed])
                self.assertFalse(ok, message)
                self.assertIn("Reason: base item must be a valid baseitem", message)
        # 同じ種別の別の項目が、それぞれの言語で有効なら、どちらのビルドでも実在する。
        japanese_only = {**baseitem, "id": 1, "name": {**baseitem["name"], "en": "Invalid item"}}
        english_only = {**baseitem, "id": 2, "name": {**baseitem["name"], "ja": "異常アイテム"}}
        ok, message = self.validate_with_baseitems(self.sample, [japanese_only, english_only])
        self.assertTrue(ok, message)

    def test_cost_cap_matches_baseitems_and_egos(self):
        maximum = (2**31 - 1) // 32
        for cost in (0, maximum, maximum + 1):
            with self.subTest(cost=cost):
                record = {**self.sample, "cost": cost}
                self.check(record, cost <= maximum, None if cost <= maximum else ["artifacts", 0, "cost"])
                if cost <= maximum:
                    validate_artifact_semantics({"artifacts": [record]})
                else:
                    with self.assertRaises(ValidationError):
                        validate_artifact_semantics({"artifacts": [record]})

    def test_base_item_type_and_subtype_boundaries(self):
        for kind, maximum in ((127, 128), (128, 128), (1, 128), (19, 63), (23, 63),
                              (90, 3), (107, 3), (55, 32), (65, 31), (66, 30)):
            for subtype in (maximum, maximum + 1):
                with self.subTest(kind=kind, subtype=subtype):
                    record = {**self.sample, "base_item": {"type_value": kind, "subtype_value": subtype}}
                    document = {"artifacts": [record]}
                    if kind <= 127 and subtype <= maximum:
                        validate_artifact_semantics(document, {(kind, subtype)})
                    else:
                        with self.assertRaises(ValidationError):
                            validate_artifact_semantics(document, {(kind, subtype)})

    def test_schema_subtype_limits_per_kind_match_baseitems(self):
        # アーティファクトの副種別の上限は、ベースアイテムの schema と同じ種別ごとの if/then を持つ。
        def subtype_limits(schema_name, array, key):
            limits = {}
            for block in self.loaded[self.schema_map[schema_name]]["properties"][array]["items"]["allOf"]:
                then = block["then"].get("properties", {}).get(key, {}).get("properties", {}).get("subtype_value")
                if then is not None:
                    for kind in block["if"]["properties"][key]["properties"]["type_value"]["enum"]:
                        limits[kind] = then["maximum"]
            return limits

        artifact_limits = subtype_limits("ArtifactDefinitions", "artifacts", "base_item")
        self.assertEqual(artifact_limits, subtype_limits("BaseitemDefinitions", "baseitems", "itemkind"))
        self.assertEqual(artifact_limits, {kind: baseitem_subtype_max(kind) for kind in artifact_limits})

    def test_schema_rejects_subtype_over_the_limit_of_its_kind(self):
        schema = self.loaded[self.schema_map["ArtifactDefinitions"]]
        for kind, maximum in ((19, 63), (23, 63), (90, 3), (107, 3), (55, 32), (65, 31), (66, 30), (1, 128), (127, 128)):
            for subtype in (maximum, maximum + 1):
                with self.subTest(kind=kind, subtype=subtype):
                    record = {**self.sample, "base_item": {"type_value": kind, "subtype_value": subtype}}
                    errors = list(validator_for(schema)(schema).iter_errors({"version": 1, "artifacts": [record]}))
                    if subtype <= maximum:
                        self.assertEqual(errors, [])
                    else:
                        self.assertEqual([list(error.path) for error in errors], [["artifacts", 0, "base_item", "subtype_value"]])

    def test_type_value_starts_at_one_like_the_schema(self):
        # 種別 0 の有効なベースアイテムは同梱の定義に無く、ArtifactReader も読み込めないため、CI は schema と同じく 1 から受け付ける。
        self.assertNotIn(0, {kind for kind, _ in collect_valid_baseitem_keys(self.baseitem_document)})
        self.assertEqual(self.loaded[self.schema_map["ArtifactDefinitions"]]["properties"]["artifacts"]["items"]["properties"]
                         ["base_item"]["properties"]["type_value"]["minimum"], 1)
        record = {**self.sample, "base_item": {"type_value": 0, "subtype_value": 0}}
        self.check(record, False, ["artifacts", 0, "base_item", "type_value"])
        with self.assertRaisesRegex(ValidationError, r"type_value must be in 1\.\."):
            validate_artifact_semantics({"artifacts": [record]}, {(0, 0)})

    def test_monrace_validation_checks_artifact_companion(self):
        # モンスター定義の検証は、参照先のアーティファクト定義にも同じ意味検証をかける。
        schema_path = self.schema_map["MonraceDefinitions"]
        companion = {"version": self.document["version"], "artifacts": [{**self.sample, "level": float(self.sample["level"])}]}
        ok, message = validate_document(self.monraces, schema_path, self.loaded[schema_path], self.registry,
                                        companions={"ArtifactDefinitions.jsonc": companion})
        self.assertFalse(ok, message)
        self.assertIn("Invalid artifact definitions", message)
        self.assertIn("integer JSON value", message)


class DefinitionLevelLimitTest(unittest.TestCase):
    def test_level_is_limited_to_the_deepest_reachable_floor(self):
        # ベースアイテム・アーティファクトの生成階と、同じ発動の難易度の計算に使うエゴの level は、MAX_DEPTH - 1 までとする。
        root = Path(__file__).resolve().parents[2]
        header = (root / "src/floor/floor-base-definitions.h").read_text(encoding="utf-8")
        match = re.search(r"constexpr int MAX_DEPTH = (\d+);", header)
        self.assertIsNotNone(match, "MAX_DEPTH not found in floor-base-definitions.h")
        max_depth = int(match.group(1))
        loaded, schema_map = load_all_schemas(root / "schema")
        levels = {
            "BaseitemDefinitions": loaded[schema_map["BaseitemDefinitions"]]["properties"]["baseitems"]["items"]["properties"]["level"],
            "ArtifactDefinitions": loaded[schema_map["ArtifactDefinitions"]]["properties"]["artifacts"]["items"]["properties"]["level"],
        }
        levels["EgoDefinitions"] = loaded[schema_map["EgoDefinitions"]]["definitions"]["ego"]["properties"]["level"]
        for name, level in levels.items():
            with self.subTest(name=name):
                self.assertEqual((level["minimum"], level["maximum"]), (0, max_depth - 1))

    def test_level_boundaries(self):
        root = Path(__file__).resolve().parents[2]
        loaded, schema_map = load_all_schemas(root / "schema")
        registry = build_schema_registry(loaded)
        for name, key in (("BaseitemDefinitions", "baseitems"), ("ArtifactDefinitions", "artifacts")):
            document = load_jsonc(root / "lib/edit" / f"{name}.jsonc")
            sample = {**document[key][0], "id": 1}
            schema_path = schema_map[name]
            for level, accepted in ((127, True), (128, False)):
                with self.subTest(name=name, level=level):
                    ok, message = validate_document({"version": document["version"], key: [{**sample, "level": level}]},
                                                    schema_path, loaded[schema_path], registry)
                    self.assertEqual(ok, accepted, message)
                    if not accepted:
                        self.assertIn(f"Location: {[key, 0, 'level']}", message)


class ItemBonusLimitTest(unittest.TestCase):
    def test_schema_matches_reader_limits(self):
        # schema の範囲が item-reader-limits.h の定数と合っていることを確かめる。
        root = Path(__file__).resolve().parents[2]
        header = (root / "src/definitions-reader/item-reader-limits.h").read_text(encoding="utf-8")
        limits = {name: int(value) for name, value in re.findall(r"constexpr int (ITEM_WEIGHT_MAX|ITEM_BASE_AC_MAX|ITEM_BONUS_MAX) = (\d+);", header)}
        self.assertEqual(set(limits), {"ITEM_WEIGHT_MAX", "ITEM_BASE_AC_MAX", "ITEM_BONUS_MAX"},
                         "ITEM_WEIGHT_MAX / ITEM_BASE_AC_MAX / ITEM_BONUS_MAX not found in item-reader-limits.h")
        loaded, schema_map = load_all_schemas(root / "schema")
        for name, key in (("BaseitemDefinitions", "baseitems"), ("ArtifactDefinitions", "artifacts")):
            properties = loaded[schema_map[name]]["properties"][key]["items"]["properties"]
            with self.subTest(name=name):
                self.assertEqual((properties["weight"]["minimum"], properties["weight"]["maximum"]), (0, limits["ITEM_WEIGHT_MAX"]))
                self.assertEqual((properties["base_ac"]["minimum"], properties["base_ac"]["maximum"]), (0, limits["ITEM_BASE_AC_MAX"]))
                for field in ("hit_bonus", "damage_bonus", "ac_bonus"):
                    self.assertEqual((properties[field]["minimum"], properties[field]["maximum"]), (-limits["ITEM_BONUS_MAX"], limits["ITEM_BONUS_MAX"]))


class ItemTokenListTest(unittest.TestCase):
    def test_schema_token_lists_match_reader_tables(self):
        # フラグと発動の一覧は、BaseitemReader・ArtifactReader が使う C++ の表と同じにする。
        root = Path(__file__).resolve().parents[2]
        flags = load_cpp_tokens(root / "src/definitions-reader/baseitem-tokens-table.cpp")
        activations = load_cpp_tokens(root / "src/object-enchant/activation-info-table.cpp")
        for name, array in (("BaseitemDefinitions", "baseitems"), ("ArtifactDefinitions", "artifacts")):
            with self.subTest(name=name):
                item = load_jsonc(root / "schema" / f"{name}.schema.json")["properties"][array]["items"]["properties"]
                self.assertEqual(set(item["flags"]["items"]["enum"]), flags)
                self.assertEqual(set(item["activate"]["enum"]), activations)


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


class LegendEgoSemanticsTest(unittest.TestCase):
    def test_ego_structure_and_attributes(self):
        from jsonschema.exceptions import ValidationError
        from json_validation.items import extract_baseitem_attributes, extract_ego_attributes, validate_legend_ego
        baseitems = extract_baseitem_attributes({
            "baseitems": [
                {"id": 42, "name": {"ja": "Sword", "en": "Sword"}, "itemkind": {"type_value": 23}},
                {"id": 56, "name": {"ja": "Gold", "en": "Gold"}, "itemkind": {"type_value": 127}},
            ]})
        egos = extract_ego_attributes({"egos": [
            {"id": 65, "rating": 10},
            {"id": 102, "rating": 0},
            {"id": 4, "rating": 30, "flags": ["CURSED"]},
            {"id": 5, "rating": 30, "flags": ["HEAVY_CURSE"]},
            {"id": 6, "rating": 30, "flags": ["PERMA_CURSE"]},
        ]})
        # 罠との同居は品と罠の判定 (validate_legend_object_trap) で拒否するので、エゴの判定では受け付ける。
        accepted = ({}, {"object": 42, "ego": 65}, {"object": 42, "ego": {"random": True}, "trap": "NONE"},
                    {"object": 42, "ego": 65, "trap": "TRAP_PIT"},
                    {"object": 42, "ego": {"random": True}, "trap": {"random": True}})
        rejected = (
            {"object": 42, "ego": 1}, {"object": 42, "ego": 255},
            *({"object": 42, "ego": ego} for ego in (102, 4, 5, 6)),
            {"ego": 65}, {"object": {"random": True}, "ego": 65},
            {"object": {"questReward": True}, "ego": 65},
            {"object": 56, "ego": 65},
        )
        for cell in accepted:
            validate_legend_ego(cell, baseitems, egos, ["legend", "#"])
        for cell in rejected:
            with self.subTest(cell=cell), self.assertRaises(ValidationError):
                validate_legend_ego(cell, baseitems, egos, ["legend", "#"])
if __name__ == "__main__":
    unittest.main()
