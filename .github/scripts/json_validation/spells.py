"""呪文定義の意味検査と、職業魔法が参照するタグと巻の収集。"""

from jsonschema import ValidationError

from json_validation.companions import require_integer


def collect_spell_tags(spells: dict) -> dict[str, set[str]]:
    """領域ごとに、職業魔法の定義から参照できる呪文タグを集める。"""
    tag_ids = {}
    for realm in spells["realms"]:
        realm_tag_ids = tag_ids.setdefault(realm["name"], {})
        for book in realm["books"]:
            for spell in book["spells"]:
                realm_tag_ids[spell["spell_tag"]] = spell["spell_id"]
    tags = {}
    for realm, realm_tag_ids in tag_ids.items():
        ids = set(realm_tag_ids.values())
        # Undefined slots also have empty tags, and get_spell_id returns the first match.
        # An empty tag is referenceable only when every lower slot has a definition.
        tags[realm] = {tag for tag, spell_id in realm_tag_ids.items()
                       if tag or all(lower_id in ids for lower_id in range(spell_id))}
    return tags


SPELLS_IN_BOOK = 8
MAX_BOOKS_IN_REALM = 4
SPELLS_IN_REALM = SPELLS_IN_BOOK * MAX_BOOKS_IN_REALM


def collect_spell_books(spells: dict) -> dict[tuple[str, str], int]:
    """(領域, 呪文タグ) から呪文の載っている巻 (1〜4) を引く表を作る。同じタグは get_spell_id と同じく ID の小さい方を採る。"""
    books = {}
    for realm in spells["realms"]:
        for book in realm["books"]:
            for spell in book["spells"]:
                key = (realm["name"], spell["spell_tag"])
                spell_book = spell["spell_id"] // SPELLS_IN_BOOK + 1
                books[key] = min(books.get(key, spell_book), spell_book)
    return books


SPELL_BASE_FIELDS = ("learn_level", "mana_cost", "difficulty", "first_cast_exp_rate")


def validate_spell_semantics(data: dict, required_realms: list[str] | None = None) -> None:
    """Reject strict integer failures, overwrites, ambiguous tag lookups and spells outside the book of their ID.

    required_realms を渡すと、その領域すべてに全魔法 (呪文ID 0〜31) がそろっていることも確かめる。
    読み込みは、定義の無い枠があると起動時にエラーにする (SpellReader::validate_all_defined)。
    """
    # info_validate_version は 2.0 を整数として受け付けない。
    require_integer(data["version"], ["version"])
    realm_ids = {}
    realm_tags = {}
    for realm_index, realm in enumerate(data["realms"]):
        ids = realm_ids.setdefault(realm["name"], set())
        tags = realm_tags.setdefault(realm["name"], set())
        for book_index, book in enumerate(realm["books"]):
            if book_index >= MAX_BOOKS_IN_REALM:
                raise ValidationError(f"a realm has at most {MAX_BOOKS_IN_REALM} books",
                                      path=["realms", realm_index, "books", book_index])
            for spell_index, spell in enumerate(book["spells"]):
                path = ["realms", realm_index, "books", book_index, "spells", spell_index, "spell_id"]
                require_integer(spell["spell_id"], path)
                if spell["spell_id"] in ids:
                    raise ValidationError("spell IDs must be unique within each realm", path=path)
                ids.add(spell["spell_id"])
                tag_path = path[:-1] + ["spell_tag"]
                if spell["spell_tag"] in tags:
                    raise ValidationError("spell tags must be unique within each realm", path=tag_path)
                tags.add(spell["spell_tag"])
                # 魔法がどの魔法書に載るかは呪文ID で決まる (呪文ID を SPELLS_IN_BOOK で割った商)
                if spell["spell_id"] // SPELLS_IN_BOOK != book_index:
                    raise ValidationError(
                        f"spell ID {spell['spell_id']} must be listed in book {spell['spell_id'] // SPELLS_IN_BOOK + 1} of the realm",
                        path=path)
                for field in SPELL_BASE_FIELDS:
                    require_integer(spell[field], path[:-1] + [field])
    for realm_name in required_realms or []:
        missing = sorted(set(range(SPELLS_IN_REALM)) - realm_ids.get(realm_name, set()))
        if missing:
            raise ValidationError(f"realm {realm_name} must define every spell ID; missing: {missing}", path=["realms"])


def spell_realm_names(schema: dict) -> list[str]:
    """SpellDefinitions のスキーマから、定義できる領域名の一覧を読む。"""
    return schema["properties"]["realms"]["items"]["properties"]["name"]["enum"]
