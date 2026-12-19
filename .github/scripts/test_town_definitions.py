"""町の共通凡例、町一覧、町地図の意味検証を確かめる。"""
import copy
import re
from pathlib import Path
import unittest

from jsonschema import ValidationError

from json_validation.loading import load_jsonc
from json_validation.towns import (BUILDING_MEMBERSHIP_FIELD_MAXIMUMS, validate_town_map_semantics,
                                   validate_town_preferences_semantics)
from json_validation_test_helper import make_wilderness, validate_document

# 町のマップの地物の記号が不正な時の文言。':' '/' '\' も印字できる1文字なので、使えない記号を挙げる。
TOWN_FEATURE_SYMBOL_MESSAGE = "feature symbol must be exactly one printable ASCII character other than ':', '/' and '\\'"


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


class TownDefinitionListCrossReferenceTest(unittest.TestCase):
    def setUp(self):
        self.schema_path = Path(__file__).resolve().parents[2] / "schema/TownDefinitionList.schema.json"
        self.schema = load_jsonc(self.schema_path)
        self.data = load_jsonc(Path(__file__).resolve().parents[2] / "lib/edit/TownDefinitionList.jsonc")

    def validate(self, data, wilderness=None):
        companions = {"WildernessDefinition.jsonc": wilderness} if wilderness is not None else None
        return validate_document(data, self.schema_path, self.schema, filename="TownDefinitionList.jsonc", companions=companions)

    def test_bundled_list_matches_the_wilderness(self):
        ok, message = self.validate(self.data)
        self.assertTrue(ok, message)

    def test_every_wilderness_town_needs_a_town_map(self):
        # 今いる町が一覧に無いと、TownDefinitionListReaderは読み込みを失敗させる。
        data = copy.deepcopy(self.data)
        del data["towns"]["3"]
        ok, message = self.validate(data)
        self.assertFalse(ok, message)
        self.assertIn("wilderness towns [3] must have a town map", message)
        # 足りない町はまとめて報告する。
        del data["towns"]["5"]
        ok, message = self.validate(data)
        self.assertFalse(ok, message)
        self.assertIn("wilderness towns [3, 5] must have a town map", message)

    def test_keys_must_be_wilderness_towns_or_the_obsoleted_rlyeh_town(self):
        data = copy.deepcopy(self.data)
        data["towns"]["7"] = "towns/02_Telmora.jsonc"
        ok, message = self.validate(data)
        self.assertFalse(ok, message)
        self.assertIn("Location: ['towns', '7']", message)
        # 旧海底都市（6）は荒野に無くても書いてよく、無くてもよい。
        data = copy.deepcopy(self.data)
        del data["towns"]["6"]
        ok, message = self.validate(data)
        self.assertTrue(ok, message)

    def test_adjacent_wilderness_definition_takes_precedence(self):
        # 隣の候補の荒野に町6があれば、町6の地図も荒野の町として要る。
        wilderness = make_wilderness()
        wilderness["towns"].append({"id": 6, "name": {"ja": "街", "en": "Town"}})
        data = copy.deepcopy(self.data)
        ok, message = self.validate(data, wilderness)
        self.assertTrue(ok, message)
        del data["towns"]["6"]
        ok, message = self.validate(data, wilderness)
        self.assertFalse(ok, message)
        self.assertIn("wilderness towns [6] must have a town map", message)


if __name__ == "__main__":
    unittest.main()
