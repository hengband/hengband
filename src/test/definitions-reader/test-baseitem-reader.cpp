#include "artifact/random-art-effects.h"
#include "definitions-reader/baseitem-reader.h"
#include "definitions-reader/definitions-reader-util.h"
#include "definitions-reader/item-reader-limits.h"
#include "definitions-reader/parse-error-types.h"
#include "floor/floor-base-definitions.h"
#include "locale/language-switcher.h"
#include "object-enchant/tr-types.h"
#include "object/tval-types.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/baseitem/baseitem-list.h"
#include "test/definitions-reader/parse-result-helpers.h"
#include "test/definitions-reader/scoped-reader-state.h"
#include "test/scoped-vector-wrapper.h"
#include "util/dice.h"
#include "view/display-messages.h"
#include <cstdint>
#include <doctest/doctest.h>
#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
class BaseitemStateGuard {
public:
    BaseitemStateGuard() = default;
    BaseitemStateGuard(const BaseitemStateGuard &) = delete;
    BaseitemStateGuard &operator=(const BaseitemStateGuard &) = delete;

private:
    test::ScopedVectorWrapper<BaseitemList> items{ BaseitemList::get_instance() };
    test::ScopedReaderState reader_state;
};

nlohmann::json make_baseitem(int id = 1)
{
    return {
        { "id", id },
        { "name", { { "ja", "Test" }, { "en", "Test" } } },
        { "symbol", { { "character", "!" }, { "color", "White" } } },
        { "itemkind", { { "type_value", 1 }, { "subtype_value", 1 } } },
        { "level", 2 },
        { "weight", 3 },
        { "cost", 4 },
    };
}
}

TEST_CASE("BaseitemReader does not grow the list after a parse error")
{
    auto session = BaseitemReader::create_session();
    BaseitemStateGuard guard;
    session = BaseitemReader::create_session();
    auto &items = BaseitemList::get_instance();
    auto data = make_baseitem(7);
    SUBCASE("early name error")
    {
        data["name"] = 42;
        CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), ParseErrorType::INVALID_TYPE);
    }
    SUBCASE("late activation error")
    {
        data["activate"] = "UNKNOWN_ACTIVATION";
        CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), ParseErrorType::INVALID_FLAG);
    }
    SUBCASE("late flag error after a valid flag")
    {
        data["flags"] = { "STR", "UNKNOWN_FLAG" };
        CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), ParseErrorType::INVALID_FLAG);
    }
    CHECK_UNARY(items.empty());
    CHECK_UNARY_FALSE(session.last_id());
}

TEST_CASE("BaseitemReader reports an unknown flag and the failed flag field without publishing the record")
{
    auto session = BaseitemReader::create_session();
    BaseitemStateGuard guard;
    session = BaseitemReader::create_session();
    auto data = make_baseitem();
    data["flags"] = { "STR", "UNKNOWN_BASEITEM_FLAG", "DEX" };
    ScopedMessageCapture diagnostics;
    CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), ParseErrorType::INVALID_FLAG);
    CHECK_UNARY(BaseitemList::get_instance().empty());
    CHECK_UNARY_FALSE(session.last_id());
    // フラグ名の表示に続けて、read() がフラグの項目の読み込み失敗を表示する
    REQUIRE_EQ(diagnostics.messages().size(), 2);
    CHECK_EQ(diagnostics.messages()[0], _("未知のアイテム・フラグ 'UNKNOWN_BASEITEM_FLAG'。", "Unknown object flag 'UNKNOWN_BASEITEM_FLAG'."));
    CHECK_EQ(diagnostics.messages()[1], _("アイテムのフラグ読込失敗。", "Failed to load flags of item."));
}

TEST_CASE("BaseitemReader preserves helper error precedence without replacing existing records")
{
    auto session = BaseitemReader::create_session();
    BaseitemStateGuard guard;
    session = BaseitemReader::create_session();
    auto &items = BaseitemList::get_instance();
    auto original = make_baseitem();
    original["itemkind"]["type_value"] = static_cast<int>(ItemKindType::SWORD);
    REQUIRE_UNARY(test::read_and_commit(BaseitemReader(original, session), session).has_value());
    auto &existing = items.get_baseitem(1);
    existing.name = "Existing";
    existing.cost = 91;
    existing.pval = 23;
    existing.alloc_tables[0] = { 12, 13 };
    existing.act_idx = RandomArtActType::BA_FIRE_4;
    existing.flags.set(TR_ACTIVATE);
    existing.flags.set(TR_STR);
    const auto previous_ids = items.collect_valid_bi_ids();
    auto data = make_baseitem();
    data["itemkind"]["type_value"] = static_cast<int>(ItemKindType::SWORD);
    data["name"] = { { "ja", "Changed" }, { "en", "Changed" } };
    auto expected = ParseErrorType::INVALID_TYPE;
    SUBCASE("symbol before item kind")
    {
        data["symbol"]["character"] = "!!";
        data["itemkind"] = 42;
        expected = ParseErrorType::INVALID_VALUE;
    }
    SUBCASE("item kind before parameter value")
    {
        data["itemkind"].erase("subtype_value");
        data["parameter_value"] = "bad";
        expected = ParseErrorType::TOO_FEW_ARGUMENTS;
    }
    SUBCASE("rod parameter value before level")
    {
        data["itemkind"]["type_value"] = static_cast<int>(ItemKindType::ROD);
        data["parameter_value"] = 0;
        data["level"] = "bad";
        expected = ParseErrorType::INVALID_PVAL;
    }
    SUBCASE("allocation entries before activation")
    {
        data["allocations"] = { { { "depth", 4 }, { "rarity", 5 } }, { { "depth", 6 }, { "rarity", "bad" } } };
        data["activate"] = "UNKNOWN_ACTIVATION";
    }
    SUBCASE("activation before flags")
    {
        data["activate"] = "UNKNOWN_ACTIVATION";
        data["flags"] = 42;
        expected = ParseErrorType::INVALID_FLAG;
    }
    SUBCASE("invalid flag element after valid activation and flag")
    {
        data["activate"] = "LIGHT";
        data["flags"] = { "DEX", 42 };
    }
    SUBCASE("flags after allocations and activation")
    {
        data["allocations"] = { { { "depth", 4 }, { "rarity", 5 } } };
        data["activate"] = "LIGHT";
        data["flags"] = { "STR", "DEX", "UNKNOWN_FLAG" };
        expected = ParseErrorType::INVALID_FLAG;
    }
    session = BaseitemReader::create_session();
    CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), expected);
    CHECK_UNARY_FALSE(session.last_id());
    REQUIRE_EQ(items.size(), 2);
    CHECK_EQ(std::addressof(items.get_baseitem(1)), std::addressof(existing));
    CHECK_EQ(existing.name, "Existing");
    CHECK_EQ(existing.cost, 91);
    CHECK_EQ(existing.pval, 23);
    CHECK_EQ(existing.alloc_tables[0].level, 12);
    CHECK_EQ(existing.alloc_tables[0].chance, 13);
    CHECK_EQ(existing.act_idx, RandomArtActType::BA_FIRE_4);
    CHECK_UNARY(existing.flags.has(TR_STR));
    CHECK_UNARY_FALSE(existing.flags.has(TR_DEX));
    CHECK_UNARY(existing.flags.has(TR_ACTIVATE));
    CHECK_EQ(items.collect_valid_bi_ids(), previous_ids);
}

TEST_CASE("BaseitemReader publishes complete records and preserves omitted optional fields")
{
    auto session = BaseitemReader::create_session();
    BaseitemStateGuard guard;
    session = BaseitemReader::create_session();
    auto &items = BaseitemList::get_instance();
    auto data = make_baseitem(3);
    data["itemkind"]["type_value"] = static_cast<int>(ItemKindType::SWORD);
    data["activate"] = "LIGHT";
    data["flags"] = { "STR" };
    data["allocations"] = { { { "depth", 4 }, { "rarity", 5 } } };
    REQUIRE_UNARY(test::read_and_commit(BaseitemReader(data, session), session).has_value());
    REQUIRE_EQ(items.size(), 4);
    auto &existing = items.get_baseitem(3);
    CHECK_EQ(existing.name, "Test");
    CHECK_EQ(existing.cost, 4);
    CHECK_EQ(existing.level, 2);
    CHECK_EQ(existing.weight, 3);
    CHECK_EQ(existing.act_idx, RandomArtActType::LIGHT);
    CHECK_UNARY(existing.flags.has(TR_STR));
    CHECK_UNARY(existing.flags.has(TR_ACTIVATE));
    CHECK_EQ(existing.alloc_tables[0].level, 4);
    CHECK_EQ(existing.alloc_tables[0].chance, 5);
    existing.text = "Flavor";
    existing.flavor_name = "Unknown";
    existing.pval = 6;
    existing.ac = 7;
    existing.to_h = 8;
    existing.to_d = 9;
    existing.to_a = 10;
    existing.damage_dice = Dice(2, 3);
    existing.easy_know = true;
    data = make_baseitem(3);
    data["itemkind"]["type_value"] = static_cast<int>(ItemKindType::SWORD);
    data["cost"] = 17;
    session = BaseitemReader::create_session();
    REQUIRE_UNARY(test::read_and_commit(BaseitemReader(data, session), session).has_value());
    const auto &updated = items.get_baseitem(3);
    CHECK_EQ(updated.cost, 17);
    CHECK_EQ(updated.text, "Flavor");
    CHECK_EQ(updated.flavor_name, "Unknown");
    CHECK_EQ(updated.pval, 6);
    CHECK_EQ(updated.ac, 7);
    CHECK_EQ(updated.to_h, 8);
    CHECK_EQ(updated.to_d, 9);
    CHECK_EQ(updated.to_a, 10);
    CHECK_EQ(updated.damage_dice, Dice(2, 3));
    CHECK_UNARY(updated.easy_know);
    CHECK_EQ(updated.act_idx, RandomArtActType::LIGHT);
    CHECK_UNARY(updated.flags.has(TR_STR));
    CHECK_UNARY(updated.flags.has(TR_ACTIVATE));
    CHECK_EQ(updated.alloc_tables[0].level, 4);
    CHECK_EQ(updated.alloc_tables[0].chance, 5);
    CHECK_EQ(session.last_id().value_or(-1), 3);
    CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), ParseErrorType::NON_SEQUENTIAL_RECORDS);
}

TEST_CASE("BaseitemReader validates full-width integer IDs before narrowing or publishing")
{
    auto session = BaseitemReader::create_session();
    BaseitemStateGuard guard;
    session = BaseitemReader::create_session();
    auto &items = BaseitemList::get_instance();
    const auto original = make_baseitem();
    REQUIRE_UNARY(test::read_and_commit(BaseitemReader(original, session), session).has_value());
    const auto *existing = std::addressof(items.get_baseitem(1));
    const auto invalid_ids = std::vector<nlohmann::json>{
        32767,
        32768,
        65537,
        std::numeric_limits<int>::max(),
        std::numeric_limits<nlohmann::json::number_integer_t>::max(),
        nlohmann::json::number_integer_t{ 4294967297LL },
        nlohmann::json::number_integer_t{ -4294967295LL },
        std::numeric_limits<nlohmann::json::number_integer_t>::min(),
        -1,
        nlohmann::json::number_unsigned_t{ 32767 },
        nlohmann::json::number_unsigned_t{ 32768 },
        nlohmann::json::number_unsigned_t{ 4294967297ULL },
        std::numeric_limits<nlohmann::json::number_unsigned_t>::max(),
    };
    for (const auto &id : invalid_ids) {
        CAPTURE(id);
        auto data = make_baseitem();
        data["id"] = id;
        data["cost"] = 91;
        session = BaseitemReader::create_session();
        const auto expected = ParseErrorType::INVALID_VALUE;
        CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), expected);
        REQUIRE_EQ(items.size(), 2);
        CHECK_EQ(std::addressof(items.get_baseitem(1)), existing);
        CHECK_EQ(existing->name, "Test");
        CHECK_EQ(existing->cost, 4);
        CHECK_EQ(session.last_id().value_or(-1), -1);
    }
}

TEST_CASE("BaseitemReader preserves missing and wrong-type ID errors without publishing")
{
    auto session = BaseitemReader::create_session();
    BaseitemStateGuard guard;
    session = BaseitemReader::create_session();
    auto &items = BaseitemList::get_instance();
    for (const auto &id : { nlohmann::json(), nlohmann::json("1"), nlohmann::json(1.0), nlohmann::json(true), nlohmann::json::array(), nlohmann::json::object() }) {
        CAPTURE(id);
        auto data = make_baseitem();
        data["id"] = id;
        const auto expected = id.is_null() ? ParseErrorType::TOO_FEW_ARGUMENTS : ParseErrorType::INVALID_TYPE;
        CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), expected);
        CHECK_UNARY(items.empty());
        CHECK_EQ(session.last_id().value_or(-1), -1);
    }
    auto data = make_baseitem();
    data.erase("id");
    CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), ParseErrorType::TOO_FEW_ARGUMENTS);
    CHECK_UNARY(items.empty());
    CHECK_EQ(session.last_id().value_or(-1), -1);
}

TEST_CASE("BaseitemReader accepts signed and unsigned zero IDs")
{
    auto session = BaseitemReader::create_session();
    for (const auto &id : { nlohmann::json(0), nlohmann::json(nlohmann::json::number_unsigned_t{ 0 }) }) {
        CAPTURE(id);
        BaseitemStateGuard guard;
        session = BaseitemReader::create_session();
        auto data = make_baseitem();
        data["id"] = id;
        REQUIRE_UNARY(test::read_and_commit(BaseitemReader(data, session), session).has_value());
        auto &items = BaseitemList::get_instance();
        REQUIRE_EQ(items.size(), 1);
        CHECK_EQ(items.get_baseitem(0).name, "Test");
        CHECK_EQ(session.last_id().value_or(-1), 0);
    }
}

/*!
 * @brief ベースアイテムIDは short の上限−1 (MAX_BASEITEM_ID) まで受け付ける
 * @details 最大のID+1になる件数も short に収まるようにするため、short の上限そのものは拒否する。
 */
TEST_CASE("BaseitemReader accepts IDs up to the short maximum minus one")
{
    auto session = BaseitemReader::create_session();
    const auto ids = std::vector<nlohmann::json>{
        9999,
        10000,
        32766,
        nlohmann::json::number_unsigned_t{ 32766 },
    };
    for (const auto &id : ids) {
        CAPTURE(id);
        BaseitemStateGuard guard;
        session = BaseitemReader::create_session();
        auto data = make_baseitem();
        data["id"] = id;
        // Prove the ID passed validation without allocating 32767 definitions.
        data["name"] = 42;
        CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), ParseErrorType::INVALID_TYPE);
        CHECK_UNARY_FALSE(session.last_id());
        CHECK_UNARY(BaseitemList::get_instance().empty());
    }
}

TEST_CASE("BaseitemReader publishes accessible ID 32766 with 32767 entries")
{
    BaseitemStateGuard baseitems_guard;
    const auto data = make_baseitem(32766);
    REQUIRE_UNARY(test::read_record<BaseitemReader>(data).has_value());

    auto &baseitems = BaseitemList::get_instance();
    REQUIRE_EQ(baseitems.size(), 32767);
    CHECK_UNARY(baseitems.is_valid(32766));
    CHECK_UNARY_FALSE(baseitems.is_valid(32765));
    CHECK_EQ(baseitems.get_baseitem(32766).cost, 4);
    CHECK_THROWS_AS(baseitems.get_baseitem(-1), std::logic_error);
}

TEST_CASE("BaseitemReader preserves ordering precedence and rejects negative indices")
{
    auto session = BaseitemReader::create_session();
    BaseitemStateGuard guard;
    session = BaseitemReader::create_session();
    auto data = make_baseitem();
    auto expected = ParseErrorType::NON_SEQUENTIAL_RECORDS;
    auto previous = 1;
    SUBCASE("duplicate")
    {
        data["id"] = 1;
    }
    SUBCASE("descending unsigned zero")
    {
        data["id"] = nlohmann::json::number_unsigned_t{ 0 };
    }
    SUBCASE("out-of-range ID is rejected before ordering")
    {
        data["id"] = nlohmann::json::number_unsigned_t{ 32768 };
        previous = 40000;
        expected = ParseErrorType::INVALID_VALUE;
    }
    SUBCASE("negative ID above an abnormal negative previous ID cannot index the list")
    {
        data["id"] = -1;
        previous = -100;
        expected = ParseErrorType::INVALID_VALUE;
    }
    session = BaseitemReader::create_session(previous);
    CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), expected);
    CHECK_EQ(session.last_id().value_or(-1), previous);
    CHECK_UNARY(BaseitemList::get_instance().empty());
}

TEST_CASE("BaseitemReader publishes nested helper values only after successful parsing")
{
    auto session = BaseitemReader::create_session();
    BaseitemStateGuard guard;
    session = BaseitemReader::create_session();
    auto &items = BaseitemList::get_instance();
    auto data = make_baseitem(4);
    data["symbol"] = { { "character", "-" }, { "color", "Red" } };
    data["itemkind"] = { { "type_value", static_cast<int>(ItemKindType::ROD) }, { "subtype_value", 2 } };
    data["parameter_value"] = 9;
    data["allocations"] = { { { "depth", 4 }, { "rarity", 5 } }, { { "depth", 6 }, { "rarity", 7 } } };
    data["activate"] = "LIGHT";
    data["flags"] = { "STR", "DEX" };
    REQUIRE_UNARY(test::read_and_commit(BaseitemReader(data, session), session).has_value());
    REQUIRE_EQ(items.size(), 5);
    const auto &item = items.get_baseitem(4);
    CHECK_EQ(item.name, "Test");
    CHECK_EQ(item.get_symbol().character, '-');
    CHECK_EQ(item.bi_key.tval(), ItemKindType::ROD);
    CHECK_EQ(item.bi_key.sval(), 2);
    CHECK_EQ(item.pval, 9);
    CHECK_EQ(item.alloc_tables[0].level, 4);
    CHECK_EQ(item.alloc_tables[0].chance, 5);
    CHECK_EQ(item.alloc_tables[1].level, 6);
    CHECK_EQ(item.alloc_tables[1].chance, 7);
    CHECK_EQ(item.act_idx, RandomArtActType::LIGHT);
    CHECK_UNARY(item.flags.has(TR_STR));
    CHECK_UNARY(item.flags.has(TR_DEX));
    CHECK_UNARY(item.flags.has(TR_ACTIVATE));
    CHECK_EQ(session.last_id().value_or(-1), 4);
}

/*!
 * @brief 有効なベースアイテムどうしで種別・副種別が重なると拒否する
 * @details 種別・副種別から ID を引く表では後の ID が先の ID を隠すため。名前が空か「異常アイテム」の
 * 無効なベースアイテムは表に載らないので、重なってもよい。
 */
TEST_CASE("BaseitemReader rejects duplicated kinds of valid baseitems")
{
    auto session = BaseitemReader::create_session();
    BaseitemStateGuard guard;
    session = BaseitemReader::create_session();
    auto &items = BaseitemList::get_instance();
    const auto read = [&session](const nlohmann::json &data) { return test::read_and_commit(BaseitemReader(data, session), session); };
    REQUIRE_UNARY(read(make_baseitem(1)).has_value());

    auto duplicated = make_baseitem(2);
    CHECK_EQ(test::to_error_code(read(duplicated)), ParseErrorType::INVALID_VALUE);
    CHECK_EQ(items.size(), 2);

    // 失敗した記録は確定されないので、同じ ID で再試行できる。
    CHECK_EQ(session.last_id(), 1);
    auto invalid = make_baseitem(2);
    // JSON の文字列は UTF-8 で与える（「異常アイテム」）。
    invalid["name"] = { { "ja", "\xe7\x95\xb0\xe5\xb8\xb8\xe3\x82\xa2\xe3\x82\xa4\xe3\x83\x86\xe3\x83\xa0" }, { "en", "Invalid item" } };
    REQUIRE_UNARY(read(invalid).has_value());
    CHECK_UNARY_FALSE(items.get_baseitem(2).is_valid());

    auto other_subtype = make_baseitem(3);
    other_subtype["itemkind"]["subtype_value"] = 2;
    REQUIRE_UNARY(read(other_subtype).has_value());
    auto other_type = make_baseitem(4);
    other_type["itemkind"]["type_value"] = 2;
    REQUIRE_UNARY(read(other_type).has_value());
    CHECK_EQ(test::to_error_code(read(make_baseitem(5))), ParseErrorType::INVALID_VALUE);
    CHECK_EQ(items.size(), 5);
}

/*!
 * @brief ダイスの個数と面数は、セーブの1バイトに収まる 0〜255 に限る
 */
TEST_CASE("BaseitemReader limits base dice to the save format range")
{
    for (const auto *dice : { "256d1", "1d256", "-1d2" }) {
        CAPTURE(dice);
        BaseitemStateGuard guard;
        auto data = make_baseitem();
        data["base_dice"] = dice;
        CHECK_EQ(test::to_error_code(test::read_record<BaseitemReader>(data)), ParseErrorType::INVALID_VALUE);
        CHECK_UNARY(BaseitemList::get_instance().empty());
    }
    BaseitemStateGuard guard;
    auto data = make_baseitem();
    data["base_dice"] = "255d255";
    REQUIRE_UNARY(test::read_record<BaseitemReader>(data).has_value());
    CHECK_EQ(BaseitemList::get_instance().get_baseitem(1).damage_dice, Dice(255, 255));
}

/*!
 * @brief item-reader-limits.h の見積もり (前提はそのファイルに書いた) の式に範囲の端の値を入れると、16ビットに収まる
 * @details 見積もりの式を確かめるだけで、合計があふれないことの保証ではない (修理を繰り返した場合などは含まない)。
 */
TEST_CASE("Item reader limits keep the stated equipment-sum estimate within 16 bits")
{
    auto session = BaseitemReader::create_session();
    constexpr auto max16 = int{ std::numeric_limits<int16_t>::max() };
    constexpr auto slots = 12;
    // ACの合計: ベースAC (エゴの XTRA_AC で 1/4 上乗せ) + 盾の技能 + ACの修正値 (修理した武器2か所は2倍) + そのほかの補正
    CHECK_LE(slots * (ITEM_BASE_AC_MAX + ITEM_BASE_AC_MAX / 4) + 12 + (slots + 2) * (ITEM_BONUS_MAX + 70) + 800, max16);
    // 命中の合計 (弓の部位を含む12か所) とダメージの合計 (弓の部位を除く11か所)
    CHECK_LE(slots * (ITEM_BONUS_MAX + 481) + 316, max16);
    CHECK_LE((slots - 1) * (ITEM_BONUS_MAX + 481) + 652, max16);
}

/*!
 * @brief ベースACと修正値は絶対値が255以下の小さな数に限る (ベースACは負の値を認めない)
 */
TEST_CASE("BaseitemReader limits base AC and bonuses to small numbers up to 255 in absolute value")
{
    for (const auto &[field, value] : { std::pair{ "base_ac", -1 }, std::pair{ "base_ac", ITEM_BASE_AC_MAX + 1 }, std::pair{ "hit_bonus", -ITEM_BONUS_MAX - 1 },
             std::pair{ "hit_bonus", ITEM_BONUS_MAX + 1 }, std::pair{ "damage_bonus", -ITEM_BONUS_MAX - 1 }, std::pair{ "damage_bonus", ITEM_BONUS_MAX + 1 },
             std::pair{ "ac_bonus", -ITEM_BONUS_MAX - 1 }, std::pair{ "ac_bonus", ITEM_BONUS_MAX + 1 } }) {
        CAPTURE(field);
        CAPTURE(value);
        BaseitemStateGuard guard;
        auto data = make_baseitem();
        data[field] = value;
        CHECK_EQ(test::to_error_code(test::read_record<BaseitemReader>(data)), ParseErrorType::INVALID_VALUE);
        CHECK_UNARY(BaseitemList::get_instance().empty());
    }
    for (const auto bonus : { -ITEM_BONUS_MAX, ITEM_BONUS_MAX }) {
        CAPTURE(bonus);
        BaseitemStateGuard guard;
        auto data = make_baseitem();
        const auto base_ac = bonus < 0 ? 0 : ITEM_BASE_AC_MAX;
        data["base_ac"] = base_ac;
        data["hit_bonus"] = bonus;
        data["damage_bonus"] = bonus;
        data["ac_bonus"] = bonus;
        REQUIRE_UNARY(test::read_record<BaseitemReader>(data).has_value());
        const auto &baseitem = BaseitemList::get_instance().get_baseitem(1);
        CHECK_EQ(baseitem.ac, base_ac);
        CHECK_EQ(baseitem.to_h, bonus);
        CHECK_EQ(baseitem.to_d, bonus);
        CHECK_EQ(baseitem.to_a, bonus);
    }
}

/*!
 * @brief 基本の生成階 (level) は、たどり着ける最深の階 (MAX_DEPTH - 1) までとする
 */
TEST_CASE("BaseitemReader limits level to the deepest reachable floor")
{
    {
        BaseitemStateGuard guard;
        auto data = make_baseitem();
        data["level"] = MAX_DEPTH;
        CHECK_EQ(test::to_error_code(test::read_record<BaseitemReader>(data)), ParseErrorType::INVALID_VALUE);
        CHECK_UNARY(BaseitemList::get_instance().empty());
    }
    BaseitemStateGuard guard;
    auto data = make_baseitem();
    data["level"] = MAX_DEPTH - 1;
    REQUIRE_UNARY(test::read_record<BaseitemReader>(data).has_value());
    CHECK_EQ(BaseitemList::get_instance().get_baseitem(1).level, MAX_DEPTH - 1);
}

/*!
 * @brief 出現階層は、生成の表で階層ごとの配列 (要素数 MAX_DEPTH) の添え字になるため、MAX_DEPTH - 1 までに限る
 */
TEST_CASE("BaseitemReader limits allocation depth to the generation table size")
{
    for (const auto depth : { MAX_DEPTH, -1 }) {
        CAPTURE(depth);
        BaseitemStateGuard guard;
        auto data = make_baseitem();
        data["allocations"] = { { { "depth", depth }, { "rarity", 1 } } };
        CHECK_EQ(test::to_error_code(test::read_record<BaseitemReader>(data)), ParseErrorType::INVALID_VALUE);
        CHECK_UNARY(BaseitemList::get_instance().empty());
    }
    BaseitemStateGuard guard;
    auto data = make_baseitem();
    data["allocations"] = { { { "depth", MAX_DEPTH - 1 }, { "rarity", 1 } } };
    REQUIRE_UNARY(test::read_record<BaseitemReader>(data).has_value());
    const auto &table = BaseitemList::get_instance().get_baseitem(1).alloc_tables[0];
    CHECK_EQ(table.level, MAX_DEPTH - 1);
    CHECK_EQ(table.chance, 1);
}

/*!
 * @brief natural_generation は省略すると true で、bool 以外の値を拒否する
 */
TEST_CASE("BaseitemReader reads natural_generation as an optional boolean")
{
    {
        BaseitemStateGuard guard;
        const auto data = make_baseitem();
        REQUIRE_UNARY(test::read_record<BaseitemReader>(data).has_value());
        CHECK_UNARY(BaseitemList::get_instance().get_baseitem(1).natural_generation);
    }
    for (const auto natural_generation : { false, true }) {
        CAPTURE(natural_generation);
        BaseitemStateGuard guard;
        auto data = make_baseitem();
        data["natural_generation"] = natural_generation;
        REQUIRE_UNARY(test::read_record<BaseitemReader>(data).has_value());
        CHECK_EQ(BaseitemList::get_instance().get_baseitem(1).natural_generation, natural_generation);
    }
    for (const auto &value : { nlohmann::json(0), nlohmann::json("false"), nlohmann::json::array() }) {
        CAPTURE(value);
        BaseitemStateGuard guard;
        auto data = make_baseitem();
        data["natural_generation"] = value;
        CHECK_EQ(test::to_error_code(test::read_record<BaseitemReader>(data)), ParseErrorType::INVALID_TYPE);
        CHECK_UNARY(BaseitemList::get_instance().empty());
    }
}

/*!
 * @brief 自然生成しないベースアイテムは生成情報を持てない (空の allocations は書かないのと同じに扱う)
 */
TEST_CASE("BaseitemReader rejects natural_generation false with allocations")
{
    auto session = BaseitemReader::create_session();
    {
        BaseitemStateGuard guard;
        session = BaseitemReader::create_session();
        auto data = make_baseitem();
        data["natural_generation"] = false;
        data["allocations"] = { { { "depth", 4 }, { "rarity", 5 } } };
        CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), ParseErrorType::INVALID_VALUE);
        CHECK_UNARY(BaseitemList::get_instance().empty());
        CHECK_UNARY_FALSE(session.last_id());
    }
    BaseitemStateGuard guard;
    session = BaseitemReader::create_session();
    auto data = make_baseitem();
    data["natural_generation"] = false;
    data["allocations"] = nlohmann::json::array();
    REQUIRE_UNARY(test::read_and_commit(BaseitemReader(data, session), session).has_value());
    const auto &baseitem = BaseitemList::get_instance().get_baseitem(1);
    CHECK_UNARY_FALSE(baseitem.natural_generation);
    CHECK_UNARY_FALSE(baseitem.has_allocation());
}

/*!
 * @brief 同じ ID を読み直したときは、引き継いだ生成情報・natural_generation も含めて併記を拒否する
 */
TEST_CASE("BaseitemReader judges natural_generation against inherited allocations on reload")
{
    BaseitemStateGuard guard;
    auto &items = BaseitemList::get_instance();
    auto data = make_baseitem();
    auto first_natural_generation = true;
    auto reload = make_baseitem();
    SUBCASE("inherited allocations with natural_generation false")
    {
        data["allocations"] = { { { "depth", 4 }, { "rarity", 5 } } };
        reload["natural_generation"] = false;
    }
    SUBCASE("inherited allocations with natural_generation false and empty allocations")
    {
        data["allocations"] = { { { "depth", 4 }, { "rarity", 5 } } };
        reload["natural_generation"] = false;
        reload["allocations"] = nlohmann::json::array();
    }
    SUBCASE("inherited natural_generation false with allocations")
    {
        data["natural_generation"] = false;
        first_natural_generation = false;
        reload["allocations"] = { { { "depth", 4 }, { "rarity", 5 } } };
    }
    REQUIRE_UNARY(test::read_record<BaseitemReader>(data).has_value());
    reload["cost"] = 91;
    CHECK_EQ(test::to_error_code(test::read_record<BaseitemReader>(reload)), ParseErrorType::INVALID_VALUE);
    const auto &existing = items.get_baseitem(1);
    CHECK_EQ(existing.cost, 4);
    CHECK_EQ(existing.natural_generation, first_natural_generation);
}

/*!
 * @brief 同じ ID を読み直したときに natural_generation を省略すると引き継ぎ、明示すれば上書きする
 */
TEST_CASE("BaseitemReader preserves or overrides natural_generation on reload")
{
    BaseitemStateGuard guard;
    auto &items = BaseitemList::get_instance();
    auto data = make_baseitem();
    data["natural_generation"] = false;
    REQUIRE_UNARY(test::read_record<BaseitemReader>(data).has_value());

    auto reload = make_baseitem();
    reload["cost"] = 91;
    REQUIRE_UNARY(test::read_record<BaseitemReader>(reload).has_value());
    CHECK_EQ(items.get_baseitem(1).cost, 91);
    CHECK_UNARY_FALSE(items.get_baseitem(1).natural_generation);

    reload["natural_generation"] = true;
    reload["allocations"] = { { { "depth", 4 }, { "rarity", 5 } } };
    REQUIRE_UNARY(test::read_record<BaseitemReader>(reload).has_value());
    CHECK_UNARY(items.get_baseitem(1).natural_generation);
    CHECK_EQ(items.get_baseitem(1).alloc_tables[0].chance, 5);
}

/*!
 * @brief 希少度は 1〜100 に限る
 * @details 生成の重みは 100÷希少度 の整数除算なので、101 以上はどれも 0 になり、0 は欄が無いのと同じに扱われる。
 */
TEST_CASE("BaseitemReader limits allocation rarity to 1 through 100")
{
    for (const auto rarity : { 0, 101, -1 }) {
        CAPTURE(rarity);
        BaseitemStateGuard guard;
        auto data = make_baseitem();
        data["allocations"] = { { { "depth", 1 }, { "rarity", rarity } } };
        CHECK_EQ(test::to_error_code(test::read_record<BaseitemReader>(data)), ParseErrorType::INVALID_VALUE);
        CHECK_UNARY(BaseitemList::get_instance().empty());
    }
    BaseitemStateGuard guard;
    auto data = make_baseitem();
    data["allocations"] = { { { "depth", 1 }, { "rarity", 1 } }, { { "depth", 2 }, { "rarity", 100 } } };
    REQUIRE_UNARY(test::read_record<BaseitemReader>(data).has_value());
    const auto &tables = BaseitemList::get_instance().get_baseitem(1).alloc_tables;
    CHECK_EQ(tables[0].chance, 1);
    CHECK_EQ(tables[1].chance, 100);
}

namespace {
// 同じIDの再読込で拒否した場合、既存の項目と種別の索引を保つことも確かめる。
void check_baseitem_boundary(const nlohmann::json &data, bool accepted, ParseErrorType error = ParseErrorType::INVALID_VALUE)
{
    BaseitemStateGuard guard;
    auto &items = BaseitemList::get_instance();
    const auto original = make_baseitem();
    REQUIRE_UNARY(test::read_record<BaseitemReader>(original).has_value());
    const auto previous_ids = items.collect_valid_bi_ids();
    const auto *existing = &items.get_baseitem(1);
    const auto result = test::read_record<BaseitemReader>(data);
    CHECK_EQ(result.has_value(), accepted);
    if (accepted) {
        const auto &updated = items.get_baseitem(1);
        CHECK_EQ(static_cast<int>(updated.bi_key.tval()), data["itemkind"]["type_value"].get<int>());
        CHECK_EQ(*updated.bi_key.sval(), data["itemkind"]["subtype_value"].get<int>());
        CHECK_EQ(updated.cost, data["cost"].get<int>());
        if (data.contains("parameter_value") && !data["parameter_value"].is_null()) {
            CHECK_EQ(updated.pval, data["parameter_value"].get<int>());
        }
        return;
    }
    CHECK_EQ(test::to_error_code(result), error);
    CHECK_EQ(items.size(), 2);
    CHECK_EQ(&items.get_baseitem(1), existing);
    CHECK_EQ(existing->name, "Test");
    CHECK_EQ(existing->bi_key, BaseitemKey(ItemKindType::FLAVOR_SKELETON, 1));
    CHECK_EQ(existing->pval, 0);
    CHECK_EQ(existing->cost, 4);
    CHECK_EQ(items.collect_valid_bi_ids(), previous_ids);
}

void check_pval_boundaries(int kind, int minimum, int maximum)
{
    for (const auto value : { minimum - 1, minimum, maximum, maximum + 1 }) {
        CAPTURE(kind);
        CAPTURE(value);
        auto data = make_baseitem();
        data["itemkind"]["type_value"] = kind;
        data["parameter_value"] = value;
        check_baseitem_boundary(data, value >= minimum && value <= maximum, ParseErrorType::INVALID_PVAL);
    }
    for (const auto null_value : { false, true }) {
        auto data = make_baseitem();
        data["itemkind"]["type_value"] = kind;
        if (null_value) {
            data["parameter_value"] = nullptr;
        }
        check_baseitem_boundary(data, minimum <= 0 && maximum >= 0, ParseErrorType::INVALID_PVAL);
    }
}
}

TEST_CASE("BaseitemReader bounds equipment pval like artifacts")
{
    auto session = BaseitemReader::create_session();
    for (const auto kind : { 16, 17, 18, 19, 20, 21, 22, 23, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 45, 50 }) {
        check_pval_boundaries(kind, -128, 128);
    }
}

TEST_CASE("BaseitemReader requires positive bounded device pval")
{
    auto session = BaseitemReader::create_session();
    check_pval_boundaries(55, 1, 127);
    check_pval_boundaries(65, 1, 127);
    check_pval_boundaries(66, 1, 1000);
}

TEST_CASE("BaseitemReader bounds nourishment fuel and chest pval")
{
    auto session = BaseitemReader::create_session();
    check_pval_boundaries(80, 0, 10000);
    check_pval_boundaries(75, -10000, 10000);
    check_pval_boundaries(77, 1, 15000);
    check_pval_boundaries(7, 0, 63);
}

TEST_CASE("BaseitemReader requires zero pval for unused kinds")
{
    auto session = BaseitemReader::create_session();
    for (const auto kind : { 0, 1, 2, 3, 4, 5, 8, 9, 10, 11, 15, 69, 70, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 105, 106, 107, 127 }) {
        check_pval_boundaries(kind, 0, 0);
    }
}

TEST_CASE("BaseitemReader validates inherited pval after changing item kind")
{
    BaseitemStateGuard guard;
    auto original = make_baseitem();
    original["itemkind"]["type_value"] = static_cast<int>(ItemKindType::SWORD);
    original["parameter_value"] = 128;
    REQUIRE_UNARY(test::read_record<BaseitemReader>(original).has_value());
    auto &items = BaseitemList::get_instance();
    const auto previous_ids = items.collect_valid_bi_ids();
    for (const auto null_value : { false, true }) {
        auto data = make_baseitem();
        data["itemkind"]["type_value"] = static_cast<int>(ItemKindType::STAFF);
        if (null_value) {
            data["parameter_value"] = nullptr;
        }
        CHECK_EQ(test::to_error_code(test::read_record<BaseitemReader>(data)), ParseErrorType::INVALID_PVAL);
        CHECK_EQ(items.size(), 2);
        CHECK_EQ(items.get_baseitem(1).bi_key, BaseitemKey(ItemKindType::SWORD, 1));
        CHECK_EQ(items.get_baseitem(1).pval, 128);
        CHECK_EQ(items.collect_valid_bi_ids(), previous_ids);
    }
}

TEST_CASE("BaseitemReader accepts only defined item kinds up to 127")
{
    auto session = BaseitemReader::create_session();
    // 範囲外 (-1, 128, 129) も範囲内で未定義の種別も INVALID_VALUE で、どちらの経路でも同じ診断になるため区別しない
    for (const auto kind : { -1, 6, 12, 13, 14, 24, 41, 64, 100, 126, 128, 129 }) {
        CAPTURE(kind);
        auto data = make_baseitem();
        data["itemkind"]["type_value"] = kind;
        check_baseitem_boundary(data, false);
    }
    for (const auto kind : { 0, 15, 127 }) {
        auto data = make_baseitem();
        data["itemkind"]["type_value"] = kind;
        check_baseitem_boundary(data, true);
    }
}

TEST_CASE("BaseitemReader bounds subtypes by the indexed tables")
{
    auto session = BaseitemReader::create_session();
    for (const auto kind : { 19, 20, 21, 22, 23, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 105, 106, 107, 55, 65, 66, 16, 30, 1 }) {
        const auto maximum = (kind >= 19 && kind <= 23) ? 63 : kind >= 90 ? 3
                                                           : kind == 55   ? 32
                                                           : kind == 65   ? 31
                                                           : kind == 66   ? 30
                                                                          : 128;
        for (const auto subtype : { -1, 0, maximum, maximum + 1 }) {
            CAPTURE(kind);
            CAPTURE(subtype);
            auto data = make_baseitem();
            data["itemkind"]["type_value"] = kind;
            data["itemkind"]["subtype_value"] = subtype;
            data["parameter_value"] = (kind == 55 || kind == 65 || kind == 66) ? 1 : 0;
            check_baseitem_boundary(data, subtype >= 0 && subtype <= maximum);
        }
    }
}

TEST_CASE("BaseitemReader caps costs like egos and limits gold separately")
{
    auto session = BaseitemReader::create_session();
    for (const auto kind : { 1, 127 }) {
        const auto maximum = kind == 127 ? 1024 : 67108863;
        for (const auto cost : { -1, 0, maximum, maximum + 1 }) {
            CAPTURE(kind);
            CAPTURE(cost);
            auto data = make_baseitem();
            data["itemkind"]["type_value"] = kind;
            data["cost"] = cost;
            check_baseitem_boundary(data, cost >= 0 && cost <= maximum);
        }
    }
}

TEST_CASE("BaseitemReader pins flag array type errors and missing values")
{
    for (const auto *path : { "/flags" }) {
        for (const auto *input : { "42", "[1]", "null", "missing", "[]" }) {
            CAPTURE(path);
            CAPTURE(input);
            BaseitemStateGuard guard;
            auto data = make_baseitem();
            const auto pointer = nlohmann::json::json_pointer(path);
            const std::string input_text = input;
            if (input_text == "missing") {
                data[pointer.parent_pointer()].erase(pointer.back());
            } else {
                data[pointer] = nlohmann::json::parse(input);
            }
            auto expected = ParseErrorType::NONE;
            if (input_text == "42") {
                expected = ParseErrorType::INVALID_TYPE;
            } else if (input_text == "[1]") {
                expected = ParseErrorType::INVALID_TYPE;
            }
            CHECK_EQ(test::to_error_code(test::read_record<BaseitemReader>(data)), expected);
        }
    }
}

TEST_CASE("BaseitemReader preserves symbol error codes and validation precedence")
{
    BaseitemStateGuard guard;
    auto session = BaseitemReader::create_session();
    struct InvalidSymbol {
        const char *json;
        ParseErrorType error;
    };
    const InvalidSymbol cases[] = {
        { R"(null)", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"(42)", ParseErrorType::INVALID_TYPE },
        { R"([])", ParseErrorType::INVALID_TYPE },
        { R"(true)", ParseErrorType::INVALID_TYPE },
        { R"("bad")", ParseErrorType::INVALID_TYPE },
        { R"({})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":null,"color":"White"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":42,"color":"White"})", ParseErrorType::INVALID_TYPE },
        { R"({"character":true,"color":"White"})", ParseErrorType::INVALID_TYPE },
        { R"({"character":[],"color":"White"})", ParseErrorType::INVALID_TYPE },
        { R"({"character":{},"color":"White"})", ParseErrorType::INVALID_TYPE },
        { R"({"color":null,"character":"!"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color":42,"character":"!"})", ParseErrorType::INVALID_TYPE },
        { R"({"color":true,"character":"!"})", ParseErrorType::INVALID_TYPE },
        { R"({"color":[],"character":"!"})", ParseErrorType::INVALID_TYPE },
        { R"({"color":{},"character":"!"})", ParseErrorType::INVALID_TYPE },
        { R"({"character":"!"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color":"White"})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character":"","color":"White"})", ParseErrorType::INVALID_VALUE },
        { R"({"character":"!!","color":"White"})", ParseErrorType::INVALID_VALUE },
        { R"({"character":"\u3042","color":"White"})", ParseErrorType::INVALID_VALUE },
        { R"({"character":"!","color":"UNKNOWN"})", ParseErrorType::INVALID_FLAG },
        { R"({"character":"","color":"UNKNOWN"})", ParseErrorType::INVALID_VALUE },
        { R"({"character":"","color":42})", ParseErrorType::INVALID_VALUE },
        { R"({"character":""})", ParseErrorType::INVALID_VALUE },
    };
    for (const auto &invalid : cases) {
        CAPTURE(invalid.json);
        auto data = make_baseitem();
        data["symbol"] = nlohmann::json::parse(invalid.json);
        CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), invalid.error);
    }
    auto data = make_baseitem();
    data.erase("symbol");
    CHECK_EQ(test::to_error_code(test::read_and_commit(BaseitemReader(data, session), session)), ParseErrorType::TOO_FEW_ARGUMENTS);
}

TEST_CASE("BaseitemReader limits weight to the shared item weight cap")
{
    for (const auto weight : { -1, 0, ITEM_WEIGHT_MAX, ITEM_WEIGHT_MAX + 1 }) {
        CAPTURE(weight);
        BaseitemStateGuard guard;
        auto session = BaseitemReader::create_session();
        auto data = make_baseitem();
        data["weight"] = weight;
        const auto accepted = weight >= 0 && weight <= ITEM_WEIGHT_MAX;
        const auto result = test::read_and_commit(BaseitemReader(data, session), session);
        CHECK_EQ(test::to_error_code(result), (accepted ? ParseErrorType::NONE : ParseErrorType::INVALID_VALUE));
        CHECK_EQ(BaseitemList::get_instance().empty(), !accepted);
        if (accepted) {
            CHECK_EQ(BaseitemList::get_instance().get_baseitem(1).weight, weight);
        }
    }
}
