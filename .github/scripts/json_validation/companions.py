"""付随定義を schema と意味検査まで済ませて読む。

load_companion_ids は、同じモジュールの load_validated_companion を名前で呼ぶ。
読み込み関数を差し替えたとき、キャッシュの内側もその関数を使う。
"""

import hashlib
from collections import OrderedDict
from collections.abc import Callable
from pathlib import Path
from urllib.parse import urljoin

from jsonschema import ValidationError, validate
from referencing import Registry

from json_validation.loading import load_jsonc


def require_integer(value, path: list) -> None:
    # JSON Schema accepts 1.0 as an integer; info_set_integer rejects it.
    if type(value) is not int:
        raise ValidationError("expected an integer JSON value", path=path)


def find_companion_path(schema_path: Path, data_path: Path, name: str) -> Path:
    """隣接する候補定義を優先し、なければ同梱定義のパスを返す。"""
    companion_path = data_path.parent / f"{name}.jsonc"
    if not companion_path.exists():
        companion_path = schema_path.resolve().parent.parent / "lib/edit" / f"{name}.jsonc"
    return companion_path


def load_validated_companion(schema_path: Path, data_path: Path, registry: Registry,
                             name: str, label: str, semantic_validator: Callable[[dict], None],
                             *, selected_path: Path | None = None) -> dict:
    """隣接する候補定義を優先し、schemaと意味検証を終えた付随データを返す。"""
    companion_path = selected_path if selected_path is not None else find_companion_path(schema_path, data_path, name)
    companion = load_jsonc(companion_path)
    companion_schema_path = schema_path.parent / f"{name}.schema.json"
    companion_schema = load_jsonc(companion_schema_path)
    schema_uri = companion_schema_path.resolve().as_uri()
    absolute_schema = {**companion_schema, "$id": urljoin(schema_uri, companion_schema.get("$id", schema_uri))}
    try:
        validate(instance=companion, schema=absolute_schema, registry=registry)
        semantic_validator(companion)
    except ValidationError as e:
        raise ValueError(f"Invalid {label} definitions in {companion_path}: {e.message}; Location: {list(e.path)}") from e
    return companion


# 小さなID集合だけを保持し、一時候補の検証を繰り返しても保持件数を制限する。
_companion_id_cache = OrderedDict()
MAX_COMPANION_ID_CACHE_ENTRIES = 16


def companion_digest(path: Path) -> bytes:
    """時刻・サイズが同じ書換えも検出し、大きな参照定義は分割してハッシュする。"""
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(65536), b""):
            digest.update(block)
    return digest.digest()


def load_companion_ids(schema_path: Path, data_path: Path, registry: Registry, name: str, label: str,
                       extract: Callable[[dict], frozenset | dict]) -> frozenset | dict:
    """同じ内容・schema・検証コンテキストの付随定義から作ったID集合を再利用する。"""
    companion_path = find_companion_path(schema_path, data_path, name).resolve()
    companion_schema_path = (schema_path.parent / f"{name}.schema.json").resolve()
    key = (companion_path, companion_schema_path, extract)
    fingerprint = (companion_digest(companion_path), companion_digest(companion_schema_path))
    cached = _companion_id_cache.get(key)
    if cached is not None and cached[0] is registry and cached[1] == fingerprint:
        _companion_id_cache.move_to_end(key)
        return cached[2]

    # 検証と集合作りを1回で済ませるため、検証関数として渡した extract の結果を受け取る。
    extracted = []
    load_validated_companion(schema_path, data_path, registry, name, label, lambda data: extracted.append(extract(data)),
                             selected_path=companion_path)
    ids = extracted[0]
    # 読込中に更新された場合は、異なる内容のキーでキャッシュしない。
    if fingerprint == (companion_digest(companion_path), companion_digest(companion_schema_path)):
        _companion_id_cache[key] = (registry, fingerprint, ids)
        _companion_id_cache.move_to_end(key)
        if len(_companion_id_cache) > MAX_COMPANION_ID_CACHE_ENTRIES:
            _companion_id_cache.popitem(last=False)
    return ids
