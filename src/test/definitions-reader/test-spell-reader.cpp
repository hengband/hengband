#include "definitions-reader/parse-error-types.h"
#include "definitions-reader/spell-reader.h"
#include "system/spell-info-list.h"
#include "test/definitions-reader/parse-result-helpers.h"
#include "test/definitions-reader/scoped-reader-state.h"
#include "test/system/spell-info-list-test-access.h"
#include "util/enum-converter.h"
#include <doctest/doctest.h>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

TEST_CASE("SpellReader requires arrays for books and spells")
{
    const test::ScopedReaderState reader_state;
    SpellReader::Session session;
    auto &spells = SpellInfoList::get_instance();
    nlohmann::json data = { { "name", "LIFE" }, { "books", nlohmann::json::array() } };

    CHECK_UNARY(SpellReader(data, spells, session).read().has_value());

    data["books"] = nlohmann::json::array({ { { "spells", nlohmann::json::array() } } });
    CHECK_UNARY(SpellReader(data, spells, session).read().has_value());

    // A JSON object is iterable too, so these used to be accepted as record arrays.
    data["books"] = { { "first", { { "spells", nlohmann::json::array() } } } };
    CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::INVALID_TYPE);

    data["books"] = nlohmann::json::array({ { { "spells", nlohmann::json::object() } } });
    CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::INVALID_TYPE);
}

namespace {
nlohmann::json make_spell(int id, const std::string &tag)
{
    return {
        { "spell_id", id },
        { "spell_tag", tag },
        { "name", { { "ja", tag }, { "en", tag } } },
        { "description", { { "ja", tag + " description" }, { "en", tag + " description" } } },
        { "learn_level", 10 },
        { "mana_cost", 20 },
        { "difficulty", 30 },
        { "first_cast_exp_rate", 40 },
    };
}

void check_same_base(const SpellInfo &actual, const SpellInfo &expected)
{
    CHECK_EQ(actual.base.is_learnable(), expected.base.is_learnable());
    if (actual.base.is_learnable() && expected.base.is_learnable()) {
        CHECK_EQ(actual.base.get_learn_level(), expected.base.get_learn_level());
    }
    CHECK_EQ(actual.base.smana, expected.base.smana);
    CHECK_EQ(actual.base.sfail, expected.base.sfail);
    CHECK_EQ(actual.base.sexp, expected.base.sexp);
}

nlohmann::json make_realm(const std::string &name, const nlohmann::json &first, const nlohmann::json &second)
{
    return { { "name", name }, { "books", nlohmann::json::array({
                                              { { "spells", first } },
                                              { { "spells", second } },
                                          }) } };
}

std::vector<SpellInfo> snapshot_spells(const SpellInfoList &spells)
{
    std::vector<SpellInfo> saved;
    for (int realm = 0; realm < enum2i(RealmType::MAX); ++realm) {
        for (int id = 0; id < SPELLS_IN_REALM; ++id) {
            saved.push_back(spells.get_spell_info(i2enum<RealmType>(realm), id));
        }
    }
    return saved;
}

void check_spells_unchanged(const SpellInfoList &spells, const std::vector<SpellInfo> &saved)
{
    const auto actual = snapshot_spells(spells);
    REQUIRE_EQ(actual.size(), saved.size());
    for (size_t i = 0; i < saved.size(); ++i) {
        CHECK_EQ(actual[i].idx, saved[i].idx);
        CHECK_EQ(actual[i].tag, saved[i].tag);
        CHECK_EQ(actual[i].name, saved[i].name);
        CHECK_EQ(actual[i].description, saved[i].description);
        check_same_base(actual[i], saved[i]);
    }
}
}

TEST_CASE("SpellReader commits all books only after the whole realm succeeds")
{
    auto &spells = SpellInfoList::get_instance();
    const test::ScopedReaderState reader_state;
    SpellReader::Session session;
    const test::SpellInfoListTestAccess spell_state;

    nlohmann::json data = {
        { "name", "LIFE" },
        { "books", nlohmann::json::array({
                       { { "spells", nlohmann::json::array({ make_spell(0, "old-zero"), make_spell(1, "old-one") }) } },
                       { { "spells", nlohmann::json::array({ make_spell(8, "old-eight") }) } },
                   }) },
    };
    REQUIRE_UNARY(SpellReader(data, spells, session).read().has_value());
    auto other = SpellInfo();
    other.idx = 3;
    other.tag = "other-realm";
    spells.set_spell_info(RealmType::SORCERY, 3, std::move(other));

    std::vector<std::vector<SpellInfo>> saved;
    for (int realm = 0; realm < enum2i(RealmType::MAX); ++realm) {
        auto &snapshot = saved.emplace_back();
        for (int id = 0; id < SPELLS_IN_REALM; ++id) {
            snapshot.push_back(spells.get_spell_info(i2enum<RealmType>(realm), id));
        }
    }
    const auto check_unchanged = [&] {
        for (int realm = 0; realm < enum2i(RealmType::MAX); ++realm) {
            for (int id = 0; id < SPELLS_IN_REALM; ++id) {
                const auto &actual = spells.get_spell_info(i2enum<RealmType>(realm), id);
                const auto &expected = saved[realm][id];
                CHECK_EQ(actual.idx, expected.idx);
                CHECK_EQ(actual.tag, expected.tag);
                CHECK_EQ(actual.name, expected.name);
                CHECK_EQ(actual.description, expected.description);
                check_same_base(actual, expected);
            }
        }
        CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "old-zero"), 0);
        CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "old-one"), 1);
        CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "old-eight"), 8);
        CHECK_UNARY_FALSE(spells.get_spell_id(RealmType::LIFE, "new-zero"));
        CHECK_UNARY_FALSE(spells.get_spell_id(RealmType::LIFE, "new-two"));
    };

    data["books"][0]["spells"] = nlohmann::json::array({ make_spell(0, "new-zero"), make_spell(2, "new-two") });
    SUBCASE("a later spell in the same book is invalid")
    {
        auto invalid = make_spell(4, "invalid");
        invalid.erase("description");
        data["books"][0]["spells"].push_back(invalid);
        CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::TOO_FEW_ARGUMENTS);
        check_unchanged();
    }
    SUBCASE("a spell in a later book is invalid")
    {
        data["books"][1]["spells"][0]["spell_id"] = 32;
        CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::INVALID_VALUE);
        check_unchanged();
    }
    SUBCASE("a later book has an invalid spells container")
    {
        data["books"][1]["spells"] = nlohmann::json::object();
        CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::INVALID_TYPE);
        check_unchanged();
    }
    SUBCASE("successful reload preserves unspecified spells and other realms")
    {
        SpellReader::Session reload_session;
        data["books"][0]["spells"][0] = make_spell(0, "last-zero");
        data["books"][1]["spells"] = nlohmann::json::array({ make_spell(8, "new-eight") });
        REQUIRE_UNARY(SpellReader(data, spells, reload_session).read().has_value());
        CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "last-zero"), 0);
        CHECK_UNARY_FALSE(spells.get_spell_id(RealmType::LIFE, "old-zero"));
        CHECK_UNARY_FALSE(spells.get_spell_id(RealmType::LIFE, "new-zero"));
        CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "new-two"), 2);
        CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "new-eight"), 8);
        CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "old-one"), 1);
        CHECK_EQ(spells.get_spell_id(RealmType::SORCERY, "other-realm"), 3);
        CHECK_EQ(spells.get_spell_info(RealmType::LIFE, 0).name, "last-zero");
        CHECK_EQ(spells.get_spell_info(RealmType::LIFE, 0).description, "last-zero description");
        CHECK_EQ(spells.get_spell_info(RealmType::LIFE, 2).idx, 2);
        CHECK_EQ(spells.get_spell_info(RealmType::LIFE, 8).name, "new-eight");
        data["books"] = nlohmann::json::array();
        CHECK_UNARY(SpellReader(data, spells, reload_session).read().has_value());
        CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "last-zero"), 0);
    }
}

/*!
 * @brief 内部の各解析エラーを伝播し、先行する呪文書を含む既存定義の部分更新を防ぐ
 */
TEST_CASE("SpellReader propagates helper errors without publishing staged spells")
{
    const test::ScopedReaderState reader_state;
    SpellReader::Session session;
    const test::SpellInfoListTestAccess spell_state;
    auto &spells = SpellInfoList::get_instance();
    nlohmann::json original = {
        { "name", "LIFE" },
        { "books", nlohmann::json::array({
                       { { "spells", nlohmann::json::array({ make_spell(0, "old-zero") }) } },
                       { { "spells", nlohmann::json::array({ make_spell(8, "old-eight") }) } },
                   }) },
    };
    REQUIRE_UNARY(SpellReader(original, spells, session).read().has_value());
    auto other = SpellInfo();
    other.idx = 3;
    other.tag = "other-realm";
    spells.set_spell_info(RealmType::SORCERY, 3, std::move(other));
    auto replacement = original;
    replacement["books"][0]["spells"][0] = make_spell(0, "new-zero");
    replacement["books"][1]["spells"][0] = make_spell(8, "new-eight");

    struct InvalidField {
        const char *path;
        nlohmann::json value;
        ParseErrorType error;
    };
    const std::vector<InvalidField> invalid_fields = {
        { "", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/name", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/name", "UNKNOWN_REALM", ParseErrorType::INVALID_FLAG },
        { "/books", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/books", nlohmann::json::object(), ParseErrorType::INVALID_TYPE },
        { "/books/1", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/books/1", 7, ParseErrorType::INVALID_TYPE },
        { "/books/1/spells", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/books/1/spells", nlohmann::json::object(), ParseErrorType::INVALID_TYPE },
        { "/books/1/spells/0", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/books/1/spells/0", 7, ParseErrorType::INVALID_TYPE },
        { "/books/1/spells/0/spell_id", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/books/1/spells/0/spell_id", 32, ParseErrorType::INVALID_VALUE },
        { "/books/1/spells/0/spell_id", true, ParseErrorType::INVALID_TYPE },
        { "/books/1/spells/0/spell_tag", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/books/1/spells/0/name", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/books/1/spells/0/name", 7, ParseErrorType::INVALID_TYPE },
        { "/books/1/spells/0/description", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/books/1/spells/0/description", 7, ParseErrorType::INVALID_TYPE },
        { "/books/1/spells/0/learn_level", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/books/1/spells/0/learn_level", 0, ParseErrorType::INVALID_VALUE },
        { "/books/1/spells/0/mana_cost", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/books/1/spells/0/mana_cost", "5", ParseErrorType::INVALID_TYPE },
        { "/books/1/spells/0/difficulty", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/books/1/spells/0/difficulty", 101, ParseErrorType::INVALID_VALUE },
        { "/books/1/spells/0/first_cast_exp_rate", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/books/1/spells/0/first_cast_exp_rate", 1.5, ParseErrorType::INVALID_TYPE },
    };
    for (const auto &invalid : invalid_fields) {
        CAPTURE(invalid.path);
        CAPTURE(invalid.value.dump());
        auto candidate = replacement;
        candidate[nlohmann::json::json_pointer(invalid.path)] = invalid.value;
        CHECK_EQ(test::to_error_code(SpellReader(candidate, spells, session).read()), invalid.error);
        CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "old-zero"), 0);
        CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "old-eight"), 8);
        CHECK_UNARY_FALSE(spells.get_spell_id(RealmType::LIFE, "new-zero"));
        CHECK_UNARY_FALSE(spells.get_spell_id(RealmType::LIFE, "new-eight"));
        CHECK_EQ(spells.get_spell_info(RealmType::LIFE, 0).name, "old-zero");
        CHECK_EQ(spells.get_spell_info(RealmType::LIFE, 8).description, "old-eight description");
        CHECK_EQ(spells.get_spell_id(RealmType::SORCERY, "other-realm"), 3);
    }
    SpellReader::Session reload_session;
    REQUIRE_UNARY(SpellReader(replacement, spells, reload_session).read().has_value());
    CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "new-zero"), 0);
    CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "new-eight"), 8);
    CHECK_EQ(spells.get_spell_id(RealmType::SORCERY, "other-realm"), 3);
}

TEST_CASE("SpellReader rejects duplicate IDs within a realm record")
{
    const test::ScopedReaderState reader_state;
    const test::SpellInfoListTestAccess spell_state;
    auto &spells = SpellInfoList::get_instance();
    SpellReader::Session seed_session;
    auto seed = make_realm("LIFE", nlohmann::json::array({ make_spell(0, "old-zero") }), nlohmann::json::array());
    REQUIRE_UNARY(SpellReader(seed, spells, seed_session).read().has_value());
    const auto saved = snapshot_spells(spells);
    SpellReader::Session session;
    auto data = make_realm("LIFE", nlohmann::json::array({ make_spell(0, "new-zero"), make_spell(2, "new-two") }), nlohmann::json::array());
    SUBCASE("first book")
    {
        data["books"][0]["spells"].push_back(make_spell(0, "duplicate-id"));
    }
    SUBCASE("second book")
    {
        data["books"][1]["spells"] = nlohmann::json::array({ make_spell(8, "new-eight"), make_spell(8, "duplicate-id") });
    }
    CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::NON_SEQUENTIAL_RECORDS);
    check_spells_unchanged(spells, saved);
    // 失敗したレコードで見たID・タグを、セッションに残さない。
    data["books"][0]["spells"] = nlohmann::json::array({ make_spell(0, "new-zero"), make_spell(2, "new-two") });
    data["books"][1]["spells"] = nlohmann::json::array();
    CHECK_UNARY(SpellReader(data, spells, session).read().has_value());
}

TEST_CASE("SpellReader rejects duplicate tags within a realm record")
{
    const test::ScopedReaderState reader_state;
    const test::SpellInfoListTestAccess spell_state;
    auto &spells = SpellInfoList::get_instance();
    const auto saved = snapshot_spells(spells);
    SpellReader::Session session;
    auto data = make_realm("LIFE", nlohmann::json::array({ make_spell(0, "shared-tag") }), nlohmann::json::array());
    SUBCASE("same book")
    {
        data["books"][0]["spells"].push_back(make_spell(1, "shared-tag"));
    }
    SUBCASE("different books")
    {
        data["books"][1]["spells"].push_back(make_spell(9, "shared-tag"));
    }
    CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::INVALID_VALUE);
    check_spells_unchanged(spells, saved);
    data["books"][0]["spells"] = nlohmann::json::array({ make_spell(0, "shared-tag") });
    data["books"][1]["spells"] = nlohmann::json::array({ make_spell(9, "unique-tag") });
    CHECK_UNARY(SpellReader(data, spells, session).read().has_value());
}

TEST_CASE("SpellReader requires each spell to be listed in the book of its ID")
{
    const test::ScopedReaderState reader_state;
    const test::SpellInfoListTestAccess spell_state;
    auto &spells = SpellInfoList::get_instance();
    const auto saved = snapshot_spells(spells);
    SpellReader::Session session;
    auto data = make_realm("LIFE", nlohmann::json::array({ make_spell(0, "zero"), make_spell(7, "seven") }), nlohmann::json::array({ make_spell(8, "eight"), make_spell(15, "fifteen") }));
    data["books"].push_back({ { "spells", nlohmann::json::array({ make_spell(16, "sixteen") }) } });
    data["books"].push_back({ { "spells", nlohmann::json::array({ make_spell(31, "thirty-one") }) } });

    SUBCASE("every spell is in its own book")
    {
        REQUIRE_UNARY(SpellReader(data, spells, session).read().has_value());
        CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "fifteen"), 15);
        CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "thirty-one"), 31);
    }
    SUBCASE("a spell of the second book is listed in the first book")
    {
        data["books"][0]["spells"].push_back(make_spell(9, "nine"));
        CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::INVALID_VALUE);
        check_spells_unchanged(spells, saved);
    }
    SUBCASE("a spell of the first book is listed in the fourth book")
    {
        data["books"][3]["spells"].push_back(make_spell(1, "one"));
        CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::INVALID_VALUE);
        check_spells_unchanged(spells, saved);
    }
    SUBCASE("a fifth book is listed")
    {
        data["books"].push_back({ { "spells", nlohmann::json::array() } });
        CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::INVALID_VALUE);
        check_spells_unchanged(spells, saved);
    }
}

TEST_CASE("SpellReader::validate_all_defined requires every spell of every realm")
{
    const test::ScopedReaderState reader_state;
    const test::SpellInfoListTestAccess spell_state;
    auto &spells = SpellInfoList::get_instance();
    SpellReader::Session session;
    CHECK_EQ(test::to_error_code(SpellReader::validate_all_defined(session)), ParseErrorType::TOO_FEW_ARGUMENTS);

    // 1 つの領域の最後の魔法だけを抜いておく
    const auto make_full_realm = [](const std::string &name, int count) {
        nlohmann::json data = { { "name", name }, { "books", nlohmann::json::array() } };
        for (auto id = 0; id < count; id++) {
            if (id % SPELLS_IN_BOOK == 0) {
                data["books"].push_back({ { "spells", nlohmann::json::array() } });
            }
            data["books"].back()["spells"].push_back(make_spell(id, name + std::to_string(id)));
        }
        return data;
    };
    const std::string short_realm = "HEX";
    for (const auto &[name, realm] : realms_list) {
        const auto data = make_full_realm(std::string(name), name == short_realm ? SPELLS_IN_REALM - 1 : SPELLS_IN_REALM);
        REQUIRE_UNARY(SpellReader(data, spells, session).read().has_value());
    }
    CHECK_EQ(test::to_error_code(SpellReader::validate_all_defined(session)), ParseErrorType::TOO_FEW_ARGUMENTS);

    // 抜けていた魔法を別のレコードで足すと、そろう
    nlohmann::json rest = { { "name", short_realm }, { "books", nlohmann::json::array() } };
    for (auto book = 0; book < SPELLS_IN_REALM / SPELLS_IN_BOOK; book++) {
        rest["books"].push_back({ { "spells", nlohmann::json::array() } });
    }
    rest["books"].back()["spells"].push_back(make_spell(SPELLS_IN_REALM - 1, "last"));
    REQUIRE_UNARY(SpellReader(rest, spells, session).read().has_value());
    CHECK_UNARY(SpellReader::validate_all_defined(session).has_value());
}

TEST_CASE("SpellReader rejects duplicate IDs and tags across realm records in one session")
{
    const test::ScopedReaderState reader_state;
    const test::SpellInfoListTestAccess spell_state;
    auto &spells = SpellInfoList::get_instance();
    SpellReader::Session session;
    auto first = make_realm("LIFE", nlohmann::json::array({ make_spell(0, "first") }), nlohmann::json::array());
    REQUIRE_UNARY(SpellReader(first, spells, session).read().has_value());
    const auto saved = snapshot_spells(spells);
    auto next = make_realm("LIFE", nlohmann::json::array({ make_spell(2, "staged") }), nlohmann::json::array());
    SUBCASE("duplicate ID")
    {
        next["books"][0]["spells"].push_back(make_spell(0, "different-tag"));
        CHECK_EQ(test::to_error_code(SpellReader(next, spells, session).read()), ParseErrorType::NON_SEQUENTIAL_RECORDS);
    }
    SUBCASE("duplicate tag")
    {
        next["books"][0]["spells"].push_back(make_spell(1, "first"));
        CHECK_EQ(test::to_error_code(SpellReader(next, spells, session).read()), ParseErrorType::INVALID_VALUE);
    }
    check_spells_unchanged(spells, saved);
    next["books"][0]["spells"] = nlohmann::json::array({ make_spell(2, "staged"), make_spell(1, "unique") });
    REQUIRE_UNARY(SpellReader(next, spells, session).read().has_value());
    CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "first"), 0);
    CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "staged"), 2);
    CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "unique"), 1);
}

TEST_CASE("SpellReader allows the same ID and tag in different realms and a new session")
{
    const test::ScopedReaderState reader_state;
    const test::SpellInfoListTestAccess spell_state;
    auto &spells = SpellInfoList::get_instance();
    SpellReader::Session session;
    auto data = make_realm("LIFE", nlohmann::json::array({ make_spell(0, "shared") }), nlohmann::json::array());
    REQUIRE_UNARY(SpellReader(data, spells, session).read().has_value());
    data["name"] = "SORCERY";
    REQUIRE_UNARY(SpellReader(data, spells, session).read().has_value());
    CHECK_EQ(spells.get_spell_id(RealmType::LIFE, "shared"), 0);
    CHECK_EQ(spells.get_spell_id(RealmType::SORCERY, "shared"), 0);

    SpellReader::Session reload_session;
    data["name"] = "LIFE";
    data["books"][0]["spells"][0]["description"]["en"] = "replacement";
    data["books"][0]["spells"][0]["description"]["ja"] = "replacement";
    REQUIRE_UNARY(SpellReader(data, spells, reload_session).read().has_value());
    CHECK_EQ(spells.get_spell_info(RealmType::LIFE, 0).description, "replacement");
    CHECK_EQ(spells.get_spell_info(RealmType::SORCERY, 0).description, "shared description");
}

TEST_CASE("SpellReader reports non-string realm names and tags as invalid types")
{
    const test::ScopedReaderState reader_state;
    const test::SpellInfoListTestAccess spell_state;
    auto &spells = SpellInfoList::get_instance();
    for (const auto *path : { "/name", "/books/0/spells/0/spell_tag" }) {
        for (const auto &value : { nlohmann::json(1), nlohmann::json(true), nlohmann::json::array(), nlohmann::json::object() }) {
            CAPTURE(path);
            auto data = make_realm("LIFE", nlohmann::json::array({ make_spell(0, "first") }), nlohmann::json::array());
            data[nlohmann::json::json_pointer(path)] = value;
            SpellReader::Session session;
            CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::INVALID_TYPE);
            CHECK_UNARY_FALSE(spells.get_spell_id(RealmType::LIFE, "first"));
        }
    }
}

TEST_CASE("SpellReader stores the base values of each spell")
{
    const test::ScopedReaderState reader_state;
    const test::SpellInfoListTestAccess spell_state;
    auto &spells = SpellInfoList::get_instance();
    SpellReader::Session session;
    auto first = make_spell(0, "first");
    first["learn_level"] = 1;
    first["mana_cost"] = 2;
    first["difficulty"] = 3;
    first["first_cast_exp_rate"] = 4;
    auto second = make_spell(8, "second");
    second["learn_level"] = 45;
    second["mana_cost"] = 90;
    second["difficulty"] = 85;
    second["first_cast_exp_rate"] = 250;
    const auto data = make_realm("LIFE", nlohmann::json::array({ first }), nlohmann::json::array({ second }));
    REQUIRE_UNARY(SpellReader(data, spells, session).read().has_value());

    const auto &base_first = spells.get_spell_info(RealmType::LIFE, 0).base;
    CHECK_EQ(base_first.get_learn_level(), 1);
    CHECK_EQ(base_first.smana, 2);
    CHECK_EQ(base_first.sfail, 3);
    CHECK_EQ(base_first.sexp, 4);
    const auto &base_second = spells.get_spell_info(RealmType::LIFE, 8).base;
    CHECK_EQ(base_second.get_learn_level(), 45);
    CHECK_EQ(base_second.smana, 90);
    CHECK_EQ(base_second.sfail, 85);
    CHECK_EQ(base_second.sexp, 250);
}

TEST_CASE("SpellReader accepts base values only within their ranges")
{
    const test::ScopedReaderState reader_state;
    const test::SpellInfoListTestAccess spell_state;
    auto &spells = SpellInfoList::get_instance();

    struct BaseRange {
        const char *field;
        int minimum;
        int maximum;
    };
    const std::vector<BaseRange> ranges = {
        { "learn_level", 1, 50 },
        { "mana_cost", 1, 2047 },
        { "difficulty", 0, 100 },
        { "first_cast_exp_rate", 0, 2047 },
    };
    for (const auto &range : ranges) {
        CAPTURE(range.field);
        for (const auto value : { range.minimum, range.maximum }) {
            CAPTURE(value);
            auto spell = make_spell(0, "edge");
            spell[range.field] = value;
            SpellReader::Session session;
            const auto data = make_realm("LIFE", nlohmann::json::array({ spell }), nlohmann::json::array());
            CHECK_UNARY(SpellReader(data, spells, session).read().has_value());
        }
        for (const auto value : { range.minimum - 1, range.maximum + 1 }) {
            CAPTURE(value);
            auto spell = make_spell(1, "outside");
            spell[range.field] = value;
            SpellReader::Session session;
            const auto data = make_realm("LIFE", nlohmann::json::array({ spell }), nlohmann::json::array());
            CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::INVALID_VALUE);
            CHECK_UNARY_FALSE(spells.get_spell_id(RealmType::LIFE, "outside"));
        }
    }

    // 習得できない魔法は職業ごとの定義の unlearnable で表し、基準値の習得レベルは最大レベルまで。
    auto unlearnable = make_spell(2, "unlearnable");
    unlearnable["learn_level"] = 99;
    SpellReader::Session session;
    const auto data = make_realm("LIFE", nlohmann::json::array({ unlearnable }), nlohmann::json::array());
    CHECK_EQ(test::to_error_code(SpellReader(data, spells, session).read()), ParseErrorType::INVALID_VALUE);
}
