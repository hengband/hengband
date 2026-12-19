"""C++ のソースから定数、列挙、トークンを読む。

import しただけではリポジトリのファイルを読まない。
定数の評価は、その値を使う側が呼び出したときに行う。
"""

import ast
import re
from pathlib import Path

# このファイルは .github/scripts/json_validation/ にある。リポジトリのルートは 3 つ上である。
REPOSITORY_ROOT = Path(__file__).resolve().parents[3]

# C++ の整数型の上下限。型の上下限はプロジェクトの定数ではないため、C++ のソースから読まずに名前を付けて持つ。
INT16_MIN = -(1 << 15)
INT16_MAX = (1 << 15) - 1
INT_MIN = -(1 << 31)
INT_MAX = (1 << 31) - 1
CPP_INTEGER_TYPE_LIMITS = {
    "uint8_t": (0, (1 << 8) - 1),
    "short": (INT16_MIN, INT16_MAX),
    "int16_t": (INT16_MIN, INT16_MAX),
    "int": (INT_MIN, INT_MAX),
    "int32_t": (INT_MIN, INT_MAX),
}


def strip_cpp_comments(source: str) -> str:
    return re.sub(r'/\*.*?\*/|//[^\n]*', '', source, flags=re.DOTALL)


def load_cpp_enum_values(enum_path: Path, enum_name: str) -> dict[str, int]:
    """Read the enumerator values of a C++ enum class: an explicit "= N", or the previous value + 1."""
    enum_source = enum_path.read_text(encoding="utf-8")
    enum_match = re.search(rf'enum class {re.escape(enum_name)}\b[^{{;]*\{{([^}}]+)\}}', enum_source)
    if not enum_match:
        raise ValueError(f"{enum_name} definition not found in {enum_path}")
    entries = strip_cpp_comments(enum_match[1])
    enum_ids = {}
    next_id = 0
    for entry in entries.split(','):
        if not entry.strip():
            continue
        match = re.fullmatch(r'\s*([A-Z][A-Z0-9_]*)(?:\s*=\s*(-?\d+))?\s*', entry)
        if not match:
            raise ValueError(f"Unsupported {enum_name} value in {enum_path}: {entry.strip()}")
        name, explicit_id = match.groups()
        if explicit_id is not None:
            next_id = int(explicit_id)
        enum_ids[name] = next_id
        next_id += 1
    return enum_ids


def cpp_integer_type_limits(path: Path, type_name: str) -> tuple[int, int]:
    """C++ の整数型の (最小, 最大) を返す。PRICE などの別名は src/system/h-type.h の typedef から引く。"""
    if type_name in CPP_INTEGER_TYPE_LIMITS:
        return CPP_INTEGER_TYPE_LIMITS[type_name]
    src_dir = next((parent for parent in path.resolve().parents if parent.name == "src"), None)
    if src_dir is None:
        raise ValueError(f"Unknown integer type {type_name} in {path}")
    alias_path = src_dir / "system/h-type.h"
    aliases = re.findall(rf'^\s*typedef\s+(\w+)\s+{re.escape(type_name)}\s*;', alias_path.read_text(encoding="utf-8"), re.MULTILINE)
    if len(aliases) != 1 or aliases[0] not in CPP_INTEGER_TYPE_LIMITS:
        raise ValueError(f"Unknown integer type {type_name} in {path} (not a known typedef in {alias_path})")
    return CPP_INTEGER_TYPE_LIMITS[aliases[0]]


def evaluate_integer_expression(expression: str) -> int:
    """整数・単項の +-・二項の + - * /（C++ と同じく0に向けて切り捨て）と括弧だけの式を計算する。"""
    def evaluate(node) -> int:
        if isinstance(node, ast.Constant) and type(node.value) is int:
            return node.value
        if isinstance(node, ast.UnaryOp) and isinstance(node.op, (ast.UAdd, ast.USub)):
            value = evaluate(node.operand)
            return -value if isinstance(node.op, ast.USub) else value
        if isinstance(node, ast.BinOp) and isinstance(node.op, (ast.Add, ast.Sub, ast.Mult, ast.Div)):
            left, right = evaluate(node.left), evaluate(node.right)
            if isinstance(node.op, ast.Add):
                return left + right
            if isinstance(node.op, ast.Sub):
                return left - right
            if isinstance(node.op, ast.Mult):
                return left * right
            if right == 0:
                raise ValueError("division by zero")
            quotient = abs(left) // abs(right)
            return quotient if (left < 0) == (right < 0) else -quotient
        raise ValueError(f"unsupported expression: {ast.dump(node)}")

    try:
        tree = ast.parse(expression.strip(), mode="eval")
    except SyntaxError as e:
        raise ValueError(f"unsupported expression: {expression.strip()}") from e
    return evaluate(tree.body)


def load_cpp_constant(path: Path, name: str, enums: dict[str, Path] | None = None) -> int:
    """C++ の `constexpr <型> NAME = <式>;` をちょうど1つ見つけ、整数の値を返す。

    式に書けるのは、整数リテラル、std::numeric_limits<型>::min()/max()、enums に場所を渡した列挙子
    （`static_cast<型>(Enum::NAME)`・`enum2i(Enum::NAME)`・`Enum::NAME`）、+ - * / と括弧だけとする。
    見つからない・2つ以上ある・式を解釈できない場合は、ファイルと名前を付けて ValueError にする（既定値で続けない）。
    """
    source = strip_cpp_comments(path.read_text(encoding="utf-8"))
    definitions = re.findall(rf'^\s*constexpr\s+[^=;(){{}}]*?\b{re.escape(name)}\s*=\s*([^;]+);', source, re.MULTILINE)
    if len(definitions) != 1:
        state = "not found" if not definitions else "defined more than once"
        raise ValueError(f"constexpr {name} {state} in {path}")
    expression = definitions[0]
    try:
        def limit(match):
            minimum, maximum = cpp_integer_type_limits(path, match[1])
            return f"({maximum if match[2] == 'max' else minimum})"

        def enumerator(match):
            enum_name, value_name = match[1], match[2]
            if enums is None or enum_name not in enums:
                raise ValueError(f"no location given for enum {enum_name}")
            values = load_cpp_enum_values(enums[enum_name], enum_name)
            if value_name not in values:
                raise ValueError(f"{enum_name}::{value_name} not found in {enums[enum_name]}")
            return f"({values[value_name]})"

        evaluated = re.sub(r'std::numeric_limits<\s*(\w+)\s*>::(min|max)\(\s*\)', limit, expression)
        enumerator_pattern = r'\b([A-Z]\w*)::([A-Z][A-Z0-9_]*)\b'
        evaluated = re.sub(rf'(?:static_cast<\s*\w+\s*>|\benum2i)\(\s*{enumerator_pattern}\s*\)', enumerator, evaluated)
        evaluated = re.sub(enumerator_pattern, enumerator, evaluated)
        return evaluate_integer_expression(evaluated)
    except ValueError as e:
        raise ValueError(f"Cannot evaluate constexpr {name} in {path}: {expression.strip()} ({e})") from e


def load_magic_realm_count(repository_root: Path) -> int:
    """MAX_MAGIC（MAGIC_REALM_RANGE の要素数）を、範囲の両端の RealmType の値から求める。"""
    path = repository_root / "src/realm/realm-types.h"
    source = strip_cpp_comments(path.read_text(encoding="utf-8"))
    if not re.search(r'^\s*constexpr\s+auto\s+MAX_MAGIC\s*=\s*std::ssize\(\s*MAGIC_REALM_RANGE\s*\)\s*;', source, re.MULTILINE):
        raise ValueError(f"constexpr MAX_MAGIC = std::ssize(MAGIC_REALM_RANGE) not found in {path}")
    match = re.search(r'^\s*constexpr\s+auto\s+MAGIC_REALM_RANGE\s*=\s*EnumRangeInclusive\(\s*RealmType::(\w+)\s*,\s*RealmType::(\w+)\s*\)\s*;',
                      source, re.MULTILINE)
    if not match:
        raise ValueError(f"constexpr MAGIC_REALM_RANGE = EnumRangeInclusive(RealmType::..., RealmType::...) not found in {path}")
    values = load_cpp_enum_values(path, "RealmType")
    if match[1] not in values or match[2] not in values:
        raise ValueError(f"MAGIC_REALM_RANGE refers to an undefined RealmType in {path}")
    return values[match[2]] - values[match[1]] + 1


CPP_TOKEN_PATTERN = re.compile(r'^\s*\{\s*"([A-Z][A-Z0-9_]*)"\s*,', re.MULTILINE)


def load_cpp_tokens(path: Path) -> set[str]:
    tokens = set(CPP_TOKEN_PATTERN.findall(path.read_text(encoding="utf-8")))
    if not tokens:
        raise ValueError(f"No definition tokens found in {path}")
    return tokens


def load_cpp_map_keys(path: Path, table: str) -> set[str]:
    """指定したC++辞書のキーだけを読む。隣の辞書やコメントは含めない。"""
    source = path.read_text(encoding="utf-8")
    match = re.search(r'\b' + re.escape(table) + r'\s*=\s*\{(.*?)^\};', source, re.DOTALL | re.MULTILINE)
    if not match:
        raise ValueError(f"Definition table {table} not found in {path}")
    keys = set(re.findall(r'^\s*\{\s*"([^"\\]+)"\s*,', match[1], re.MULTILINE))
    if not keys:
        raise ValueError(f"No definition tokens found in {table}: {path}")
    return keys
