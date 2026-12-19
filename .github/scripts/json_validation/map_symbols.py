"""固定マップと町の地図で使う記号の判定。

呼び出し側は map_symbols.is_fixed_map_symbol のように属性で呼ぶ。
名前を各モジュールへ束縛すると、判定を差し替えても呼び出し側に届かない。
"""


def is_fixed_map_symbol(character: str) -> bool:
    """固定マップの記号（印字可能なASCIIの1文字）か。dungeon-grid.h の is_fixed_map_symbol と揃える。"""
    # C++ は1文字（unsigned char）を受け取る。文字列どうしの比較では "AB" なども範囲に入るため、1文字に限る。
    return len(character) == 1 and " " <= character <= "~"


def is_town_map_symbol(symbol: str) -> bool:
    """町の地図の記号か。固定マップの記号（空白を含む印字可能なASCIIの1文字）のうち、
    旧形式の区切りの文字（コロン・スラッシュ・バックスラッシュ）を除く。

    TownMapReader の地物の記号（featureRules の symbol）と TownPreferencesReader の共通の凡例のキーで同じ規則を使う。
    """
    return is_fixed_map_symbol(symbol) and symbol not in ":/\\"
