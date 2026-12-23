/*
 * @file item-entity.cpp
 * @brief アイテム実体とそれにまつわる判定処理群
 * @details オブジェクトの状態を変更するメソッドは道半ば
 */

#include "system/item/item-entity.h"
#include "artifact/fixed-art-types.h"
#include "artifact/random-art-bias-types.h"
#include "artifact/random-art-effects.h"
#include "artifact/random-art-resistance.h"
#include "dungeon/quest.h"
#include "game-option/birth-options.h"
#include "game-option/game-play-options.h"
#include "object-enchant/activation-info-table.h"
#include "object-enchant/dragon-breaths-table.h"
#include "object-enchant/item-feeling.h"
#include "object-enchant/object-curse.h"
#include "object/object-value.h"
#include "object/tval-types.h"
#include "smith/object-smith.h"
#include "sv-definition/sv-lite-types.h"
#include "sv-definition/sv-ring-types.h"
#include "sv-definition/sv-weapon-types.h"
#include "system/artifact/artifact-definition.h"
#include "system/artifact/artifact-list.h"
#include "system/artifact/artifact-record.h"
#include "system/artifact/artifact-service.h"
#include "system/baseitem/baseitem-config.h"
#include "system/baseitem/baseitem-configs.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/baseitem/baseitem-list.h"
#include "system/baseitem/baseitem-record.h"
#include "system/baseitem/baseitem-records.h"
#include "system/dungeon/quest-definition.h"
#include "system/dungeon/quest-list.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/gamevalue.h"
#include "system/monrace/monrace-configs.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "term/term-color-types.h"
#include "term/z-rand.h"
#include "tracking/baseitem-tracker.h"
#include "util/bit-flags-calculator.h"
#include "util/enum-converter.h"
#include "util/string-processor.h"
#include "world/world.h"
#include <algorithm>
#include <fmt/format.h>
#include <sstream>

ItemEntity::ItemEntity()
    : bi_key(BaseitemKey(ItemKindType::NONE))
    , fa_id(FixedArtifactId::NONE)
{
}

ItemEntity::ItemEntity(short bi_id)
{
    this->generate(bi_id);
}

ItemEntity::ItemEntity(const BaseitemKey &bi_key)
{
    const auto &baseitems = BaseitemList::get_instance();
    this->generate(baseitems.lookup_baseitem_id(bi_key));
}

/*!
 * @brief アイテムを初期化する
 */
void ItemEntity::wipe()
{
    *this = {};
}

/*!
 * @brief アイテムを複製する
 * @return 複製したアイテム
 */
ItemEntity ItemEntity::clone() const
{
    return *this;
}

void ItemEntity::generate(const BaseitemKey &new_bi_key)
{
    const auto new_bi_id = BaseitemList::get_instance().lookup_baseitem_id(new_bi_key);
    this->generate(new_bi_id);
}

/*!
 * @brief アイテム構造体にベースアイテムを作成する
 * @param bi_id 新たに作成したいベースアイテム情報のID
 */
void ItemEntity::generate(short new_bi_id)
{
    const auto &baseitem = BaseitemList::get_instance().get_baseitem(new_bi_id);
    auto old_stack_idx = this->stack_idx;
    this->wipe();
    this->stack_idx = old_stack_idx;
    this->bi_id = new_bi_id;
    this->bi_key = baseitem.bi_key;
    this->pval = baseitem.pval;
    this->number = 1;
    this->weight = baseitem.weight;
    this->to_h = baseitem.to_h;
    this->to_d = baseitem.to_d;
    this->to_a = baseitem.to_a;
    this->ac = baseitem.ac;
    this->damage_dice = baseitem.damage_dice;

    if (baseitem.act_idx > RandomArtActType::NONE) {
        this->activation_id = baseitem.act_idx;
    }

    if (this->is_worthless()) {
        this->identification_flags.set(IdentificationFlag::BROKEN);
    }

    if (baseitem.gen_flags.has(ItemGenerationTraitType::CURSED)) {
        this->curse_flags.set(CurseTraitType::CURSED);
    }

    if (baseitem.gen_flags.has(ItemGenerationTraitType::HEAVY_CURSE)) {
        this->curse_flags.set(CurseTraitType::HEAVY_CURSE);
    }

    if (baseitem.gen_flags.has(ItemGenerationTraitType::PERMA_CURSE)) {
        this->curse_flags.set(CurseTraitType::PERMA_CURSE);
    }

    if (baseitem.gen_flags.has(ItemGenerationTraitType::RANDOM_CURSE0)) {
        this->curse_flags.set(get_curse(0, this));
    }

    if (baseitem.gen_flags.has(ItemGenerationTraitType::RANDOM_CURSE1)) {
        this->curse_flags.set(get_curse(1, this));
    }

    if (baseitem.gen_flags.has(ItemGenerationTraitType::RANDOM_CURSE2)) {
        this->curse_flags.set(get_curse(2, this));
    }
}

bool ItemEntity::is(ItemKindType tval) const
{
    return this->bi_key.is(tval);
}

/*!
 * @brief 武器か否かを判定する
 * @return 武器か否か
 */
bool ItemEntity::is_weapon() const
{
    return this->bi_key.is_weapon();
}

/*!
 * @brief 武器や矢弾として使用できるかを判定する
 * @return 武器や矢弾として使えるか否か
 */
bool ItemEntity::is_weapon_ammo() const
{
    return this->is_weapon() || this->is_ammo();
}

/*!
 * @brief 武器、防具、矢弾として使用できるかを判定する
 * @return 武器、防具、矢弾として使えるか否か
 */
bool ItemEntity::is_weapon_armour_ammo() const
{
    return this->is_weapon_ammo() || this->is_protector();
}

/*!
 * @brief 擬似鑑定で感触を得られる種類かを判定する
 * @return 武器・防具・矢弾・カード・指輪・アミュレット・光源・人形なら true
 */
bool ItemEntity::can_be_sensed() const
{
    return this->is_equipment() || (this->bi_key.tval() == ItemKindType::FIGURINE);
}

/*!
 * @brief 近接武器として装備できるかを判定する
 * @return 近接武器として使えるか否か
 */
bool ItemEntity::is_melee_weapon() const
{
    return this->bi_key.is_melee_weapon();
}

/*!
 * @brief エッセンスの付加可能な武器や矢弾かを判定する
 * @return エッセンスの付加可能な武器か矢弾か否か
 */
bool ItemEntity::is_melee_ammo() const
{
    return this->bi_key.is_melee_ammo();
}

/*!
 * @brief 装備可能であるかを判定する
 * @return 装備可能か否か
 */
bool ItemEntity::is_wearable() const
{
    return this->bi_key.is_wearable();
}

/*!
 * @brief 装備品であるかを判定する
 * @return 装備品か否か
 */
bool ItemEntity::is_equipment() const
{
    return this->bi_key.is_equipement();
}

/*!
 * @brief 武器匠の「武器」鑑定対象になるかを判定する
 * @return 鑑定対象か否か
 */
bool ItemEntity::is_orthodox_melee_weapons() const
{
    return this->bi_key.is_orthodox_melee_weapon();
}

/*!
 * @brief 修復対象となる壊れた武器かを判定する
 * @return 修復対象か否か
 */
bool ItemEntity::is_broken_weapon() const
{
    return this->bi_key.is_broken_weapon();
}

/*!
 * @brief 投射可能な武器かどうかを判定する
 * @return 投射可能か否か
 */
bool ItemEntity::is_throwable() const
{
    return this->bi_key.is_throwable();
}

/*!
 * @brief どちらの手にも装備できる武器かを判定する
 * @return 左右両方の手で装備可能か否か
 */
bool ItemEntity::is_wieldable_in_etheir_hand() const
{
    return this->bi_key.is_wieldable_in_etheir_hand();
}

/*!
 * @brief 強化可能武器であるかを判定する
 * @return 強化可能か否か
 */
bool ItemEntity::allow_enchant_weapon() const
{
    return this->is_weapon_ammo() && !this->should_refuse_enchant();
}

/*!
 * @brief 強化可能な近接武器であるかを判定する
 * @return 強化可能な近接武器か否か
 */
bool ItemEntity::allow_enchant_melee_weapon() const
{
    return this->is_melee_weapon() && !this->should_refuse_enchant();
}

/*!
 * @brief 両手持ち可能な武器かを判定する
 * @return 両手持ち可能か否か
 */
bool ItemEntity::allow_two_hands_wielding() const
{
    return this->is_melee_weapon() && ((this->weight > 99) || this->is(ItemKindType::POLEARM));
}

/*!
 * @brief 矢弾として使用できるかどうかを判定する
 * @return 矢弾として使えるか否か
 */
bool ItemEntity::is_ammo() const
{
    return this->bi_key.is_ammo();
}

/*!
 * @brief 対象の矢やクロスボウの矢の材料になるかを判定する
 * @return 材料にできるか否か
 */
bool ItemEntity::is_convertible() const
{
    return this->bi_key.is_convertible();
}

bool ItemEntity::is_lance() const
{
    return this->bi_key.is_lance();
}

/*!
 * @brief 防具かを判定する
 * @return 防具か否か
 */
bool ItemEntity::is_protector() const
{
    return this->bi_key.is_protector();
}

/*!
 * @brief オーラを纏える防具かどうかを判定する
 * @return オーラを纏えるか否か
 */
bool ItemEntity::can_be_aura_protector() const
{
    return this->bi_key.can_be_aura_protector();
}

/*!
 * @brief レアアイテムかどうかを判定する
 * @return レアアイテムか否か
 */
bool ItemEntity::is_rare() const
{
    return this->bi_key.is_rare();
}

/*!
 * @brief エゴアイテムかどうかを判定する
 * @return エゴアイテムか否か
 */
bool ItemEntity::is_ego() const
{
    return this->ego_idx != EgoType::NONE;
}

/*!
 * @brief 鍛冶師のエッセンス付加済かを判定する
 * @return エッセンス付加済か否か
 */
bool ItemEntity::is_smith() const
{
    return Smith::object_effect(this) || Smith::object_activation(this);
}

/*!
 * @brief 固定アーティファクトもしくはランダムアーティファクトであるかを判定する
 * @return 固定アーティファクトもしくはランダムアーティファクトか否か
 */
bool ItemEntity::is_fixed_or_random_artifact() const
{
    return this->is_fixed_artifact() || this->randart_name;
}

/*!
 * @brief 固定アーティファクトかを判定する
 * @return 固定アーティファクトか否か
 */
bool ItemEntity::is_fixed_artifact() const
{
    return !this->is_specific_artifact(FixedArtifactId::NONE);
}

/*!
 * @brief ランダムアーティファクトかを判定する
 * @return ランダムアーティファクトか否か
 */
bool ItemEntity::is_random_artifact() const
{
    return this->is_fixed_or_random_artifact() && !this->is_fixed_artifact();
}

/*!
 * @brief 通常のアイテムかを返す
 * @return アーティファクト、エゴ、鍛冶師エッセンス付加いずれでもないか、どれか1つであるか
 */
bool ItemEntity::is_nameless() const
{
    return !this->is_fixed_or_random_artifact() && !this->is_ego() && !this->is_smith();
}

bool ItemEntity::is_valid() const
{
    return this->bi_id != 0;
}

bool ItemEntity::is_broken() const
{
    return this->identification_flags.has(IdentificationFlag::BROKEN);
}

bool ItemEntity::is_cursed() const
{
    return this->curse_flags.any();
}

/*!
 * @brief 善の神に祝福されているかを判定する
 * @return 善の神に祝福されているか否か
 * @details アイテムが実際に持つ特性 (get_flags()) で判定する。鑑定の状態は見ない。
 * 邪の神の祝福 (TR_BLESSED_EVIL) は数えない。
 */
bool ItemEntity::is_blessed() const
{
    return this->get_flags().has(TR_BLESSED);
}

/*!
 * @brief プリーストにふさわしくない武器かを判定する
 * @param blessing プリーストの神の祝福 (TR_BLESSED か TR_BLESSED_EVIL)
 * @return プリーストにふさわしくない武器か否か
 * @details プリーストが持つと罰 (呪文の失敗率の上昇、命中・ダメージの低下) を受ける武器の条件である。
 * プリーストの神の祝福は第一領域の善悪で決まる (get_priest_blessing())。
 * - もう一方の神の祝福を持つ近接武器は、鈍器などの刃物でない武器でもふさわしくない。
 *   プリーストの神の祝福を併せ持っていても同じである (両方の神の祝福を持つ武器は、通常のプレイでは作られない)。
 * - 刃物 (剣・長柄武器) は、プリーストの神の祝福を持たなければふさわしくない。
 * - それ以外の近接武器と、近接武器でないアイテムは、ふさわしくない武器ではない。
 */
bool ItemEntity::is_unsuitable_weapon_for_priest(tr_type blessing) const
{
    if (!this->is_melee_weapon()) {
        return false;
    }

    const auto flags = this->get_flags();
    const auto other_blessing = (blessing == TR_BLESSED) ? TR_BLESSED_EVIL : TR_BLESSED;
    if (flags.has(other_blessing)) {
        return true;
    }

    const auto tval = this->bi_key.tval();
    const auto is_edged_weapon = (tval == ItemKindType::SWORD) || (tval == ItemKindType::POLEARM);
    return is_edged_weapon && flags.has_not(blessing);
}

bool ItemEntity::is_held_by_monster() const
{
    return this->held_m_idx != 0;
}

/*
 * @brief 鑑定済かを判定する
 * @return 鑑定済か否か
 */
bool ItemEntity::is_known() const
{
    const auto &baseitem = this->get_baseitem();
    const auto &baseitem_record = this->get_baseitem_record();
    return this->identification_flags.has(IdentificationFlag::KNOWN) || (baseitem.easy_know && baseitem_record.is_aware());
}

bool ItemEntity::is_fully_known() const
{
    return this->identification_flags.has(IdentificationFlag::FULL_KNOWN);
}

/*!
 * @brief ベースアイテムが鑑定済かを判定する
 * @return 鑑定済か否か
 */
bool ItemEntity::is_aware() const
{
    return this->get_baseitem_record().is_aware();
}

/*
 * @brief ベースアイテムが試行済かを判定する
 * @return 試行済か否か
 */
bool ItemEntity::is_tried() const
{
    return this->get_baseitem_record().is_tried();
}

/*!
 * @brief 薬であるかを判定する
 * @return 薬か否か
 */
bool ItemEntity::is_potion() const
{
    return this->bi_key.is(ItemKindType::POTION);
}

/*!
 * @brief 読めるアイテムかを判定する
 * @return 読めるか否か
 */
bool ItemEntity::is_readable() const
{
    auto can_read = this->bi_key.is_readable();
    can_read |= this->is_specific_artifact(FixedArtifactId::GHB);
    can_read |= this->is_specific_artifact(FixedArtifactId::POWER);
    return can_read;
}

/*!
 * @brief ランタンの燃料になるかを判定する
 * @return ランタンの燃料になるか否か
 */
bool ItemEntity::can_refill_lantern() const
{
    return this->is(ItemKindType::FLASK) || (this->bi_key == BaseitemKey(ItemKindType::LITE, SV_LITE_LANTERN));
}

/*!
 * @brief 松明に束ねられるかどうかを判定する
 * @return 松明に束ねられるか否か
 */
bool ItemEntity::can_refill_torch() const
{
    return this->bi_key == BaseitemKey(ItemKindType::LITE, SV_LITE_TORCH);
}

/*!
 * @brief 魔力充填が可能なアイテムかどうか判定する
 * @return 魔力充填が可能か否か
 */
bool ItemEntity::can_recharge() const
{
    return this->bi_key.can_recharge();
}

/*!
 * @brief 悪魔領域のグレーターデーモン召喚に利用可能な死体かどうかを判定する
 * @return 生贄に使用可能な死体か否か
 */
bool ItemEntity::is_offerable() const
{
    if (!this->is_corpse()) {
        return false;
    }

    return this->get_monrace().is_human();
}

/*!
 * @brief 魔道具として発動できるかを判定する
 * @return 発動可能か否か
 */
bool ItemEntity::is_activatable() const
{
    if (!this->is_known()) {
        return false;
    }

    const auto flags = this->get_flags();
    return flags.has(TR_ACTIVATE);
}

/*!
 * @brief 燃料として使えるかを判定する
 * @return 燃料か否か
 */
bool ItemEntity::is_fuel() const
{
    return this->bi_key.is_fuel();
}

/*!
 * @brief 魔法書かどうかを判定する
 * @return 魔法書か否か
 */
bool ItemEntity::is_spell_book() const
{
    return this->bi_key.is_spell_book();
}

/*!
 * @brief 同一の命中値上昇及びダメージ上昇があるかを判定する
 * @return 同一修正か
 * @details 鍛冶師が篭手に殺戮エッセンスを付加した場合のみこの判定に意味がある
 */
bool ItemEntity::is_glove_same_temper(const ItemEntity *j_ptr) const
{
    if (!this->is_smith() || !j_ptr->is_smith()) {
        return false;
    }

    if (this->smith_hit != j_ptr->smith_hit) {
        return true;
    }

    if (this->smith_damage != j_ptr->smith_damage) {
        return true;
    }

    return false;
}

/*!
 * @brief 「2つの～～」と重ねられるかを一般的に判定する
 * @return 重ねられるか
 * @details 個別のアイテムによっては別途条件があるが、それはこの関数では判定しない
 */
bool ItemEntity::can_pile(const ItemEntity *j_ptr) const
{
    if (this->is_known() != j_ptr->is_known()) {
        return false;
    }

    if (this->feeling != j_ptr->feeling) {
        return false;
    }

    if (this->to_h != j_ptr->to_h) {
        return false;
    }

    if (this->to_d != j_ptr->to_d) {
        return false;
    }

    if (this->to_a != j_ptr->to_a) {
        return false;
    }

    if (this->pval != j_ptr->pval) {
        return false;
    }

    if (this->is_fixed_or_random_artifact() || j_ptr->is_fixed_or_random_artifact()) {
        return false;
    }

    if (this->ego_idx != j_ptr->ego_idx) {
        return false;
    }

    if (this->timeout || j_ptr->timeout) {
        return false;
    }

    if (this->ac != j_ptr->ac) {
        return false;
    }

    if (this->damage_dice != j_ptr->damage_dice) {
        return false;
    }

    if (Smith::object_effect(this) != Smith::object_effect(j_ptr)) {
        return false;
    }

    if (Smith::object_activation(this) != Smith::object_activation(j_ptr)) {
        return false;
    }

    return true;
}

/*!
 * @brief アイテムのシンボルを取得する
 * @return シンボル
 * @details シンボル変更コマンドの影響を受けたくないので毎回ベースアイテムからシンボルを引っ張って返す.
 */
DisplaySymbol ItemEntity::get_symbol() const
{
    return { this->get_color(), this->get_character() };
}

/*!
 * @brief アイテム価格算出のメインルーチン
 * @return 判明している現価格
 */
int ItemEntity::calc_price() const
{
    int value;
    const auto is_worthless = this->is_broken() || this->is_cursed();
    if (this->is_known()) {
        if (is_worthless) {
            return 0;
        }

        value = object_value_real(this);
    } else {
        if (this->identification_flags.has(IdentificationFlag::SENSE) && is_worthless) {
            return 0;
        }

        value = this->get_baseitem_price();
    }

    if (this->discount) {
        value = clamp_price(int64_t{ value } - int64_t{ value } * this->discount / 100);
    }

    return value;
}

/*!
 * @brief 未鑑定なベースアイテムの基本価格を返す
 * @return オブジェクトの未鑑定価格
 */
int ItemEntity::get_baseitem_price() const
{
    if (this->is_aware()) {
        return this->get_baseitem().cost;
    }

    switch (this->bi_key.tval()) {
    case ItemKindType::FOOD:
        return 5;
    case ItemKindType::POTION:
    case ItemKindType::SCROLL:
        return 20;
    case ItemKindType::STAFF:
        return 70;
    case ItemKindType::WAND:
        return 50;
    case ItemKindType::ROD:
        return 90;
    case ItemKindType::RING:
    case ItemKindType::AMULET:
        return 45;
    case ItemKindType::FIGURINE:
        return this->calc_figurine_value();
    case ItemKindType::CAPTURE:
        return this->calc_capture_value();
    default:
        return 0;
    }
}

int ItemEntity::calc_figurine_value() const
{
    return this->get_monrace().calc_figurine_value();
}

int ItemEntity::calc_capture_value() const
{
    return this->get_monrace().calc_capture_value();
}

/*!
 * @brief 強化不能武器であるかを判定する
 * @return 強化不能か否か
 */
bool ItemEntity::should_refuse_enchant() const
{
    return this->bi_key.should_refuse_enchant();
}

bool ItemEntity::is_specific_artifact(FixedArtifactId id) const
{
    return this->fa_id == id;
}

bool ItemEntity::has_unidentified_name() const
{
    return this->bi_key.has_unidentified_name();
}

ItemKindType ItemEntity::get_arrow_kind() const
{
    return this->bi_key.get_arrow_kind();
}

bool ItemEntity::is_wand_rod() const
{
    return this->bi_key.is_wand_rod();
}

bool ItemEntity::is_wand_staff() const
{
    return this->bi_key.is_wand_staff();
}

short ItemEntity::get_bow_energy() const
{
    return this->bi_key.get_bow_energy();
}

int ItemEntity::get_arrow_magnification() const
{
    return this->bi_key.get_arrow_magnification();
}

bool ItemEntity::is_aiming_rod() const
{
    return this->bi_key.is_aiming_rod();
}

bool ItemEntity::is_lite_requiring_fuel() const
{
    return this->bi_key.is_lite_requiring_fuel();
}

bool ItemEntity::is_junk() const
{
    return this->bi_key.is_junk();
}

bool ItemEntity::is_armour() const
{
    return this->bi_key.is_armour();
}

bool ItemEntity::is_cross_bow() const
{
    return this->bi_key.is_cross_bow();
}

bool ItemEntity::is_corpse() const
{
    return this->bi_key.is_corpse();
}

bool ItemEntity::is_inscribed() const
{
    return this->inscription != tl::nullopt;
}

/*!
 * @brief オブジェクトから発動効果構造体を取得する。
 * @return 発動効果構造体 (なかったら無効イテレータ)
 */
std::vector<ActivationType>::const_iterator ItemEntity::find_activation_info() const
{
    const auto index = this->get_activation_index();
    return std::find_if(activation_info.begin(), activation_info.end(), [index](const auto &x) { return x.index == index; });
}

bool ItemEntity::has_activation() const
{
    return this->get_activation_index() != RandomArtActType::NONE;
}

bool ItemEntity::has_bias() const
{
    return this->artifact_bias != RandomArtifactBias::NONE;
}

bool ItemEntity::is_bounty() const
{
    if (this->bi_key.tval() != ItemKindType::MONSTER_REMAINS) {
        return false;
    }

    if (vanilla_town) {
        return false;
    }

    const auto monrace_id = this->get_monrace_id();
    if (MonraceList::is_tsuchinoko(monrace_id)) {
        return true;
    }

    const auto &world = AngbandWorld::get_instance();
    const auto &monraces = MonraceList::get_instance();
    const auto &monrace = monraces.get_monrace(monrace_id);
    if (world.knows_daily_bounty && (monrace.name == world.get_today_bounty().name)) {
        return true;
    }

    return monrace.is_bounty(true);
}

bool ItemEntity::is_target_of(QuestId quest_id) const
{
    if (!inside_quest(quest_id)) {
        return false;
    }

    const auto &quest = QuestList::get_instance().get_quest(quest_id);
    if (!quest.has_reward()) {
        return false;
    }

    if (quest.is_reward_instant_artifact()) {
        return false;
    }

    return quest.is_reward_target(this->bi_key);
}

const BaseitemDefinition &ItemEntity::get_baseitem() const
{
    return BaseitemList::get_instance().get_baseitem(this->bi_id);
}

BaseitemRecord &ItemEntity::get_baseitem_record() const
{
    return BaseitemRecords::get_instance().get_record(this->bi_id);
}

EgoItemDefinition &ItemEntity::get_ego() const
{
    return egos_info.at(this->ego_idx);
}

const ArtifactDefinition &ItemEntity::get_fixed_artifact() const
{
    return ArtifactList::get_instance().get_artifact(this->fa_id);
}

const tl::optional<short> &ItemEntity::get_fixed_artifact_floor_id() const
{
    return ArtifactRecords::get_instance().get_floor_id(this->fa_id);
}

void ItemEntity::set_fixed_artifact_floor_id(const tl::optional<short> &id)
{
    ArtifactRecords::get_instance().set_floor_id(this->fa_id, id);
}

TrFlags ItemEntity::get_flags() const
{
    const auto &baseitem = this->get_baseitem();
    auto flags = baseitem.flags;

    if (this->is_fixed_artifact()) {
        flags = this->get_fixed_artifact().flags;
    }

    if (this->is_ego()) {
        const auto &ego = this->get_ego();
        flags.set(ego.flags);
        this->modify_ego_lite_flags(flags);
    }

    flags.set(this->art_flags);
    if (auto effect = Smith::object_effect(this); effect) {
        auto tr_flags = Smith::get_effect_tr_flags(*effect);
        flags.set(tr_flags);
    }

    if (Smith::object_activation(this)) {
        flags.set(TR_ACTIVATE);
    }

    return flags;
}

TrFlags ItemEntity::get_flags_known() const
{
    TrFlags flags{};
    if (!this->is_aware()) {
        return flags;
    }

    const auto &baseitem = this->get_baseitem();
    flags = baseitem.flags;
    if (!this->is_known()) {
        return flags;
    }

    if (this->is_ego()) {
        const auto &ego = this->get_ego();
        flags.set(ego.flags);
        this->modify_ego_lite_flags(flags);
    }

    if (this->is_fully_known()) {
        if (this->is_fixed_artifact()) {
            flags = this->get_fixed_artifact().flags;
        }

        flags.set(this->art_flags);
    }

    if (auto effect = Smith::object_effect(this); effect) {
        auto tr_flags = Smith::get_effect_tr_flags(*effect);
        flags.set(tr_flags);
    }

    if (Smith::object_activation(this)) {
        flags.set(TR_ACTIVATE);
    }

    return flags;
}

/*!
 * @brief 発動効果の記述を生成する (メインルーチン)
 * @return 発動効果
 */
std::string ItemEntity::explain_activation() const
{
    const auto flags = this->get_flags();
    if (flags.has_not(TR_ACTIVATE)) {
        return _("なし", "nothing");
    }

    if (this->has_activation()) {
        return this->build_activation_description();
    }

    return _("何も起きない", "Nothing");
}

/*!
 * @brief アイテムのpvalがモンスター種族IDを指しているかチェックする
 * @return モンスター種族IDの意図で使われているか否か
 */
bool ItemEntity::has_monrace() const
{
    if ((this->pval < 0) || !this->bi_key.is_monster()) {
        return false;
    }

    if (!this->bi_key.is(ItemKindType::CAPTURE) && (this->pval == 0)) {
        return false;
    }

    const auto &monraces = MonraceList::get_instance();
    return this->pval < static_cast<short>(monraces.size());
}

/*!
 * @brief アイテムのpvalからモンスター種族を引いて返す
 * @return モンスター種族定義
 * @details 死体/骨・モンスターボール・人形・像が該当する.
 */
const MonraceDefinition &ItemEntity::get_monrace() const
{
    if (!this->has_monrace()) {
        const auto msg = fmt::format("This item is not related to monrace!: {}", this->build_item_info_for_debug());
        THROW_EXCEPTION(std::logic_error, msg);
    }

    const auto monrace_id = this->get_monrace_id();
    const auto &monraces = MonraceList::get_instance();
    return monraces.get_monrace(monrace_id);
}

void ItemEntity::track_baseitem() const
{
    BaseitemTracker::get_instance().set_trackee(this->bi_id);
}

/*!
 * @brief アイテムを同一スロットへ重ねることができるかどうかを返す
 * @param other 検証したいアイテムへの参照
 * @param allow_stack_force 銘と割引を無視して重ねるオプションに従うか (偽ならオプションを無効にしたときと同じに比べる)
 * @return 重ね合わせ可能ならばTRUE
 */
bool ItemEntity::is_similar(const ItemEntity &other, bool allow_stack_force) const
{
    const auto total = this->number + other.number;
    const auto max_num = this->is_similar_part(other, allow_stack_force);
    return (max_num != 0) && (total <= max_num);
}

/*!
 * @brief 両オブジェクトをスロットに重ね合わせ可能な最大数を返す
 * @param other 検証したいアイテムへの参照
 * @param allow_stack_force 銘と割引を無視して重ねるオプションに従うか (偽ならオプションを無効にしたときと同じに比べる)
 * @return 重ね合わせ可能なアイテム数
 */
int ItemEntity::is_similar_part(const ItemEntity &other, bool allow_stack_force) const
{
    if (this->bi_id != other.bi_id) {
        return 0;
    }

    constexpr auto max_stack_size = 99;
    auto max_num = max_stack_size;
    switch (this->bi_key.tval()) {
    case ItemKindType::CHEST:
    case ItemKindType::CARD:
    case ItemKindType::CAPTURE:
        return 0;
    case ItemKindType::STATUE: {
        if (this->bi_key.are_both_statue(other.bi_key) || (this->pval != other.pval)) {
            return 0;
        }

        break;
    }
    case ItemKindType::FIGURINE:
    case ItemKindType::MONSTER_REMAINS:
        if (this->pval != other.pval) {
            return 0;
        }

        break;
    case ItemKindType::FOOD:
    case ItemKindType::POTION:
    case ItemKindType::SCROLL:
        break;
    case ItemKindType::STAFF:
        if ((this->identification_flags.has_not(IdentificationFlag::EMPTY) && !this->is_known()) || (other.identification_flags.has_not(IdentificationFlag::EMPTY) && !other.is_known())) {
            return 0;
        }

        if (this->pval != other.pval) {
            return 0;
        }

        break;
    case ItemKindType::WAND:
        if ((this->identification_flags.has_not(IdentificationFlag::EMPTY) && !this->is_known()) || (other.identification_flags.has_not(IdentificationFlag::EMPTY) && !other.is_known())) {
            return 0;
        }

        break;
    case ItemKindType::ROD:
        max_num = std::min(max_num, MAX_SHORT / this->get_baseitem().pval);
        break;
    case ItemKindType::GLOVES:
        if (this->is_glove_same_temper(&other)) {
            return 0;
        }

        if (!this->is_known() || !other.is_known()) {
            return 0;
        }

        if (!this->can_pile(&other)) {
            return 0;
        }

        break;
    case ItemKindType::LITE:
        if (this->fuel != other.fuel) {
            return 0;
        }

        if (!this->is_known() || !other.is_known()) {
            return 0;
        }

        if (!this->can_pile(&other)) {
            return 0;
        }

        break;
    case ItemKindType::BOW:
    case ItemKindType::DIGGING:
    case ItemKindType::HAFTED:
    case ItemKindType::POLEARM:
    case ItemKindType::SWORD:
    case ItemKindType::BOOTS:
    case ItemKindType::HELM:
    case ItemKindType::CROWN:
    case ItemKindType::SHIELD:
    case ItemKindType::CLOAK:
    case ItemKindType::SOFT_ARMOR:
    case ItemKindType::HARD_ARMOR:
    case ItemKindType::DRAG_ARMOR:
    case ItemKindType::RING:
    case ItemKindType::AMULET:
    case ItemKindType::WHISTLE:
        if (!this->is_known() || !other.is_known()) {
            return 0;
        }

        if (!this->can_pile(&other)) {
            return 0;
        }

        break;
    case ItemKindType::BOLT:
    case ItemKindType::ARROW:
    case ItemKindType::SHOT:
        if (!this->can_pile(&other)) {
            return 0;
        }

        break;
    default:
        if (!this->is_known() || !other.is_known()) {
            return 0;
        }

        break;
    }

    if (this->art_flags != other.art_flags) {
        return 0;
    }

    if (this->curse_flags != other.curse_flags) {
        return 0;
    }

    if (this->identification_flags.has(IdentificationFlag::BROKEN) != other.identification_flags.has(IdentificationFlag::BROKEN)) {
        return 0;
    }

    if (this->is_inscribed() && other.is_inscribed() && (this->inscription != other.inscription)) {
        return 0;
    }

    if (!(allow_stack_force && stack_force_notes) && (this->inscription != other.inscription)) {
        return 0;
    }

    if (!(allow_stack_force && stack_force_costs) && (this->discount != other.discount)) {
        return 0;
    }

    return max_num;
}

/*!
 * @brief 店舗に並べた品を同一品であるかどうか判定する
 * @param other 比較対象アイテムへの参照
 * @return 同一扱いできるならTRUEを返す
 */
bool ItemEntity::is_similar_for_store(const ItemEntity &other) const
{
    if (this == &other) {
        return false;
    }

    if (this->bi_id != other.bi_id) {
        return false;
    }

    if ((this->pval != other.pval) && !this->is_wand_rod()) {
        return false;
    }

    if (this->to_h != other.to_h) {
        return false;
    }

    if (this->to_d != other.to_d) {
        return false;
    }

    if (this->to_a != other.to_a) {
        return false;
    }

    if (this->ego_idx != other.ego_idx) {
        return false;
    }

    if (this->is_fixed_or_random_artifact() || other.is_fixed_or_random_artifact()) {
        return false;
    }

    if (this->art_flags != other.art_flags) {
        return false;
    }

    if (this->timeout || other.timeout) {
        return false;
    }

    if (this->ac != other.ac) {
        return false;
    }

    if (this->damage_dice != other.damage_dice) {
        return false;
    }

    const auto tval = this->bi_key.tval();
    if (tval == ItemKindType::CHEST) {
        return false;
    }

    if (tval == ItemKindType::STATUE) {
        return false;
    }

    if (tval == ItemKindType::CAPTURE) {
        return false;
    }

    if ((tval == ItemKindType::LITE) && (this->fuel != other.fuel)) {
        return false;
    }

    if (this->discount != other.discount) {
        return false;
    }

    return true;
}

int ItemEntity::get_baseitem_level() const
{
    return this->get_baseitem().level;
}

short ItemEntity::get_baseitem_pval() const
{
    return this->get_baseitem().pval;
}

bool ItemEntity::is_worthless() const
{
    return this->get_baseitem().cost <= 0;
}

int ItemEntity::get_baseitem_cost() const
{
    return this->get_baseitem().cost;
}

MonraceId ItemEntity::get_monrace_id() const
{
    if (!this->has_monrace()) {
        const auto msg = fmt::format("This item is not related to monrace!: {}", this->build_item_info_for_debug());
        THROW_EXCEPTION(std::logic_error, msg);
    }

    return i2enum<MonraceId>(this->pval);
}

int ItemEntity::get_lite_radius() const
{
    const auto flags = this->get_flags();
    auto radius = 0;

    if (flags.has(TR_LITE_1) && flags.has_not(TR_DARK_SOURCE)) {
        radius += 1;
    }
    if (flags.has(TR_LITE_2) && flags.has_not(TR_DARK_SOURCE)) {
        radius += 2;
    }
    if (flags.has(TR_LITE_3) && flags.has_not(TR_DARK_SOURCE)) {
        radius += 3;
    }
    if (flags.has(TR_LITE_M1)) {
        radius -= 1;
    }
    if (flags.has(TR_LITE_M2)) {
        radius -= 2;
    }
    if (flags.has(TR_LITE_M3)) {
        radius -= 3;
    }

    if (this->ego_idx == EgoType::LITE_SHINE) {
        radius++;
    }
    return radius;
}

Pos2D ItemEntity::get_position() const
{
    return { this->iy, this->ix };
}

/*!
 * @brief アイテムに耐性の表示をする必要があるかを判定する
 * @param tval アイテム主分類番号
 * @return 必要があるならTRUE
 */
bool ItemEntity::has_knowledge(ItemKindType tval) const
{
    return this->is_valid() &&
           (this->bi_key.tval() == tval) &&
           this->is_known() &&
           this->is_special();
}

std::string ItemEntity::get_fixed_artifact_name() const
{
    if (this->fa_id == FixedArtifactId::NONE) {
        return "";
    }

    return ArtifactList::get_instance().get_artifact(this->fa_id).build_full_name();
}

std::string ItemEntity::build_timeout_description(const ActivationType &act) const
{
    const auto description = act.build_timeout_description();
    if (description) {
        return *description;
    }

    std::stringstream ss;
    switch (act.index) {
    case RandomArtActType::BR_FIRE:
        ss << _("", "every ") << (this->bi_key == BaseitemKey(ItemKindType::RING, SV_RING_FLAMES) ? 200 : 250) << _(" ターン毎", " turns");
        return ss.str();
    case RandomArtActType::BR_COLD:
        ss << _("", "every ") << (this->bi_key == BaseitemKey(ItemKindType::RING, SV_RING_ICE) ? 200 : 250) << _(" ターン毎", " turns");
        return ss.str();
    case RandomArtActType::TERROR:
        return _("3*(レベル+10) ターン毎", "every 3 * (level+10) turns");
    case RandomArtActType::MURAMASA:
        return _("確率50%で壊れる", "(destroyed 50%)");
    default:
        return "undefined";
    }
}

/*!
 * @brief 発動効果の記述を生成する（サブルーチン/汎用）
 * @return 発動効果
 */
std::string ItemEntity::build_activation_description() const
{
    const auto it = this->find_activation_info();
    if (it == activation_info.end()) {
        return _("未定義", "something undefined");
    }

    const auto activation_description = this->build_activation_description(*it);
    const auto timeout_description = this->build_timeout_description(*it);
    std::stringstream ss;
    ss << activation_description << _(" : ", " ") << timeout_description;
    return ss.str();
}

/*!
 * @brief 鑑定済にする
 */
void ItemEntity::mark_as_known()
{
    this->feeling = FEEL_NONE;
    this->identification_flags.reset(IdentificationFlag::SENSE);
    this->identification_flags.reset(IdentificationFlag::EMPTY);
    this->identification_flags.set(IdentificationFlag::KNOWN);
}

/*!
 * @brief 擬似鑑定で得た感触を付け、簡易鑑定済みにする
 * @param feel 感触
 */
void ItemEntity::sense(item_feel_type feel)
{
    this->feeling = feel;
    this->identification_flags.set(IdentificationFlag::SENSE);
}

/*!
 * @brief 呪いを全て解き、擬似鑑定の感触を消す
 * @details 呪いが解けると感触が実際の品と合わなくなるので、呪いと関係の無い感触 ({特別製} など) も消す。
 * 永遠の呪いが解けない場合の扱いは呼び出し元が行う。
 * 呪いの無くなった品をもう一度擬似鑑定で感じられるよう、簡易鑑定済みの印 (SENSE) も外す。
 */
void ItemEntity::remove_curses()
{
    this->curse_flags.clear();
    this->identification_flags.reset(IdentificationFlag::SENSE);
    this->feeling = FEEL_NONE;
}

/*!
 * @brief 呪いを付け、新しく付いた呪いがあれば擬似鑑定の感触を呪いに合わせる
 * @param curses 付ける呪い
 * @return 新しく付いた呪いがあれば true
 */
bool ItemEntity::add_curses(const EnumClassFlagGroup<CurseTraitType> &curses)
{
    if (this->curse_flags.has_all_of(curses)) {
        return false;
    }

    this->curse_flags.set(curses);
    this->match_feeling_to_curses();
    return true;
}

/*!
 * @brief 呪われた品の擬似鑑定の感触を、呪いに合わせる
 * @details 新しく呪われると {高級品} などの感触は実際の品と合わなくなる。感じていた品 (簡易鑑定済みの印 SENSE の
 * ある品) は、前の感触から求めた呪われた品の感触 ({恐ろしい}・{無価値}・{呪われている}、to_cursed_feeling()) に
 * 感じ直したことにする。感じていない品は、呪いを表す感触のほかは付けずに後の擬似鑑定に任せる。
 */
void ItemEntity::match_feeling_to_curses()
{
    // 鑑定済みの品は呪いが表示されるので、感触を持たせない (鑑定すると感触は消える)
    if (this->has_identification_flag(IdentificationFlag::KNOWN)) {
        return;
    }

    if (this->has_identification_flag(IdentificationFlag::SENSE)) {
        this->feeling = to_cursed_feeling(this->feeling);
        return;
    }

    if (!is_cursed_feeling(this->feeling)) {
        this->feeling = FEEL_NONE;
    }
}

/*!
 * @brief 呪いを感知したときに付ける擬似鑑定の感触を求める
 * @return 付ける感触。呪われていない品・鑑定済みの品・感触を得られない種類の品と、呪いを表す感触で感じ済みの品は tl::nullopt
 * @details 感触は呪いが付いたときと同じく、前の感触から求める (to_cursed_feeling())。
 */
tl::optional<item_feel_type> ItemEntity::find_curse_feeling() const
{
    if (!this->is_cursed() || this->has_identification_flag(IdentificationFlag::KNOWN) || !this->can_be_sensed()) {
        return tl::nullopt;
    }

    if (this->has_identification_flag(IdentificationFlag::SENSE)) {
        if (is_cursed_feeling(this->feeling)) {
            return tl::nullopt;
        }

        return to_cursed_feeling(this->feeling);
    }

    // 感じていない品の感触は、呪いを表すもののほかは確かめていないので使わない (match_feeling_to_curses() と同じ)
    return is_cursed_feeling(this->feeling) ? static_cast<item_feel_type>(this->feeling) : FEEL_CURSED;
}

/*!
 * @brief 試行済にする
 */
void ItemEntity::mark_as_tried() const
{
    this->get_baseitem_record().mark_trial(true);
}

void ItemEntity::set_position(const Pos2D &pos)
{
    this->iy = pos.y;
    this->ix = pos.x;
}

/*!
 * @brief 非INSTA_ART型の固定アーティファクトの生成を確率に応じて試行する.
 * @param dungeon_level ダンジョンの階層
 * @return 生成に成功したか失敗したか
 */
bool ItemEntity::try_become_artifact(int dungeon_level)
{
    if (this->number != 1) {
        return false;
    }

    if (const auto fa_id_opt = ArtifactService::find_generatable_fixed_artifact(this->bi_key, dungeon_level); fa_id_opt) {
        this->fa_id = *fa_id_opt;
        return true;
    }

    return false;
}

/*!
 * @brief まだ無い特性をランダムアーティファクトに付け、続く特性の付加を打ち切るかを決める
 * @param flag 付ける特性
 * @param stop_chance 特性を付けたとき、1/stop_chance の確率で続く特性の付加を打ち切る (1 以上)
 * @return 続く特性の付加を打ち切るなら true。すでに特性があれば、付けずに (乱数も引かずに) false を返す
 */
bool ItemEntity::add_random_artifact_flag(tr_type flag, int stop_chance)
{
    if (this->art_flags.has(flag)) {
        return false;
    }

    this->art_flags.set(flag);
    return one_in_(stop_chance);
}

/*!
 * @brief ランダムアーティファクトにバイアスの外から免疫を付ける。1/CHANCE_STRENGTHENING の確率を通過しなければ、代わりに耐性の付加をやり直す
 * @param flag 付ける免疫 (TR_IM_*)
 * @param bias 免疫を付けたとき、まだバイアスが無ければ付けるバイアス
 */
void ItemEntity::add_random_artifact_immunity(tr_type flag, RandomArtifactBias bias)
{
    if (!one_in_(CHANCE_STRENGTHENING)) {
        random_resistance(this);
        return;
    }

    this->art_flags.set(flag);
    if (!this->has_bias()) {
        this->artifact_bias = bias;
    }
}

/*!
 * @brief ランダムアーティファクトにバイアスの外からオーラを付ける。オーラを持てない装備なら、代わりに耐性の付加をやり直す
 * @param flag 付けるオーラ (TR_SH_*)
 * @param bias まだバイアスが無ければ付けるバイアス (耐性の付加をやり直したときも付ける)
 */
void ItemEntity::add_random_artifact_aura(tr_type flag, RandomArtifactBias bias)
{
    if (this->can_be_aura_protector()) {
        this->art_flags.set(flag);
    } else {
        random_resistance(this);
    }

    if (!this->has_bias()) {
        this->artifact_bias = bias;
    }
}

/*!
 * @brief 両オブジェクトをスロットに重ね合わせる
 * @param other 重ね合わせ元アイテムへの参照
 * @param allow_stack_force 銘と割引を無視して重ねるオプションに従うか (偽ならオプションを無効にしたときと同じに比べる)
 */
void ItemEntity::absorb(ItemEntity &other, bool allow_stack_force)
{
    int max_num = this->is_similar_part(other, allow_stack_force);
    int total = this->number + other.number;
    int diff = (total > max_num) ? total - max_num : 0;

    this->number = (total > max_num) ? max_num : total;
    if (other.is_known()) {
        this->mark_as_known();
    }

    if (this->identification_flags.has(IdentificationFlag::STORE) != other.identification_flags.has(IdentificationFlag::STORE)) {
        this->identification_flags.reset(IdentificationFlag::STORE);
        other.identification_flags.reset(IdentificationFlag::STORE);
    }

    if (other.is_fully_known()) {
        this->identification_flags.set(IdentificationFlag::FULL_KNOWN);
    }

    if (other.is_inscribed()) {
        this->inscription = other.inscription;
    }

    if (other.feeling) {
        this->feeling = other.feeling;
    }

    if (this->discount < other.discount) {
        this->discount = other.discount;
    }

    const auto tval = this->bi_key.tval();
    if (tval == ItemKindType::ROD) {
        this->pval += other.pval * (other.number - diff) / other.number;
        this->timeout += other.timeout * (other.number - diff) / other.number;
    }

    if (tval == ItemKindType::WAND) {
        this->pval += other.pval * (other.number - diff) / other.number;
    }
}

/*!
 * @brief 重ね合わせられるだけ重ね合わせ、残りを重ね合わせ元に残す
 * @param other 重ね合わせ元アイテムへの参照。重ね合わせられなかった数が残る
 * @param allow_stack_force 銘と割引を無視して重ねるオプションに従うか (偽ならオプションを無効にしたときと同じに比べる)
 * @details 重ね合わせられる (is_similar_part() が 0 でない) が、全部は重ね合わせられないときに呼ぶ。
 * 重ね合わせ先の個数は重ね合わせられる最大数より少ないこと (1 つも重ね合わせられないと、残す側の充填数が増える)。
 * 全部を重ね合わせられるときは absorb() を使い、重ね合わせ元のスロットを空ける。
 * ロッドと魔法棒は、充填数 (とロッドの充填までの時間) のうち残した数の割合の分を重ね合わせ元に残す。
 */
void ItemEntity::absorb_partially(ItemEntity &other, bool allow_stack_force)
{
    const auto old_num = other.number;
    const auto remain = this->number + other.number - this->is_similar_part(other, allow_stack_force);
    this->absorb(other, allow_stack_force);
    other.number = remain;
    const auto tval = other.bi_key.tval();
    if (tval == ItemKindType::ROD) {
        other.pval = other.pval * remain / old_num;
        other.timeout = other.timeout * remain / old_num;
    } else if (tval == ItemKindType::WAND) {
        other.pval = other.pval * remain / old_num;
    }
}

void ItemEntity::set_fixed_artifact_generated(bool new_state) const
{
    ArtifactRecords::get_instance().set_generated(this->fa_id, new_state);
}

void ItemEntity::set_identification_flag(IdentificationFlag flag)
{
    this->identification_flags.set(flag);
}

void ItemEntity::reset_identification_flag(IdentificationFlag flag)
{
    this->identification_flags.reset(flag);
}

void ItemEntity::reset_identification_flags(const EnumClassFlagGroup<IdentificationFlag> &flags)
{
    this->identification_flags.reset(flags);
}

bool ItemEntity::has_identification_flag(IdentificationFlag flag) const
{
    return this->identification_flags.has(flag);
}

bool ItemEntity::has_not_identification_flag(IdentificationFlag flag) const
{
    return this->identification_flags.has_not(flag);
}

bool ItemEntity::any_identification_flag() const
{
    return this->identification_flags.any();
}

const EnumClassFlagGroup<IdentificationFlag> &ItemEntity::get_identification_flags() const
{
    return this->identification_flags;
}

void ItemEntity::load_identification_flags(const EnumClassFlagGroup<IdentificationFlag> &flags)
{
    this->identification_flags = flags;
}

/*!
 * @brief エゴ光源のフラグを修正する
 *
 * 寿命のある光源で寿命が0ターンの時、光源エゴアイテムに起因するフラグは
 * 灼熱エゴの火炎耐性を除き付与されないようにする。
 *
 * @param flags フラグ情報を受け取る配列
 */
void ItemEntity::modify_ego_lite_flags(TrFlags &flags) const
{
    if (!this->bi_key.is(ItemKindType::LITE)) {
        return;
    }

    if (!this->is_lite_requiring_fuel() || this->fuel != 0) {
        return;
    }

    switch (this->ego_idx) {
    case EgoType::LITE_AURA_FIRE:
        flags.reset(TR_SH_FIRE);
        return;
    case EgoType::LITE_INFRA:
        flags.reset(TR_INFRA);
        return;
    case EgoType::LITE_EYE:
        flags.reset({ TR_RES_BLIND, TR_SEE_INVIS });
        return;
    default:
        return;
    }
}

/*!
 * @brief 発動効果IDを取得する
 * @details いくつかのケースで定義されている発動効果から、
 * 鍛冶師による付与＞固定アーティファクト＞エゴ＞ランダムアーティファクト＞ベースアイテムの優先順位で走査する
 * @return 発動効果ID
 */
RandomArtActType ItemEntity::get_activation_index() const
{
    if (auto act_idx = Smith::object_activation(this); act_idx) {
        return *act_idx;
    }

    if (this->is_fixed_artifact()) {
        const auto &artifact = this->get_fixed_artifact();
        if (artifact.flags.has(TR_ACTIVATE)) {
            return artifact.act_idx;
        }
    }

    if (this->is_ego()) {
        const auto &ego = this->get_ego();
        if (ego.flags.has(TR_ACTIVATE)) {
            return ego.act_idx;
        }
    }

    if (!this->is_random_artifact()) {
        const auto &baseitem = this->get_baseitem();
        if (baseitem.flags.has(TR_ACTIVATE)) {
            return baseitem.act_idx;
        }
    }

    return this->activation_id;
}

std::string ItemEntity::build_activation_description(const ActivationType &act) const
{
    switch (act.index) {
    case RandomArtActType::NONE:
        return act.desc;
    case RandomArtActType::BR_FIRE:
        if (this->bi_key == BaseitemKey(ItemKindType::RING, SV_RING_FLAMES)) {
            return _("火炎のブレス (200) と火への耐性", "breathe fire (200) and resist fire");
        }

        return act.desc;
    case RandomArtActType::BR_COLD:
        if (this->bi_key == BaseitemKey(ItemKindType::RING, SV_RING_ICE)) {
            return _("冷気のブレス (200) と冷気への耐性", "breathe cold (200) and resist cold");
        }

        return act.desc;
    case RandomArtActType::BR_DRAGON:
        return this->build_activation_description_dragon_breath();
    case RandomArtActType::AGGRAVATE:
        if (this->is_specific_artifact(FixedArtifactId::HYOUSIGI)) {
            return _("拍子木を打ちならす", "beat wooden clappers");
        }

        return act.desc;
    case RandomArtActType::ACID_BALL_AND_RESISTANCE:
        return _("アシッド・ボール (100) と酸への耐性", "ball of acid (100) and resist acid");
    case RandomArtActType::FIRE_BALL_AND_RESISTANCE:
        return _("ファイア・ボール (100) と火への耐性", "ball of fire (100) and resist fire");
    case RandomArtActType::COLD_BALL_AND_RESISTANCE:
        return _("アイス・ボール (100) と冷気への耐性", "ball of cold (100) and resist cold");
    case RandomArtActType::ELEC_BALL_AND_RESISTANCE:
        return _("サンダー・ボール (100) と電撃への耐性", "ball of elec (100) and resist elec");
    case RandomArtActType::POIS_BALL_AND_RESISTANCE:
        return _("ポイズン・ボール (100) と毒への耐性", "ball of poison (100) and resist poison");
    case RandomArtActType::RESIST_ACID:
        return _("一時的な酸への耐性", "temporary resist acid");
    case RandomArtActType::RESIST_FIRE:
        return _("一時的な火への耐性", "temporary resist fire");
    case RandomArtActType::RESIST_COLD:
        return _("一時的な冷気への耐性", "temporary resist cold");
    case RandomArtActType::RESIST_ELEC:
        return _("一時的な電撃への耐性", "temporary resist elec");
    case RandomArtActType::RESIST_POIS:
        return _("一時的な毒への耐性", "temporary resist poison");
    default:
        return act.desc;
    }
}

/*!
 * @brief 発動効果の記述を返す (ドラゴンブレス)
 * @return 発動効果
 */
std::string ItemEntity::build_activation_description_dragon_breath() const
{
    const auto flags = this->get_flags();
    return DragonBreaths::build_description(flags);
}

/*
 * @brief アイテムの色を取得する
 * @details 未鑑定名のあるアイテム (薬等)は、未鑑定名の割り当てられた色を返す
 * 未鑑定名のないアイテム (魔法書等)はベースアイテム定義そのままを返す
 * その中でモンスターの死体以外は、ベースアイテムの色を返す
 * モンスターの死体は、元モンスターの色を返す
 * 異常アイテム (「何か」)の場合、ベースアイテム定義に基づき黒を返す
 */
uint8_t ItemEntity::get_color() const
{
    const auto &basitem_configs = BaseitemConfigs::get_instance();
    const auto flavor = this->get_baseitem_record().get_appearance_id();
    if (flavor != 0) {
        return basitem_configs.get_color(flavor);
    }

    const auto &symbol_config = basitem_configs.get_config(this->bi_id);
    auto has_attr = this->is_valid();
    has_attr &= this->is_corpse();
    const auto color = symbol_config.get_color();
    has_attr &= color == TERM_DARK;
    if (!has_attr) {
        return color;
    }

    return MonraceConfigs::get_instance().get_symbol(this->get_monrace().idx).color;
}

/*
 * @brief アイテムシンボルを取得する
 * @details 未鑑定名のないアイテム (魔法書等)はベースアイテム定義そのまま
 * 未鑑定名のあるアイテム (薬等)は、未鑑定名の割り当てられたシンボル
 * 以上について、設定で変更しているシンボルならばそれを、していないならば定義シンボルを返す
 */
char ItemEntity::get_character() const
{
    const auto flavor = this->get_baseitem_record().get_appearance_id();
    const auto &configs = BaseitemConfigs::get_instance();
    return flavor > 0 ? configs.get_character(flavor) : configs.get_character(this->bi_id);
}

/*!
 * @brief 特殊なアイテムかどうかを調べる
 * @return 特殊なアイテムならTRUE
 */
bool ItemEntity::is_special() const
{
    auto is_special = this->bi_key.is_special();
    is_special |= this->is_fixed_or_random_artifact();
    return (this->is_wearable() && this->is_ego()) || is_special;
}

std::string ItemEntity::build_item_info_for_debug() const
{
    // とりあえず例外送出の原因となる可能性のあるフィールドのみ出力
    return fmt::format("tval = {}, sval = {}, pval = {}", enum2i(this->bi_key.tval()), this->bi_key.sval().value_or(-1), this->pval);
}
