/*!
 * @file snatcher-body-change.cpp
 * @date 2026/12/20
 * @brief 憑依術師の「ボディ・チェンジ」(憑依) の判定と手順の実装
 */

#include "mind/snatcher-body-change.h"
#include "core/asking-player.h"
#include "core/stuff-handler.h"
#include "dungeon/quest-completion-checker.h"
#include "effect/effect-characteristics.h"
#include "floor/floor-object.h"
#include "floor/geometry.h"
#include "inventory/inventory-object.h"
#include "inventory/inventory-slot-types.h"
#include "io/write-diary.h"
#include "mind/snatcher.h"
#include "monster-floor/monster-object.h"
#include "monster-floor/monster-remover.h"
#include "monster-race/race-behavior-flags.h"
#include "monster-race/race-kind-flags.h"
#include "monster-race/race-misc-flags.h"
#include "monster/monster-damage.h"
#include "monster/monster-describer.h"
#include "monster/monster-description-types.h"
#include "monster/monster-flag-types.h"
#include "monster/monster-status-setter.h"
#include "monster/monster-timed-effects.h"
#include "player-base/player-class.h"
#include "player-info/snatcher-data.h"
#include "player/player-damage.h"
#include "player/player-move.h"
#include "player/player-status.h"
#include "racial/racial-android.h"
#include "system/angband-system.h"
#include "system/deferred-update-requests.h"
#include "system/dungeon/dungeon-definition.h"
#include "system/floor/floor-info.h"
#include "system/gamevalue.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-service.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "target/projection-path-calculator.h"
#include "term/screen-processor.h"
#include "util/bit-flags-calculator.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <fmt/format.h>
#include <string>
#include <string_view>

namespace {
/*! 憑依できない種族のシンボル文字 (j: 無機物, l: 水棲, s: 骸骨, z: ゾンビ, G: 幽霊, W: レイス) */
constexpr std::string_view UNSNATCHABLE_SYMBOLS = "jlszGW";
}

SnatcherBodyChange::SnatcherBodyChange(PlayerType *player_ptr, MONSTER_IDX m_idx)
    : player_ptr(player_ptr)
    , m_idx(m_idx)
    , floor(*player_ptr->current_floor_ptr)
    , monster(player_ptr->current_floor_ptr->m_list[m_idx])
    , monrace(monster.get_monrace())
    , is_visible(is_seen(player_ptr, monster))
    , m_name(monster_desc(player_ptr, monster, 0))
{
}

/*!
 * @brief 憑依の「自分の力」を計算する
 * @param player_level プレイヤーのレベル
 * @param is_fearful 対象が恐怖しているか
 * @param is_confused 対象が混乱しているか
 * @return レベル×2。恐怖・混乱している相手には、それぞれ+レベル
 */
int SnatcherBodyChange::calc_power(int player_level, bool is_fearful, bool is_confused)
{
    auto power = player_level * 2;
    if (is_fearful) {
        power += player_level;
    }

    if (is_confused) {
        power += player_level;
    }

    return power;
}

/*!
 * @brief 憑依に対する対象の「抵抗」を計算する
 * @param monster_level 対象のモンスターのレベル
 * @param monster_hp 対象の現在HP
 * @param monster_max_hp 対象の最大HP
 * @param is_strong_target ユニークまたはクエストの対象か (抵抗が4倍になる)
 * @return (レベル+1)×5×現在HP ÷ (2×最大HP)。最大HPが0以下なら0
 */
int SnatcherBodyChange::calc_resistance(int monster_level, int monster_hp, int monster_max_hp, bool is_strong_target)
{
    if (monster_max_hp <= 0) {
        return 0;
    }

    const auto resistance = ((monster_level + 1) * 5 * monster_hp) / (2 * monster_max_hp);
    return is_strong_target ? resistance * 4 : resistance;
}

/*!
 * @brief 憑依が成功するかを判定する (乱数は引数で受け取る)
 * @param power 自分の力 (calc_power())
 * @param resistance 対象の抵抗 (calc_resistance())
 * @param roll 1以上power以下の乱数の値。呼び出し側が1回だけ引く
 * @return 乱数の値が抵抗以上なら true
 */
bool SnatcherBodyChange::is_successful(int power, int resistance, int roll)
{
    return (roll >= 1) && (roll <= power) && (roll >= resistance);
}

/*!
 * @brief ボディ・チェンジの消費を精算する (固定。MPがあれば全てのMP、なければHPの1/3)
 * @details 憑依で身体が変わると、MPが再計算されて消えてしまうため、必ず憑依の前に精算する。
 * 共通のレイシャルパワーの消費 (登録コストの半分〜全部をランダムに消費) は、このパワーでは使わない。
 */
void SnatcherBodyChange::pay_cost(PlayerType *player_ptr)
{
    if (player_ptr->csp > 0) {
        player_ptr->csp = 0;
        player_ptr->csp_frac = 0;
        DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::MP);
        return;
    }

    const auto hp_cost = player_ptr->chp / 3;
    if (hp_cost > 0) {
        take_hit(player_ptr, DAMAGE_USELIFE, hp_cost, _("過度の集中", "concentrating too hard"));
    }
}

/*!
 * @brief 指定した方向 (または目標) の先にある、最初のモンスターに憑依を試みる
 * @param dir 方向または目標
 * @return 憑依に成功したら true
 * @details ボルトと同じ弾道を ProjectionPath で求め、経路上で最初に当たるモンスターを対象にする。
 * 属性 (AttributeType) は使わないので、効果の表には影響しない。
 */
bool SnatcherBodyChange::execute_toward(PlayerType *player_ptr, const Direction &dir)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto pos_src = player_ptr->get_position();
    const auto pos_dst = dir.get_target_position(pos_src);
    const auto range = AngbandSystem::get_instance().get_max_range();
    const ProjectionPath path(floor, range, pos_src, pos_src, pos_dst, PROJECT_STOP | PROJECT_THRU);
    if (path.path_num() == 0) {
        msg_print(_("憑依できる相手に当たらなかった。", "Your spirit hit nothing."));
        return false;
    }

    // PROJECT_STOP で、経路は最初のモンスター (または壁) で止まる
    const auto m_idx = floor.get_grid(path.back()).m_idx;
    if (m_idx <= 0) {
        msg_print(_("憑依できる相手に当たらなかった。", "Your spirit hit nothing."));
        return false;
    }

    return SnatcherBodyChange(player_ptr, m_idx).execute();
}

/*!
 * @brief 対象への憑依を試みる
 * @return 憑依に成功したら true
 */
bool SnatcherBodyChange::execute()
{
    if (this->is_rejected_target() || this->is_unaffected_target()) {
        return false;
    }

    if (this->is_too_healthy()) {
        anger_monster(this->player_ptr, this->monster);
        return false;
    }

    if (this->cannot_secure_equipment_destination()) {
        return false;
    }

    if (!this->confirms_immobile_target() || this->resists()) {
        return false;
    }

    this->dismount_if_riding();
    this->take_over_body();
    return true;
}

/*!
 * @brief 通常の死亡処理 (報酬・勝敗・身体の種族の確定) を通らないため、憑依できない相手かを調べ、メッセージを表示する
 * @return 憑依できない相手なら true
 */
bool SnatcherBodyChange::is_rejected_target() const
{
    if (this->monster.is_pet()) {
        msg_print(_("{}はあなたのペットなので、憑依できない。", "You cannot snatch the body of your pet, {}."), this->m_name);
        return true;
    }

    const auto &dungeon = this->floor.get_dungeon_definition();
    const auto is_final_guardian = this->monrace.misc_flags.has(MonsterMiscType::GUARDIAN) && (dungeon.final_guardian == this->monster.r_idx);
    const auto is_in_arena = this->floor.inside_arena || AngbandSystem::get_instance().is_phase_out();
    if (!is_final_guardian && !is_in_arena && !this->monster.is_riding() && this->monster.mflag2.has_not(MonsterConstantFlagType::CHAMELEON)) {
        return false;
    }

    if (this->is_visible) {
        msg_print(_("{}には憑依できない。", "You cannot snatch the body of {}."), this->m_name);
    } else {
        this->show_unaffected_message();
    }

    return true;
}

/*!
 * @brief 憑依に抵抗する (そもそも効かない) 相手かを調べ、メッセージを表示する
 * @return 効かない相手なら true
 */
bool SnatcherBodyChange::is_unaffected_target() const
{
    const auto &kind = this->monrace.kind_flags;
    const auto &misc = this->monrace.misc_flags;
    auto unaffected = kind.has(MonsterKindType::UNIQUE) && misc.has(MonsterMiscType::QUESTOR);
    unaffected |= misc.has(MonsterMiscType::EMPTY_MIND);
    unaffected |= misc.has(MonsterMiscType::WEIRD_MIND);
    unaffected |= kind.has(MonsterKindType::QUANTUM);
    unaffected |= kind.has(MonsterKindType::NONLIVING) && kind.has_not(MonsterKindType::DEMON);
    unaffected |= UNSNATCHABLE_SYMBOLS.find(this->monrace.symbol_definition.character) != std::string_view::npos;
    if (!unaffected) {
        return false;
    }

    if (this->is_visible) {
        msg_print(_("{}には効果がなかった。", "{} is unaffected."), this->m_name);
    } else {
        this->show_unaffected_message();
    }

    return true;
}

/*!
 * @brief 対象のHPが最大値の1/5を超えている (弱らせていない) かを調べ、メッセージを表示する
 */
bool SnatcherBodyChange::is_too_healthy() const
{
    if (this->monster.hp <= this->monster.maxhp / 5) {
        return false;
    }

    if (this->is_visible) {
        msg_print(_("もっと弱らせないと。", "You need to weaken {} more."), this->m_name);
    } else {
        this->show_unaffected_message();
    }

    return true;
}

/*!
 * @brief 新しい身体で装備できない装備品の退避先を確保できない恐れがあるかを調べ、あればメッセージを表示する
 * @return 退避先を確保できない恐れがあり、憑依を中止すべきなら true
 * @details 憑依では持ち物を全て足元に落とすが、床に置けない持ち物は失わないよう持ったままにする。
 * 新しい身体で装備できない部位の装備品は、装備したままだと能力の計算に加算されてしまうため、持ち物へ退避する。
 * 床へ確実に置けるなら退避は不要。そうでなければ、退避先 (持ち物の空き) が必要になる。
 * 退避先を確保できない恐れがあるときは、対象の削除や身体変更より前に、憑依を中止する。
 */
bool SnatcherBodyChange::cannot_secure_equipment_destination() const
{
    const SnatcherBody new_body(this->monrace);
    auto num_items = 0;
    auto num_unwieldable = 0;
    for (auto i = 0; i < INVEN_TOTAL; i++) {
        if (!this->player_ptr->inventory[i]->is_valid()) {
            continue;
        }

        num_items++;
        if ((i >= INVEN_MAIN_HAND) && !new_body.can_wield(i)) {
            num_unwieldable++;
        }
    }

    if (num_unwieldable == 0) {
        return false;
    }

    // 足元に全ての持ち物 (と相手が持っていたアイテム) を、重ねる数や床のアイテム数の上限に関わらず置けるなら、退避は不要
    constexpr auto max_stack = 99;
    const auto pos = this->player_ptr->get_position();
    const auto num_dropped = num_items + static_cast<int>(this->monster.hold_o_idx_list.size());
    const auto is_floor_certain = this->floor.can_drop_item_at(pos) && (static_cast<int>(this->floor.get_grid(pos).o_idx_list.size()) + num_dropped <= max_stack) && (static_cast<int>(this->floor.o_list.size()) + num_dropped <= MAX_FLOOR_ITEMS);
    if (is_floor_certain) {
        return false;
    }

    if (this->player_ptr->inven_cnt + num_unwieldable <= INVEN_PACK) {
        return false;
    }

    msg_print(_("新しい身体で装備できない装備品を、持ち物へ退避できないので、憑依できない。", "You cannot snatch the body: no room in your pack for the equipment that the new body cannot wield."));
    return true;
}

/*!
 * @brief 動けない身体への憑依を、プレイヤーに確認する
 * @return 憑依してよいなら true (動ける身体なら確認せずに true)
 */
bool SnatcherBodyChange::confirms_immobile_target() const
{
    if (this->monrace.behavior_flags.has_not(MonsterBehaviorType::NEVER_MOVE)) {
        return true;
    }

    if (input_check(_("このモンスターは歩けそうにない。本当に憑依しますか？", "This monster is unable to walk, maybe. Do you snatch?"))) {
        return true;
    }

    msg_print(_("身体の交換をあきらめた。", "Gives up to snatch each body."));
    return false;
}

/*!
 * @brief ユニークモンスターか、クエストの討伐対象かを返す
 * @details 憑依に対する抵抗が強くなる相手かを判定する
 */
bool SnatcherBodyChange::is_strong_target() const
{
    return this->monrace.kind_flags.has(MonsterKindType::UNIQUE) || this->monrace.misc_flags.has(MonsterMiscType::QUESTOR);
}

/*!
 * @brief 憑依の判定を行い、失敗なら対象を怒らせてメッセージを表示する
 * @return 対象に抵抗されて失敗したら true
 */
bool SnatcherBodyChange::resists() const
{
    // 怯え・混乱しているモンスターには憑依しやすい。ユニークとクエストの対象は強く抵抗する
    const auto power = calc_power(this->player_ptr->lev, this->monster.has_timed_effect(MonsterTimedEffect::FEAR), this->monster.has_timed_effect(MonsterTimedEffect::CONFUSION));
    const auto resistance = calc_resistance(this->monrace.level, this->monster.hp, this->monster.maxhp, this->is_strong_target());
    const auto roll = randint1(power);
    if (AngbandWorld::get_instance().wizard) {
        msg_print(_("チェンジパワー {}:{} (出目 {})", "Power for changing {}:{} (roll {})"), power, resistance, roll);
    }

    if (is_successful(power, resistance, roll)) {
        return false;
    }

    if (this->is_visible) {
        msg_print(_("{}の精神があなたの支配を跳ね返した。", "{} resists your control."), this->m_name);
    } else {
        this->show_unaffected_message();
    }

    anger_monster(this->player_ptr, this->monster);
    return true;
}

/*!
 * @brief 憑依が効かなかったことを表示する
 */
void SnatcherBodyChange::show_unaffected_message() const
{
    msg_print(_("何者かには効果がなかった。", "It is unaffected."));
}

/*!
 * @brief 騎乗中なら、座標を変える前に降りる (騎乗したまま位置だけが変わらないようにする)
 */
void SnatcherBodyChange::dismount_if_riding() const
{
    if (this->player_ptr->riding <= 0) {
        return;
    }

    const auto &mount = this->floor.m_list[this->player_ptr->riding];
    msg_print(_("{}から降りた。", "You dismount from {}. "), monster_desc(this->player_ptr, mount, 0));
    this->player_ptr->dismount();
    auto &dur = DeferredUpdateRequests::get_instance();
    dur.set_flag(StatusRecalculatingFlag::MONSTER_STATUSES);
    dur.request_riding_change_updates();
}

/*!
 * @brief 対象の身体を乗っ取る。処理の順序は固定する
 */
void SnatcherBodyChange::take_over_body() const
{
    const auto old_pos = this->player_ptr->get_position();
    const auto new_pos = this->monster.get_position();
    const auto monrace_id = this->monster.get_monrace_id();

    // 1. 相手が持っていたアイテムをその場に落とす (盗まれた品が消えるのを防ぐ)
    monster_drop_carried_objects(this->player_ptr, this->monster);

    // 2. 撃破の記録を付ける (ユニーク・ナズグル・撃破数・日記)。経験値とドロップは与えない
    process_defeat_special_flags(this->player_ptr, this->m_idx);
    increase_defeat_counts(this->player_ptr, this->m_idx);
    write_unique_defeat_diary(this->player_ptr, this->monster);

    // 3. クエストの達成を判定する (相手を消す前に行う)
    QuestCompletionChecker(this->player_ptr, this->monster).complete();

    // 4. 相手を消す
    delete_monster_idx(this->player_ptr, this->m_idx);

    // 5. 身体を書き換え、元の身体の持ち物を整理する (全て、元の位置に落とす)
    Snatcher(this->player_ptr).get_data()->change_monrace(monrace_id);
    this->drop_all_items(old_pos);
    msg_print(_("新たな身体を手に入れた！", "Gained new body!!"));
    msg_erase();

    // 6. 移動先の罠を処理する前に、新しい身体の能力を確定させる (浮遊の有無などを罠の判定が読むため)
    //    アンドロイドは装備を失ったので、装備由来の経験値を先に再計算する。
    //    calc_android_exp() は内部で check_experience() を呼ぶが、アンドロイド以外にも身体の上限を適用するため両方を呼ぶ
    this->request_updates();
    calc_android_exp(this->player_ptr);
    check_experience(this->player_ptr);
    handle_stuff(this->player_ptr);

    // 7. 相手のいたマスへ移る。降りた元の乗馬は元のマスに残すので、モンスターは入れ替えない
    move_player_effect(this->player_ptr, new_pos.y, new_pos.x, MPE_DONT_PICKUP | MPE_FORGET_FLOW | MPE_DONT_SWAP_MON);

    // 8. その種族の思い出を全部開き、日記に書く
    (void)MonraceService::probe_lore(monrace_id);
    constexpr auto diary_fmt = _("{}の身体を乗っ取った。", "Snatched {}'s body.");
    exe_write_diary(this->floor, DiaryKind::DESCRIPTION, 0, fmt::format(diary_fmt, this->monrace.name.string()));

    // 9. 移動で要求された再描画などを処理する
    handle_stuff(this->player_ptr);
    msg_print(_("元の身体は朽ち果ててしまった．．．", " Previous body rotted away..."));
}

/*!
 * @brief 憑依の際に、元の身体の持ち物をすべて足元に落とす
 * @param pos 元の身体の位置
 * @details 床に配置できなかった持ち物は、失われないよう持ったままにする (その旨を表示する)。
 * ただし、新しい身体で装備できない部位の装備品は、装備したままだと能力の計算に加算されてしまうため、持ち物へ退避する。
 * 退避で持ち物の並びが変わるので、持ち物 (退避先) の処理を先に終え、その後に装備品を処理する。
 * 配置できた持ち物だけを持ち物欄から削除する。
 */
void SnatcherBodyChange::drop_all_items(const Pos2D &pos) const
{
    // 配置できなかった (床に空きがない、オブジェクト番号が尽きた) 所持品は、失わないよう持ったままにする。
    // 重ね合わせに成功した場合も配置成功なので、戻り値が0かどうかではなく、配置の成否で判定する
    const auto try_drop_and_remove = [&](int i) {
        const auto &item = *this->player_ptr->inventory[i];
        const auto number = item.number;
        auto drop_item = item.clone();
        if (!try_drop_near(this->player_ptr, drop_item, pos)) {
            return false;
        }

        const auto slot = static_cast<INVENTORY_IDX>(i);
        inven_item_increase(this->player_ptr, slot, -number);
        inven_item_optimize(this->player_ptr, slot);
        return true;
    };

    auto has_remaining = false;
    for (int i = INVEN_PACK; i >= 0; i--) {
        if (this->player_ptr->inventory[i]->is_valid() && !try_drop_and_remove(i)) {
            has_remaining = true;
        }
    }

    const Snatcher snatcher(this->player_ptr);
    auto has_evacuated = false;
    auto has_stuck = false;
    for (int i = INVEN_TOTAL - 1; i >= INVEN_MAIN_HAND; i--) {
        if (!this->player_ptr->inventory[i]->is_valid() || try_drop_and_remove(i)) {
            continue;
        }

        if (!snatcher.is_unwieldable_slot(i)) {
            has_remaining = true;
            continue;
        }

        // 新しい身体で装備できない部位の装備品は、持ち物へ退避する
        auto evacuated_item = this->player_ptr->inventory[i]->clone();
        const auto number = evacuated_item.number;
        if (store_item_to_inventory(this->player_ptr, &evacuated_item) < 0) {
            has_stuck = true;
            continue;
        }

        const auto slot = static_cast<INVENTORY_IDX>(i);
        inven_item_increase(this->player_ptr, slot, -number);
        inven_item_optimize(this->player_ptr, slot);
        has_evacuated = true;
    }

    if (has_remaining) {
        msg_print(_("周囲に落とせなかった持ち物は、そのまま持っている。", "You keep the items that could not be dropped nearby."));
    }

    if (has_evacuated) {
        msg_print(_("周囲に落とせなかった装備品を、持ち物へ移した。", "You move the equipment that could not be dropped nearby into your pack."));
    }

    if (has_stuck) {
        msg_print(_("装備できない装備品を、持ち物へ移せなかった。", "You could not move some equipment that you cannot wield into your pack."));
    }

    DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::EQUIPPY);
}

/*!
 * @brief 能力・HP・MP・視界・地図の再計算と再描画を要求する
 */
void SnatcherBodyChange::request_updates() const
{
    auto &dur = DeferredUpdateRequests::get_instance();
    dur.set_flags({ StatusRecalculatingFlag::BONUS, StatusRecalculatingFlag::HP, StatusRecalculatingFlag::MP, StatusRecalculatingFlag::SPELLS });
    dur.set_flags({ StatusRecalculatingFlag::VIEW, StatusRecalculatingFlag::LITE, StatusRecalculatingFlag::FLOW, StatusRecalculatingFlag::MONSTER_LITE, StatusRecalculatingFlag::DISTANCE });
    dur.set_flags({ MainWindowRedrawingFlag::MAP, MainWindowRedrawingFlag::TITLE, MainWindowRedrawingFlag::MP });
}
