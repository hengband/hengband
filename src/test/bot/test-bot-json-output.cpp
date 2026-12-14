/*!
 * @file test-bot-json-output.cpp
 * @brief 制御サーバ・JSONL の出力のテスト
 */

#include "artifact/fixed-art-types.h"
#include "bot/bot-json-output.h"
#include "locale/localized-string.h"
#include "object-enchant/object-ego.h"
#include "object-enchant/tr-types.h"
#include "object/tval-types.h"
#include "player/player-known-flags.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/baseitem/baseitem-list.h"
#include "system/baseitem/baseitem-record.h"
#include "system/baseitem/baseitem-records.h"
#include "system/baseitem/baseitem-service.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-record.h"
#include "system/monster-entity.h"
#include "test/scoped-rng.h"
#include "test/scoped-vector-wrapper.h"
#include "test/system/monrace-list-test-access.h"
#include "util/enum-converter.h"
#include <algorithm>
#include <doctest/doctest.h>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

TEST_CASE("find_bot_knowledge_category maps knowledge menu keys to categories")
{
    CHECK_EQ(find_bot_knowledge_category('1'), BotKnowledgeCategory::ARTIFACTS_KNOWN);
    CHECK_EQ(find_bot_knowledge_category('2'), BotKnowledgeCategory::ARTIFACTS_IDENTIFIED);
    CHECK_EQ(find_bot_knowledge_category('3'), BotKnowledgeCategory::OBJECTS_KNOWN);
    CHECK_EQ(find_bot_knowledge_category('4'), BotKnowledgeCategory::UNIQUES_ALIVE);
    CHECK_EQ(find_bot_knowledge_category('5'), BotKnowledgeCategory::UNIQUES_DEAD);
    CHECK_EQ(find_bot_knowledge_category('6'), BotKnowledgeCategory::MONSTERS);
    CHECK_EQ(find_bot_knowledge_category('7'), BotKnowledgeCategory::KILL_COUNT);
    CHECK_EQ(find_bot_knowledge_category('8'), BotKnowledgeCategory::BOUNTY);
    CHECK_EQ(find_bot_knowledge_category('9'), BotKnowledgeCategory::HOME);
    CHECK_EQ(find_bot_knowledge_category('0'), BotKnowledgeCategory::EQUIP_RESISTANCES);
    CHECK_EQ(find_bot_knowledge_category('a'), BotKnowledgeCategory::FEATURES);
    CHECK_EQ(find_bot_knowledge_category('b'), BotKnowledgeCategory::SELF_INFO);
    CHECK_EQ(find_bot_knowledge_category('c'), BotKnowledgeCategory::MUTATIONS);
    CHECK_EQ(find_bot_knowledge_category('d'), BotKnowledgeCategory::WEAPON_EXP);
    CHECK_EQ(find_bot_knowledge_category('e'), BotKnowledgeCategory::SPELL_EXP);
    CHECK_EQ(find_bot_knowledge_category('f'), BotKnowledgeCategory::SKILL_EXP);
    CHECK_EQ(find_bot_knowledge_category('g'), BotKnowledgeCategory::VIRTUES);
    CHECK_EQ(find_bot_knowledge_category('h'), BotKnowledgeCategory::DUNGEONS);
    CHECK_EQ(find_bot_knowledge_category('i'), BotKnowledgeCategory::QUESTS);
    CHECK_EQ(find_bot_knowledge_category('j'), BotKnowledgeCategory::PETS);
    CHECK_EQ(find_bot_knowledge_category('k'), BotKnowledgeCategory::AUTOPICK);
}

TEST_CASE("find_bot_knowledge_category returns nullopt for keys without a list")
{
    CHECK_UNARY_FALSE(find_bot_knowledge_category(' ').has_value());
    CHECK_UNARY_FALSE(find_bot_knowledge_category('l').has_value());
    CHECK_UNARY_FALSE(find_bot_knowledge_category('A').has_value());
}

TEST_CASE("find_bot_snapshot_field maps the snapshot keys to fields")
{
    CHECK_EQ(find_bot_snapshot_field("turn"), BotSnapshotField::TURN);
    CHECK_EQ(find_bot_snapshot_field("clock"), BotSnapshotField::CLOCK);
    CHECK_EQ(find_bot_snapshot_field("player"), BotSnapshotField::PLAYER);
    CHECK_EQ(find_bot_snapshot_field("floor"), BotSnapshotField::FLOOR);
    CHECK_EQ(find_bot_snapshot_field("progress"), BotSnapshotField::PROGRESS);
    CHECK_EQ(find_bot_snapshot_field("health_bar"), BotSnapshotField::HEALTH_BAR);
    CHECK_EQ(find_bot_snapshot_field("riding_health_bar"), BotSnapshotField::RIDING_HEALTH_BAR);
    CHECK_EQ(find_bot_snapshot_field("visible_monsters"), BotSnapshotField::VISIBLE_MONSTERS);
    CHECK_EQ(find_bot_snapshot_field("detected_monsters"), BotSnapshotField::DETECTED_MONSTERS);
    CHECK_EQ(find_bot_snapshot_field("messages"), BotSnapshotField::MESSAGES);
    CHECK_EQ(find_bot_snapshot_field("inventory"), BotSnapshotField::INVENTORY);
    CHECK_EQ(find_bot_snapshot_field("equipment"), BotSnapshotField::EQUIPMENT);
}

TEST_CASE("find_bot_snapshot_field rejects keys that are always or separately included")
{
    // 常に載せる項目と、map で決める grid_map は選べない
    CHECK_UNARY_FALSE(find_bot_snapshot_field("type").has_value());
    CHECK_UNARY_FALSE(find_bot_snapshot_field("protocol_version").has_value());
    CHECK_UNARY_FALSE(find_bot_snapshot_field("input_context").has_value());
    CHECK_UNARY_FALSE(find_bot_snapshot_field("grid_map").has_value());
    CHECK_UNARY_FALSE(find_bot_snapshot_field("store").has_value());
    CHECK_UNARY_FALSE(find_bot_snapshot_field("Player").has_value());
    CHECK_UNARY_FALSE(find_bot_snapshot_field("").has_value());
}

TEST_CASE("make_bot_snapshot_field_names_json lists every field once")
{
    const auto names = make_bot_snapshot_field_names_json();
    REQUIRE_UNARY(names.is_array());
    CHECK_EQ(names.size(), static_cast<size_t>(enum2i(BotSnapshotField::MAX)));
    BotSnapshotFields found;
    for (const auto &name : names) {
        const auto field = find_bot_snapshot_field(name.get<std::string>());
        REQUIRE_UNARY(field.has_value());
        CHECK_UNARY_FALSE(found.has(*field));
        found.set(*field);
    }

    CHECK_EQ(found, make_all_bot_snapshot_fields());
}

TEST_CASE("parse_bot_snapshot_fields selects all fields for null")
{
    const auto fields = parse_bot_snapshot_fields(nullptr);
    REQUIRE_UNARY(fields.has_value());
    CHECK_EQ(*fields, make_all_bot_snapshot_fields());
}

TEST_CASE("parse_bot_snapshot_fields selects only the listed fields")
{
    const auto fields = parse_bot_snapshot_fields(nlohmann::json{ "player", "floor", "player" });
    REQUIRE_UNARY(fields.has_value());
    CHECK_EQ(*fields, BotSnapshotFields({ BotSnapshotField::PLAYER, BotSnapshotField::FLOOR }));

    const auto empty = parse_bot_snapshot_fields(nlohmann::json::array());
    REQUIRE_UNARY(empty.has_value());
    CHECK_UNARY(empty->none());
}

TEST_CASE("parse_bot_snapshot_fields rejects malformed or unknown fields")
{
    const auto not_array = parse_bot_snapshot_fields("player");
    REQUIRE_UNARY_FALSE(not_array.has_value());
    CHECK_EQ(not_array.error(), R"("fields" must be an array of strings)");

    const auto not_string = parse_bot_snapshot_fields(nlohmann::json{ "player", 1 });
    REQUIRE_UNARY_FALSE(not_string.has_value());
    CHECK_EQ(not_string.error(), R"("fields"[1] must be a string)");

    const auto unknown = parse_bot_snapshot_fields(nlohmann::json{ "player", "grid_map" });
    REQUIRE_UNARY_FALSE(unknown.has_value());
    CHECK_EQ(unknown.error(), R"(unknown field "grid_map" in "fields")");

    const auto empty_name = parse_bot_snapshot_fields(nlohmann::json{ "player", "" });
    REQUIRE_UNARY_FALSE(empty_name.has_value());
    CHECK_EQ(empty_name.error(), R"(unknown field "" in "fields")");
}

namespace {
constexpr short POTION_A_ID = 1;
constexpr short POTION_B_ID = 2;
constexpr short SWORD_ID = 3;

/*!
 * @brief 見た目を入れ替えた薬 2 種と、見た目の無い武器 1 種のベースアイテムを用意する
 * @details 薬 A は薬 B の見た目、薬 B は薬 A の見た目に割り当てる (ゲーム開始時の並べ替えに当たる)。
 */
class ScopedIdentityBaseitems {
public:
    ScopedIdentityBaseitems()
        : saved_items(BaseitemList::get_instance())
        , saved_records(BaseitemRecords::get_instance())
    {
        auto &items = BaseitemList::get_instance();
        items.resize(4);
        items.get_baseitem(POTION_A_ID).bi_key = BaseitemKey(ItemKindType::POTION, 10);
        items.get_baseitem(POTION_B_ID).bi_key = BaseitemKey(ItemKindType::POTION, 20);
        items.get_baseitem(SWORD_ID).bi_key = BaseitemKey(ItemKindType::SWORD, 5);
        auto &records = BaseitemRecords::get_instance();
        records.initialize(4);
        records.get_record(POTION_A_ID).set_appearance_id(POTION_B_ID);
        records.get_record(POTION_B_ID).set_appearance_id(POTION_A_ID);
        records.get_record(SWORD_ID).mark_awareness(true);
    }

    ScopedIdentityBaseitems(const ScopedIdentityBaseitems &) = delete;
    ScopedIdentityBaseitems &operator=(const ScopedIdentityBaseitems &) = delete;
    ScopedIdentityBaseitems(ScopedIdentityBaseitems &&) = delete;
    ScopedIdentityBaseitems &operator=(ScopedIdentityBaseitems &&) = delete;

private:
    test::ScopedVectorWrapper<BaseitemList> saved_items;
    test::ScopedVectorWrapper<BaseitemRecords> saved_records;
};
}

TEST_CASE("make_bot_item_identity_json shows only the flavor of an unaware item")
{
    const ScopedIdentityBaseitems baseitems;
    const ItemEntity item(POTION_A_ID);
    const auto ids = make_bot_item_identity_json(item, false);
    // 名前に出る見た目 (薬 B の flavor_name) の行を指し、中身 (薬 A) の ID や sval は出さない
    CHECK_EQ(ids, (nlohmann::json{ { "flavor_id", POTION_B_ID } }));
}

TEST_CASE("make_bot_item_identity_json follows the flavor shuffle except for a fixed flavor")
{
    test::ScopedVectorWrapper<BaseitemList> saved_items{ BaseitemList::get_instance() };
    test::ScopedVectorWrapper<BaseitemRecords> saved_records{ BaseitemRecords::get_instance() };
    const auto restore_rng = test::scoped_rng();
    constexpr short FIXED_ID = 9;
    auto &items = BaseitemList::get_instance();
    items.resize(FIXED_ID + 1);
    auto &records = BaseitemRecords::get_instance();
    records.initialize(FIXED_ID + 1);
    for (short bi_id = 1; bi_id <= FIXED_ID; ++bi_id) {
        auto &baseitem = items.get_baseitem(bi_id);
        baseitem.name = "Test";
        baseitem.bi_key = BaseitemKey(ItemKindType::POTION, bi_id);
        records.get_record(bi_id).set_appearance_id(bi_id);
    }
    items.get_baseitem(FIXED_ID).flags.set(TR_FIXED_FLAVOR);
    BaseitemService::shuffle_flavors();

    // 並べ替えた見た目は同じ tval の並べ替える品の見た目のどれかで、FIXED_FLAVOR の品は自分の行の見た目のまま
    std::vector<short> flavor_ids;
    for (short bi_id = 1; bi_id < FIXED_ID; ++bi_id) {
        const auto ids = make_bot_item_identity_json(ItemEntity(bi_id), false);
        REQUIRE_UNARY(ids.contains("flavor_id"));
        flavor_ids.push_back(ids["flavor_id"].get<short>());
    }
    std::ranges::sort(flavor_ids);
    CHECK_EQ(flavor_ids, (std::vector<short>{ 1, 2, 3, 4, 5, 6, 7, 8 }));
    CHECK_EQ(make_bot_item_identity_json(ItemEntity(FIXED_ID), false), (nlohmann::json{ { "flavor_id", FIXED_ID } }));
}

TEST_CASE("make_bot_item_identity_json shows nothing for an unaware item without a flavor")
{
    const ScopedIdentityBaseitems baseitems;
    BaseitemRecords::get_instance().get_record(SWORD_ID).mark_awareness(false);
    const ItemEntity item(SWORD_ID);
    CHECK_EQ(make_bot_item_identity_json(item, false), nlohmann::json::object());
}

TEST_CASE("make_bot_item_identity_json shows the sval instead of the flavor once aware")
{
    const ScopedIdentityBaseitems baseitems;
    BaseitemRecords::get_instance().get_record(POTION_A_ID).mark_awareness(true);
    const ItemEntity item(POTION_A_ID);
    CHECK_EQ(make_bot_item_identity_json(item, false), (nlohmann::json{ { "sval", 10 } }));
}

TEST_CASE("make_bot_item_identity_json hides the ego and the artifact until known")
{
    const ScopedIdentityBaseitems baseitems;
    ItemEntity ego(SWORD_ID);
    ego.ego_idx = EgoType::HA;
    ItemEntity artifact(SWORD_ID);
    artifact.fa_id = FixedArtifactId::JUDGE;

    SUBCASE("unidentified")
    {
        CHECK_EQ(make_bot_item_identity_json(ego, false), (nlohmann::json{ { "sval", 5 } }));
        CHECK_EQ(make_bot_item_identity_json(artifact, false), (nlohmann::json{ { "sval", 5 } }));
    }

    SUBCASE("identified")
    {
        ego.mark_as_known();
        artifact.mark_as_known();
        CHECK_EQ(make_bot_item_identity_json(ego, false), (nlohmann::json{ { "sval", 5 }, { "ego_id", enum2i(EgoType::HA) } }));
        CHECK_EQ(make_bot_item_identity_json(artifact, false), (nlohmann::json{ { "sval", 5 }, { "artifact_id", enum2i(FixedArtifactId::JUDGE) } }));
    }
}

TEST_CASE("make_bot_item_identity_json omits the artifact id of a random artifact")
{
    const ScopedIdentityBaseitems baseitems;
    ItemEntity item(SWORD_ID);
    item.randart_name = "of Test";
    item.mark_as_known();
    CHECK_EQ(make_bot_item_identity_json(item, false), (nlohmann::json{ { "sval", 5 } }));
}

TEST_CASE("make_bot_item_identity_json treats store stock as identified")
{
    const ScopedIdentityBaseitems baseitems;
    // 店の商品は、プレイヤーが未判明の種類でも中身を表示し、見た目を出さない
    const ItemEntity potion(POTION_A_ID);
    CHECK_EQ(make_bot_item_identity_json(potion, true), (nlohmann::json{ { "sval", 10 } }));
    ItemEntity ego(SWORD_ID);
    ego.ego_idx = EgoType::HA;
    CHECK_EQ(make_bot_item_identity_json(ego, true), (nlohmann::json{ { "sval", 5 }, { "ego_id", enum2i(EgoType::HA) } }));
}

TEST_CASE("make_bot_found_item_identity_json hides the ids while hallucinating")
{
    const ScopedIdentityBaseitems baseitems;
    ItemEntity item(SWORD_ID);
    item.ego_idx = EgoType::HA;
    item.mark_as_known();
    CHECK_UNARY(make_bot_found_item_identity_json(item, true).is_null());
    CHECK_EQ(make_bot_found_item_identity_json(item, false), make_bot_item_identity_json(item, false));
    const ItemEntity potion(POTION_A_ID);
    CHECK_UNARY(make_bot_found_item_identity_json(potion, true).is_null());
    CHECK_EQ(make_bot_found_item_identity_json(potion, false), (nlohmann::json{ { "flavor_id", POTION_B_ID } }));
}

TEST_CASE("make_bot_pet_row_json hides the race while hallucinating")
{
    test::MonraceListTestAccess monraces;
    auto &monrace = MonraceList::get_instance().emplace(static_cast<MonraceId>(1));
    monrace.name = LocalizedString("Test pet", "Test pet");
    MonsterEntity monster;
    monster.r_idx = static_cast<MonraceId>(1);
    CHECK_EQ(make_bot_pet_row_json(5, monster, false), (nlohmann::json{ { "index", 5 }, { "race_id", 1 }, { "name", "Test pet" } }));
    CHECK_EQ(make_bot_pet_row_json(5, monster, true), (nlohmann::json{ { "index", 5 }, { "hallucinated", true } }));
}

TEST_CASE("make_bot_player_ability_sources_json reports each source of the character sheet abilities")
{
    const std::vector<std::pair<std::string, tr_type>> abilities{
        { "hold_exp", TR_HOLD_EXP },
        { "warning", TR_WARNING },
        { "slow_digest", TR_SLOW_DIGEST },
        { "regenerate", TR_REGEN },
        { "levitation", TR_LEVITATION },
        { "reflect", TR_REFLECT },
        { "sustain_str", TR_SUST_STR },
        { "sustain_int", TR_SUST_INT },
        { "sustain_wis", TR_SUST_WIS },
        { "sustain_dex", TR_SUST_DEX },
        { "sustain_con", TR_SUST_CON },
        { "sustain_chr", TR_SUST_CHR },
    };
    // 供給源を 1 つずつ立て、そのキーの同じ供給源だけが true になることを確かめる
    const std::vector<std::pair<std::string, TrFlags PlayerKnownFlags::*>> source_members{
        { "equipment", &PlayerKnownFlags::equipment },
        { "permanent", &PlayerKnownFlags::permanent },
        { "temporary", &PlayerKnownFlags::temporary },
    };
    for (const auto &[key, flag] : abilities) {
        CAPTURE(key);
        for (const auto &[source, member] : source_members) {
            CAPTURE(source);
            PlayerKnownFlags flags;
            (flags.*member).set(flag);
            const auto sources = make_bot_player_ability_sources_json(flags);
            REQUIRE_UNARY(sources.contains(key));
            for (const auto &other : source_members) {
                CHECK_EQ(sources.at(key).at(other.first), (other.first == source));
            }
        }

        // 乗馬の分を持つのは浮遊だけ
        CHECK_EQ(make_bot_player_ability_sources_json({}).at(key).contains("riding"), (key == "levitation"));
    }
}

TEST_CASE("make_bot_player_ability_sources_json reports the levitation from the mount")
{
    // 乗馬の分は浮遊の riding にだけ出て、どの能力の供給源にも混ざらない
    PlayerKnownFlags riding_only;
    riding_only.riding.set(TR_LEVITATION);
    const auto riding_only_sources = make_bot_player_ability_sources_json(riding_only);
    for (const auto &[key, value] : riding_only_sources.items()) {
        CAPTURE(key);
        CHECK_EQ(value.at("equipment"), false);
        CHECK_EQ(value.at("permanent"), false);
        CHECK_EQ(value.at("temporary"), false);
    }

    PlayerKnownFlags flags;
    flags.equipment.set(TR_LEVITATION);
    CHECK_UNARY(make_bot_player_ability_sources_json(flags).at("levitation").at("riding").is_null());

    // 浮遊する馬に乗っている
    flags.riding.set(TR_LEVITATION);
    CHECK_EQ(make_bot_player_ability_sources_json(flags).at("levitation").at("riding"), true);

    // 浮遊しない馬に乗っていて、装備の浮遊があっても浮遊しない
    flags.riding.reset(TR_LEVITATION);
    flags.riding_negative.set(TR_LEVITATION);
    const auto sources = make_bot_player_ability_sources_json(flags);
    CHECK_EQ(sources.at("levitation").at("riding"), false);
    CHECK_EQ(sources.at("levitation").at("equipment"), true);
}
