"""固定マップの記号判定が、宝物庫・荒野・町・クエストで同じ関数を使うことを確かめる。"""
from pathlib import Path
import unittest
from unittest.mock import patch

from jsonschema import ValidationError

from json_validation.cpp_source import REPOSITORY_ROOT
from json_validation.map_symbols import is_fixed_map_symbol, is_town_map_symbol
from json_validation.quests import validate_quest_layout_semantics, validate_quest_semantics
from json_validation.towns import validate_town_map_semantics, validate_town_preferences_semantics
from json_validation.vaults import validate_vault_semantics
from json_validation.wilderness import validate_wilderness_semantics

# 町のマップの地物の記号が不正な時の文言。':' '/' '\' も印字できる1文字なので、使えない記号を挙げる。
TOWN_FEATURE_SYMBOL_MESSAGE = "feature symbol must be exactly one printable ASCII character other than ':', '/' and '\\'"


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
