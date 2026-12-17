#include "artifact/fixed-art-types.h"
#include "artifact/random-art-bias-types.h"
#include "artifact/random-art-resistance.h"
#include "object-enchant/object-ego.h"
#include "object-enchant/tr-types.h"
#include "object/object-value.h"
#include "object/tval-types.h"
#include "system/artifact/artifact-definition.h"
#include "system/artifact/artifact-list.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/baseitem/baseitem-list.h"
#include "system/baseitem/baseitem-record.h"
#include "system/baseitem/baseitem-records.h"
#include "system/gamevalue.h"
#include "system/item/item-entity.h"
#include "term/z-rand.h"
#include "test/scoped-ego-list.h"
#include "test/scoped-rng.h"
#include "test/scoped-vector-wrapper.h"
#include "test/system/artifact-list-test-access.h"
#include <cstdint>
#include <doctest/doctest.h>
#include <initializer_list>
#include <limits>
#include <ranges>
#include <utility>

/*!
 * @brief 対象モジュールの数値境界と通常値の計算結果を確認する
 */
TEST_CASE("ItemEntity calc_price discounts large prices without multiplication overflow")
{
    test::ScopedEgoList saved_egos;
    auto &ego = egos_info.try_emplace(EgoType::A_MORGUL).first->second;
    ego.cost = 12345;
    test::ScopedVectorWrapper<BaseitemList> saved_items{ BaseitemList::get_instance() };
    test::ScopedVectorWrapper<BaseitemRecords> saved_records{ BaseitemRecords::get_instance() };
    BaseitemRecords::get_instance().initialize(2);
    auto &items = BaseitemList::get_instance();
    items.resize(2);
    auto &base = items.get_baseitem(1);
    base.name = "Test";
    base.bi_key = BaseitemKey(ItemKindType::RING, 1);
    base.cost = 99999999;
    ego.cost = 67108863;
    ItemEntity item;
    item.bi_id = 1;
    item.bi_key = base.bi_key;
    item.ego_idx = EgoType::A_MORGUL;
    item.mark_as_known();
    item.discount = 50;
    CHECK_EQ(item.calc_price(), 83554431);
    item.discount = 90;
    CHECK_EQ(item.calc_price(), 16710887);
    base.cost = 50;
    ego.cost = 100;
    item.discount = 50;
    CHECK_EQ(item.calc_price(), 75);
}

TEST_CASE("ItemEntity can_be_sensed accepts only the kinds that pseudo-identification handles")
{
    // 定期の擬似鑑定が扱う、武器・防具・矢弾・カード・装飾品の種類
    for (const auto tval : { ItemKindType::SHOT, ItemKindType::ARROW, ItemKindType::BOLT, ItemKindType::BOW, ItemKindType::DIGGING, ItemKindType::HAFTED,
             ItemKindType::POLEARM, ItemKindType::SWORD, ItemKindType::BOOTS, ItemKindType::GLOVES, ItemKindType::HELM, ItemKindType::CROWN,
             ItemKindType::SHIELD, ItemKindType::CLOAK, ItemKindType::SOFT_ARMOR, ItemKindType::HARD_ARMOR, ItemKindType::DRAG_ARMOR, ItemKindType::CARD,
             ItemKindType::RING, ItemKindType::AMULET, ItemKindType::LITE, ItemKindType::FIGURINE }) {
        ItemEntity item;
        item.bi_key = BaseitemKey(tval, 0);
        CAPTURE(static_cast<int>(tval));
        CHECK_UNARY(item.can_be_sensed());
    }

    for (const auto tval : { ItemKindType::POTION, ItemKindType::SCROLL, ItemKindType::FOOD, ItemKindType::WAND, ItemKindType::STAFF, ItemKindType::ROD, ItemKindType::FLASK }) {
        ItemEntity item;
        item.bi_key = BaseitemKey(tval, 0);
        CAPTURE(static_cast<int>(tval));
        CHECK_UNARY_FALSE(item.can_be_sensed());
    }
}

TEST_CASE("ItemEntity sense sets the feeling and the sensed flag")
{
    ItemEntity item;
    item.sense(FEEL_EXCELLENT);

    CHECK_EQ(item.feeling, FEEL_EXCELLENT);
    CHECK_UNARY(item.has_identification_flag(IdentificationFlag::SENSE));
}

TEST_CASE("ItemEntity remove_curses clears the curses, the feeling and the sensed flag")
{
    ItemEntity item;
    item.curse_flags.set({ CurseTraitType::CURSED, CurseTraitType::HEAVY_CURSE });
    item.sense(FEEL_CURSED);
    item.remove_curses();

    CHECK_UNARY_FALSE(item.is_cursed());
    CHECK_EQ(item.feeling, FEEL_NONE);
    CHECK_UNARY_FALSE(item.has_identification_flag(IdentificationFlag::SENSE));
}

TEST_CASE("ItemEntity remove_curses keeps an identified item identified")
{
    ItemEntity item;
    item.curse_flags.set(CurseTraitType::CURSED);
    item.mark_as_known();
    item.remove_curses();

    CHECK_UNARY_FALSE(item.is_cursed());
    CHECK_UNARY(item.has_identification_flag(IdentificationFlag::KNOWN));
}

TEST_CASE("ItemEntity add_curses turns the feeling of a sensed item into a cursed one")
{
    ItemEntity item;
    item.sense(FEEL_EXCELLENT);

    CHECK_UNARY(item.add_curses({ CurseTraitType::CURSED, CurseTraitType::HEAVY_CURSE }));
    CHECK_UNARY(item.curse_flags.has_all_of({ CurseTraitType::CURSED, CurseTraitType::HEAVY_CURSE }));
    CHECK_EQ(item.feeling, FEEL_WORTHLESS);
    CHECK_UNARY(item.has_identification_flag(IdentificationFlag::SENSE));
}

TEST_CASE("ItemEntity add_curses leaves an unsensed item without a feeling")
{
    ItemEntity item;

    CHECK_UNARY(item.add_curses({ CurseTraitType::CURSED }));
    CHECK_EQ(item.feeling, FEEL_NONE);
    CHECK_UNARY_FALSE(item.has_identification_flag(IdentificationFlag::SENSE));
}

TEST_CASE("ItemEntity add_curses keeps the feeling when no curse is added")
{
    ItemEntity item;
    item.curse_flags.set(CurseTraitType::CURSED);
    item.sense(FEEL_CURSED);

    CHECK_UNARY_FALSE(item.add_curses({ CurseTraitType::CURSED }));
    CHECK_EQ(item.feeling, FEEL_CURSED);
}

TEST_CASE("ItemEntity add_curses adds the curses when only some of them are new")
{
    ItemEntity item;
    item.curse_flags.set(CurseTraitType::CURSED);
    item.sense(FEEL_AVERAGE);

    CHECK_UNARY(item.add_curses({ CurseTraitType::CURSED, CurseTraitType::HEAVY_CURSE }));
    CHECK_UNARY(item.curse_flags.has(CurseTraitType::HEAVY_CURSE));
    CHECK_EQ(item.feeling, FEEL_CURSED);
}

TEST_CASE("ItemEntity add_curses keeps a sensed feeling that already shows the curse")
{
    for (const auto feel : { FEEL_TERRIBLE, FEEL_WORTHLESS, FEEL_CURSED }) {
        ItemEntity item;
        item.curse_flags.set(CurseTraitType::CURSED);
        item.sense(feel);
        CAPTURE(static_cast<int>(feel));

        CHECK_UNARY(item.add_curses({ CurseTraitType::HEAVY_CURSE }));
        CHECK_EQ(item.feeling, feel);
    }
}

TEST_CASE("ItemEntity match_feeling_to_curses keeps only a curse feeling on an unsensed item")
{
    ItemEntity cursed_feeling_item;
    cursed_feeling_item.feeling = FEEL_CURSED;
    cursed_feeling_item.match_feeling_to_curses();
    CHECK_EQ(cursed_feeling_item.feeling, FEEL_CURSED);

    ItemEntity average_feeling_item;
    average_feeling_item.feeling = FEEL_AVERAGE;
    average_feeling_item.match_feeling_to_curses();
    CHECK_EQ(average_feeling_item.feeling, FEEL_NONE);
}

TEST_CASE("ItemEntity match_feeling_to_curses leaves an identified item without a feeling")
{
    ItemEntity item;
    item.mark_as_known();
    item.set_identification_flag(IdentificationFlag::SENSE); // 古いセーブに残りうる状態 (以前は呪われた品を装備すると鑑定済みでも付いた)
    item.match_feeling_to_curses();

    CHECK_EQ(item.feeling, FEEL_NONE);
}

TEST_CASE("ItemEntity find_curse_feeling gives a cursed feeling to a cursed item that can be sensed")
{
    ItemEntity item;
    item.bi_key = BaseitemKey(ItemKindType::SWORD, 0);
    CHECK_UNARY_FALSE(item.find_curse_feeling().has_value());

    item.curse_flags.set(CurseTraitType::CURSED);
    CHECK_EQ(item.find_curse_feeling(), FEEL_CURSED);

    item.sense(FEEL_SPECIAL);
    CHECK_EQ(item.find_curse_feeling(), FEEL_TERRIBLE);

    item.sense(FEEL_EXCELLENT);
    CHECK_EQ(item.find_curse_feeling(), FEEL_WORTHLESS);

    item.sense(FEEL_NONE); // 古いセーブに残りうる状態 (以前は呪われた品を装備すると感触の無いまま付いた)
    CHECK_EQ(item.find_curse_feeling(), FEEL_CURSED);

    item.sense(FEEL_BROKEN); // 壊れているは呪いを表さない
    CHECK_EQ(item.find_curse_feeling(), FEEL_CURSED);
}

TEST_CASE("ItemEntity find_curse_feeling uses only a curse feeling of an unsensed item")
{
    // 修正前の呪い感知は SENSE を付けずに感触を付けていた
    for (const auto feel : { FEEL_TERRIBLE, FEEL_WORTHLESS, FEEL_CURSED }) {
        ItemEntity item;
        item.bi_key = BaseitemKey(ItemKindType::SWORD, 0);
        item.curse_flags.set(CurseTraitType::CURSED);
        item.feeling = feel;
        CAPTURE(static_cast<int>(feel));
        CHECK_EQ(item.find_curse_feeling(), feel);
    }

    ItemEntity item;
    item.bi_key = BaseitemKey(ItemKindType::SWORD, 0);
    item.curse_flags.set(CurseTraitType::CURSED);
    item.feeling = FEEL_EXCELLENT;
    CHECK_EQ(item.find_curse_feeling(), FEEL_CURSED);
}

TEST_CASE("ItemEntity find_curse_feeling skips items whose feeling cannot change")
{
    for (const auto feel : { FEEL_TERRIBLE, FEEL_WORTHLESS, FEEL_CURSED }) {
        ItemEntity sensed_item;
        sensed_item.bi_key = BaseitemKey(ItemKindType::SWORD, 0);
        sensed_item.curse_flags.set(CurseTraitType::CURSED);
        sensed_item.sense(feel);
        CAPTURE(static_cast<int>(feel));
        CHECK_UNARY_FALSE(sensed_item.find_curse_feeling().has_value());
    }

    ItemEntity uncursed_item;
    uncursed_item.bi_key = BaseitemKey(ItemKindType::SWORD, 0);
    uncursed_item.sense(FEEL_AVERAGE);
    CHECK_UNARY_FALSE(uncursed_item.find_curse_feeling().has_value());

    ItemEntity known_item;
    known_item.bi_key = BaseitemKey(ItemKindType::SWORD, 0);
    known_item.curse_flags.set(CurseTraitType::CURSED);
    known_item.mark_as_known();
    CHECK_UNARY_FALSE(known_item.find_curse_feeling().has_value());

    ItemEntity potion;
    potion.bi_key = BaseitemKey(ItemKindType::POTION, 0);
    potion.curse_flags.set(CurseTraitType::CURSED);
    CHECK_UNARY_FALSE(potion.find_curse_feeling().has_value());
}

TEST_CASE("ItemEntity is_blessed finds the blessing on the base item, the ego and the item itself")
{
    test::ScopedEgoList saved_egos;
    auto &ego = egos_info.try_emplace(EgoType::A_MORGUL).first->second;
    test::ScopedVectorWrapper<BaseitemList> saved_items{ BaseitemList::get_instance() };
    auto &items = BaseitemList::get_instance();
    items.resize(2);
    auto &base = items.get_baseitem(1);
    base.name = "Test";
    base.bi_key = BaseitemKey(ItemKindType::SWORD, 1);
    ItemEntity item;
    item.bi_id = 1;
    item.bi_key = base.bi_key;

    SUBCASE("an item without the flag is not blessed")
    {
        // 祝福と関係のない特性は祝福として数えない
        base.flags.set(TR_VORPAL);
        item.art_flags.set(TR_SLAY_EVIL);
        CHECK_UNARY_FALSE(item.is_blessed());
    }

    SUBCASE("the blessing of the base item counts")
    {
        base.flags.set(TR_BLESSED);
        CHECK_UNARY(item.is_blessed());
    }

    SUBCASE("the blessing of the ego counts only for an item of that ego")
    {
        ego.flags.set(TR_BLESSED);
        CHECK_UNARY_FALSE(item.is_blessed());

        item.ego_idx = EgoType::A_MORGUL;
        CHECK_UNARY(item.is_blessed());
    }

    SUBCASE("the blessing of the fixed artifact counts")
    {
        // 固定アーティファクトの特性は、ベースアイテムの特性を置き換える
        test::ArtifactListTestAccess saved_artifacts;
        ArtifactDefinition blessed_artifact;
        blessed_artifact.flags.set(TR_BLESSED);
        ArtifactList::get_instance().emplace(FixedArtifactId::JUDGE, std::move(blessed_artifact));
        ArtifactList::get_instance().emplace(FixedArtifactId::POWER, ArtifactDefinition{});

        item.fa_id = FixedArtifactId::JUDGE;
        CHECK_UNARY(item.is_blessed());

        base.flags.set(TR_BLESSED);
        item.fa_id = FixedArtifactId::POWER;
        CHECK_UNARY_FALSE(item.is_blessed());
    }

    SUBCASE("the blessing given to the item itself counts")
    {
        item.art_flags.set(TR_BLESSED);
        CHECK_UNARY(item.is_blessed());
    }

    SUBCASE("the blessing counts even on an unidentified item")
    {
        // 鑑定の状態は見ない (get_flags_known() ではなく get_flags() で判定する)
        item.art_flags.set(TR_BLESSED);
        CHECK_UNARY(item.has_not_identification_flag(IdentificationFlag::KNOWN));
        CHECK_UNARY(item.has_not_identification_flag(IdentificationFlag::FULL_KNOWN));
        CHECK_UNARY(item.is_blessed());
    }
}

TEST_CASE("ItemEntity is_unsuitable_weapon_for_priest follows the kind of the weapon and its blessings")
{
    test::ScopedVectorWrapper<BaseitemList> saved_items{ BaseitemList::get_instance() };
    auto &items = BaseitemList::get_instance();
    items.resize(2);
    auto &base = items.get_baseitem(1);
    base.name = "Test";
    ItemEntity item;
    item.bi_id = 1;

    SUBCASE("a sword or a polearm is unsuitable until it is blessed")
    {
        for (const auto tval : { ItemKindType::SWORD, ItemKindType::POLEARM }) {
            CAPTURE(static_cast<int>(tval));
            base.bi_key = BaseitemKey(tval, 1);
            item.bi_key = base.bi_key;
            item.art_flags.clear();
            CHECK_UNARY(item.is_unsuitable_weapon_for_priest(TR_BLESSED));

            item.art_flags.set(TR_BLESSED);
            CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED));
        }
    }

    SUBCASE("the blessing of the base item also makes an edged weapon suitable")
    {
        base.bi_key = BaseitemKey(ItemKindType::SWORD, 1);
        base.flags.set(TR_BLESSED);
        item.bi_key = base.bi_key;
        CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED));
    }

    SUBCASE("only the blessing of the gods of the priest makes an edged weapon suitable")
    {
        base.bi_key = BaseitemKey(ItemKindType::SWORD, 1);
        item.bi_key = base.bi_key;
        CHECK_UNARY(item.is_unsuitable_weapon_for_priest(TR_BLESSED_EVIL));

        item.art_flags.set(TR_BLESSED);
        CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED));
        CHECK_UNARY(item.is_unsuitable_weapon_for_priest(TR_BLESSED_EVIL));

        item.art_flags.clear();
        item.art_flags.set(TR_BLESSED_EVIL);
        CHECK_UNARY(item.is_unsuitable_weapon_for_priest(TR_BLESSED));
        CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED_EVIL));

        // もう一方の神の祝福を持つ武器は、自らの神の祝福を併せ持っていてもふさわしくない
        item.art_flags.set(TR_BLESSED);
        CHECK_UNARY(item.is_unsuitable_weapon_for_priest(TR_BLESSED));
        CHECK_UNARY(item.is_unsuitable_weapon_for_priest(TR_BLESSED_EVIL));
    }

    SUBCASE("a melee weapon that is not edged is unsuitable only with the blessing of the other gods")
    {
        // 鈍器と掘削具は、祝福が無くても罰の対象にならない。もう一方の神の祝福があるときだけ罰の対象になる
        for (const auto tval : { ItemKindType::HAFTED, ItemKindType::DIGGING }) {
            CAPTURE(static_cast<int>(tval));
            base.bi_key = BaseitemKey(tval, 1);
            item.bi_key = base.bi_key;
            item.art_flags.clear();
            CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED));
            CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED_EVIL));

            item.art_flags.set(TR_BLESSED);
            CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED));
            CHECK_UNARY(item.is_unsuitable_weapon_for_priest(TR_BLESSED_EVIL));

            item.art_flags.clear();
            item.art_flags.set(TR_BLESSED_EVIL);
            CHECK_UNARY(item.is_unsuitable_weapon_for_priest(TR_BLESSED));
            CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED_EVIL));

            item.art_flags.set(TR_BLESSED);
            CHECK_UNARY(item.is_unsuitable_weapon_for_priest(TR_BLESSED));
            CHECK_UNARY(item.is_unsuitable_weapon_for_priest(TR_BLESSED_EVIL));
        }
    }

    SUBCASE("the blessing of the other gods on the base item also makes a weapon unsuitable")
    {
        base.bi_key = BaseitemKey(ItemKindType::HAFTED, 1);
        base.flags.set(TR_BLESSED);
        item.bi_key = base.bi_key;
        CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED));
        CHECK_UNARY(item.is_unsuitable_weapon_for_priest(TR_BLESSED_EVIL));
    }

    SUBCASE("an item that is not a melee weapon is never unsuitable")
    {
        // 射撃武器、矢、盾は、どちらの神の祝福があっても罰の対象にならない
        for (const auto tval : { ItemKindType::BOW, ItemKindType::ARROW, ItemKindType::SHIELD }) {
            CAPTURE(static_cast<int>(tval));
            base.bi_key = BaseitemKey(tval, 1);
            item.bi_key = base.bi_key;
            item.art_flags.clear();
            CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED));
            CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED_EVIL));

            item.art_flags.set(TR_BLESSED);
            CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED));
            CHECK_UNARY_FALSE(item.is_unsuitable_weapon_for_priest(TR_BLESSED_EVIL));
        }
    }

    SUBCASE("an empty slot is not unsuitable")
    {
        // 何も持っていない手のアイテムは、ベースアイテムを引かずに偽を返す
        const ItemEntity empty_item;
        CHECK_UNARY_FALSE(empty_item.is_valid());
        CHECK_UNARY_FALSE(empty_item.is_unsuitable_weapon_for_priest(TR_BLESSED));
        CHECK_UNARY_FALSE(empty_item.is_unsuitable_weapon_for_priest(TR_BLESSED_EVIL));
    }
}

namespace {
/*!
 * @brief 重ね合わせのテストに使うベースアイテムを 1 つだけ用意し、スコープを抜けるときに元へ戻す
 */
class ScopedStackableBaseitem {
public:
    ScopedStackableBaseitem(ItemKindType tval, short pval)
    {
        BaseitemRecords::get_instance().initialize(2);
        auto &items = BaseitemList::get_instance();
        items.resize(2);
        auto &base = items.get_baseitem(1);
        base.bi_key = BaseitemKey(tval, 1);
        base.pval = pval;
    }

    ScopedStackableBaseitem(const ScopedStackableBaseitem &) = delete;
    ScopedStackableBaseitem &operator=(const ScopedStackableBaseitem &) = delete;

    /*!
     * @brief 用意したベースアイテムの、鑑定済みのアイテムにする
     * @param item アイテムにする対象
     * @param number 個数
     * @param pval 魔法棒では充填数、ロッドでは充填の時間の合計
     * @param timeout ロッドの充填までの時間
     */
    void make_item(ItemEntity &item, ITEM_NUMBER number, PARAMETER_VALUE pval, TIME_EFFECT timeout = 0) const
    {
        item.bi_id = 1;
        item.bi_key = BaseitemList::get_instance().get_baseitem(1).bi_key;
        item.number = number;
        item.pval = pval;
        item.timeout = timeout;
        item.mark_as_known();
    }

private:
    test::ScopedVectorWrapper<BaseitemList> saved_items{ BaseitemList::get_instance() };
    test::ScopedVectorWrapper<BaseitemRecords> saved_records{ BaseitemRecords::get_instance() };
};
}

TEST_CASE("ItemEntity absorb_partially absorbs up to the stack limit and leaves the rest")
{
    const ScopedStackableBaseitem baseitem(ItemKindType::POTION, 0);
    ItemEntity item;
    ItemEntity other;
    baseitem.make_item(item, 60, 0);
    baseitem.make_item(other, 60, 0);
    REQUIRE_EQ(item.is_similar_part(other), 99);

    item.absorb_partially(other);
    CHECK_EQ(item.number, 99);
    CHECK_EQ(other.number, 21);
}

TEST_CASE("ItemEntity absorb_partially splits the charges of wands by the number of wands")
{
    const ScopedStackableBaseitem baseitem(ItemKindType::WAND, 0);
    ItemEntity item;
    ItemEntity other;
    baseitem.make_item(item, 50, 100);
    baseitem.make_item(other, 60, 120);
    REQUIRE_EQ(item.is_similar_part(other), 99);

    // 99 本まで重ねるので 49 本を移し、移した本数の分の充填数 (120 * 49 / 60) も移す
    item.absorb_partially(other);
    CHECK_EQ(item.number, 99);
    CHECK_EQ(item.pval, 100 + 98);
    CHECK_EQ(other.number, 11);
    CHECK_EQ(other.pval, 22);
}

TEST_CASE("ItemEntity absorb_partially splits the charging time of rods by the number of rods")
{
    // ロッドは充填の時間の合計が short に収まる本数 (32767 / 1000 = 32 本) までしか重ねない
    const ScopedStackableBaseitem baseitem(ItemKindType::ROD, 1000);
    ItemEntity item;
    ItemEntity other;
    baseitem.make_item(item, 20, 20000, 100);
    baseitem.make_item(other, 30, 30000, 600);
    REQUIRE_EQ(item.is_similar_part(other), 32);

    // 12 本を移し、移した本数の分の pval (30000 * 12 / 30) と充填までの時間 (600 * 12 / 30) も移す
    item.absorb_partially(other);
    CHECK_EQ(item.number, 32);
    CHECK_EQ(item.pval, 20000 + 12000);
    CHECK_EQ(item.timeout, 100 + 240);
    CHECK_EQ(other.number, 18);
    CHECK_EQ(other.pval, 18000);
    CHECK_EQ(other.timeout, 360);
}

namespace {
/*!
 * @brief 乱数のシードを固定して処理を呼び、乱数生成器を元へ戻してから結果を返す
 * @details 同じシードで先に引いた出目を、テストする処理の期待値にするために使う
 */
template <typename F>
auto call_with_seed(uint32_t seed, F func)
{
    const auto restore_rng = test::scoped_rng(seed);
    return func();
}
}

namespace {
/*!
 * @brief まだバイアスが無ければ付けた後のバイアスを返す
 */
RandomArtifactBias bias_if_none(RandomArtifactBias current, RandomArtifactBias added)
{
    return current == RandomArtifactBias::NONE ? added : current;
}
}

TEST_CASE("ItemEntity add_random_artifact_flag adds a missing flag and stops with the given chance")
{
    auto stopped = 0;
    constexpr auto trials = 30U;
    for (const auto seed : std::views::iota(0U, trials)) {
        CAPTURE(seed);
        // 同じシードで先に引いた 1/3 の出目が、続く付加を打ち切るかの答えになる
        const auto expected = call_with_seed(seed, [] { return one_in_(3); });

        const auto restore_rng = test::scoped_rng(seed);
        ItemEntity item;
        const auto stop = item.add_random_artifact_flag(TR_SPEED, 3);
        CHECK_EQ(stop, expected);
        CHECK_UNARY(item.art_flags.has(TR_SPEED));
        CHECK_EQ(item.art_flags.count(), 1U);
        stopped += stop ? 1 : 0;
    }

    // 打ち切る場合と続ける場合の両方を確かめている
    CHECK_GT(stopped, 0);
    CHECK_LT(stopped, static_cast<int>(trials));
}

TEST_CASE("ItemEntity add_random_artifact_flag always stops when the chance is one")
{
    const auto restore_rng = test::scoped_rng();
    ItemEntity item;
    CHECK_UNARY(item.add_random_artifact_flag(TR_STR, 1));
    CHECK_UNARY(item.art_flags.has(TR_STR));
}

TEST_CASE("ItemEntity add_random_artifact_flag keeps an existing flag without drawing a random number")
{
    const auto expected = call_with_seed(test::DEFAULT_RNG_SEED, [] { return randint0(10000); });

    const auto restore_rng = test::scoped_rng();
    ItemEntity item;
    item.art_flags.set(TR_SPEED);
    CHECK_UNARY_FALSE(item.add_random_artifact_flag(TR_SPEED, 1));
    CHECK_EQ(item.art_flags.count(), 1U);

    // 乱数を引いていなければ、次の出目はシードを固定した直後と同じになる
    CHECK_EQ(randint0(10000), expected);
}

TEST_CASE("ItemEntity add_random_artifact_immunity adds the immunity only when the chance passes")
{
    auto passed = 0;
    auto failed = 0;
    for (const auto seed : std::views::iota(0U, 200U)) {
        CAPTURE(seed);
        const auto chance_passes = call_with_seed(seed, [] { return one_in_(CHANCE_STRENGTHENING); });
        for (const auto initial_bias : { RandomArtifactBias::NONE, RandomArtifactBias::WARRIOR }) {
            CAPTURE(static_cast<int>(initial_bias));
            const auto restore_rng = test::scoped_rng(seed);
            ItemEntity item;
            item.artifact_bias = initial_bias;
            item.add_random_artifact_immunity(TR_IM_FIRE, RandomArtifactBias::FIRE);
            if (chance_passes) {
                // 免疫だけを付け、バイアスが無ければ免疫のバイアスにする
                CHECK_UNARY(item.art_flags.has(TR_IM_FIRE));
                CHECK_EQ(item.art_flags.count(), 1U);
                CHECK_EQ(item.artifact_bias, bias_if_none(initial_bias, RandomArtifactBias::FIRE));
            } else {
                // 確率の判定で 1 回引いた後に耐性の付加をやり直したのと同じ結果になり、免疫は付け足さない
                ItemEntity expected;
                expected.artifact_bias = initial_bias;
                call_with_seed(seed, [&expected] {
                    static_cast<void>(one_in_(CHANCE_STRENGTHENING));
                    random_resistance(&expected);
                });

                CHECK_EQ(item.art_flags.str(), expected.art_flags.str());
                CHECK_EQ(item.artifact_bias, expected.artifact_bias);
            }
        }

        (chance_passes ? passed : failed)++;
    }

    // 確率を通過する場合としない場合の両方を確かめている
    CHECK_GT(passed, 0);
    CHECK_GT(failed, 0);
}

TEST_CASE("ItemEntity add_random_artifact_aura adds the aura to an item that can have it")
{
    const auto expected_next = call_with_seed(test::DEFAULT_RNG_SEED, [] { return randint0(10000); });
    for (const auto tval : { ItemKindType::CLOAK, ItemKindType::SOFT_ARMOR, ItemKindType::HARD_ARMOR }) {
        CAPTURE(static_cast<int>(tval));
        for (const auto initial_bias : { RandomArtifactBias::NONE, RandomArtifactBias::WARRIOR }) {
            CAPTURE(static_cast<int>(initial_bias));
            const auto restore_rng = test::scoped_rng();
            ItemEntity item;
            item.bi_key = BaseitemKey(tval, 1);
            item.artifact_bias = initial_bias;
            item.add_random_artifact_aura(TR_SH_ELEC, RandomArtifactBias::ELEC);
            CHECK_UNARY(item.art_flags.has(TR_SH_ELEC));
            CHECK_EQ(item.art_flags.count(), 1U);
            CHECK_EQ(item.artifact_bias, bias_if_none(initial_bias, RandomArtifactBias::ELEC));

            // オーラを付けるときは乱数を引かない
            CHECK_EQ(randint0(10000), expected_next);
        }
    }
}

TEST_CASE("ItemEntity add_random_artifact_aura adds another resistance to an item that cannot have an aura")
{
    auto aura_bias_added = 0;
    for (const auto seed : std::views::iota(0U, 30U)) {
        CAPTURE(seed);
        for (const auto initial_bias : { RandomArtifactBias::NONE, RandomArtifactBias::WARRIOR }) {
            CAPTURE(static_cast<int>(initial_bias));
            ItemEntity expected;
            expected.bi_key = BaseitemKey(ItemKindType::RING, 1);
            expected.artifact_bias = initial_bias;
            call_with_seed(seed, [&expected] { random_resistance(&expected); });

            const auto restore_rng = test::scoped_rng(seed);
            ItemEntity item;
            item.bi_key = expected.bi_key;
            item.artifact_bias = initial_bias;
            item.add_random_artifact_aura(TR_SH_ELEC, RandomArtifactBias::ELEC);

            // オーラは付けずに耐性の付加をやり直し、その後もバイアスが無ければオーラのバイアスを付ける
            CHECK_UNARY_FALSE(item.art_flags.has(TR_SH_ELEC));
            CHECK_EQ(item.art_flags.str(), expected.art_flags.str());
            CHECK_EQ(item.artifact_bias, bias_if_none(expected.artifact_bias, RandomArtifactBias::ELEC));
            aura_bias_added += expected.has_bias() ? 0 : 1;
        }
    }

    // やり直しでバイアスが付かず、オーラのバイアスを付ける場合を確かめている
    CHECK_GT(aura_bias_added, 0);
}
