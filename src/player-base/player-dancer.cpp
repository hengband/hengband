/*!
 * @file player-dancer.cpp
 * @brief 踊り子の拍・舞台の広さ・観客の処理
 * @details 拍は動き続けると溜まり、足を止めると減る。拍の上限は、視界に観客がいる間は周囲の通れる床の数 (舞台の広さ) で決まる。
 */

#include "player-base/player-dancer.h"
#include "cmd-action/cmd-attack.h"
#include "core/stuff-handler.h"
#include "dungeon/dungeon-flag-types.h"
#include "inventory/inventory-slot-types.h"
#include "player-base/player-class.h"
#include "player-info/dancer-beat-calculator.h"
#include "player-info/dancer-data-type.h"
#include "player-info/equipment-info.h"
#include "system/deferred-update-requests.h"
#include "system/dungeon/dungeon-definition.h"
#include "system/enums/terrain/terrain-characteristics.h"
#include "system/floor/floor-info.h"
#include "system/gamevalue.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "target/projection-path-calculator.h"
#include "term/z-rand.h"
#include "timed-effect/timed-effects.h"
#include "view/display-messages.h"
#include <algorithm>

namespace {

/*!
 * @brief 拍・観客・舞が変わったときに、能力の再計算と状態の欄の描き直しを要求する
 * @details 技の一覧のサブウィンドウは、拍が足りない技を色で示すので描き直す
 */
void request_status_update()
{
    auto &dur = DeferredUpdateRequests::get_instance();
    dur.set_flag(StatusRecalculatingFlag::BONUS);
    dur.set_flag(MainWindowRedrawingFlag::ACTION);
    dur.set_flag(SubWindowRedrawingFlag::SPELL);
}

}

/*!
 * @brief 踊り子の拍などを扱うオブジェクトを作る
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 踊り子でなければ職業固有データは空で、各メソッドは何もしないか既定の値を返す
 */
PlayerDancer::PlayerDancer(PlayerType *player_ptr)
    : player_ptr(player_ptr)
    , data(PlayerClass(player_ptr).get_specific_data<dancer_data_type>())
{
}

/*!
 * @brief 踊り子かを返す
 * @return 踊り子なら true
 */
bool PlayerDancer::is_dancer() const
{
    return static_cast<bool>(this->data);
}

/*!
 * @brief 今の拍を返す
 * @return 拍 (踊り子でなければ 0)
 */
int PlayerDancer::get_beat() const
{
    return this->data ? this->data->beat : 0;
}

/*!
 * @brief 今の観客の数を返す
 * @return 観客の数 (踊り子でなければ 0)
 */
int PlayerDancer::get_audience() const
{
    return this->data ? this->data->audience : 0;
}

/*!
 * @brief 拍と観客による AC の上昇量を求める
 * @return AC の上昇量 (踊り子でなければ 0)
 */
int PlayerDancer::calc_ac_bonus() const
{
    if (!this->data) {
        return 0;
    }

    return DancerBeat::calc_ac_bonus(this->data->beat, this->data->audience, this->player_ptr->lev);
}

/*!
 * @brief 移動したときに拍を溜める
 * @param pos_from 移動する前の位置
 * @param pos_to 移動した後の位置
 */
void PlayerDancer::on_move(const Pos2D &pos_from, const Pos2D &pos_to)
{
    if (!this->data || (pos_from == pos_to)) {
        return;
    }

    const auto move = pos_to - pos_from;
    this->set_beat(this->data->beat + DancerBeat::calc_move_gain(this->data->last_move, move));
    this->data->last_move = move;
    this->data->prev_pos = pos_from;
    this->data->moved_this_turn = true;
}

/*!
 * @brief 行動力を使った行動の後の処理を行う
 * @details 移動しなかった行動の後は拍が減り、直前の移動の向きと残像も消える。最後に舞台の広さによる上限をかける
 */
void PlayerDancer::finish_action()
{
    if (!this->data) {
        return;
    }

    if (!this->data->moved_this_turn) {
        this->set_beat(this->data->beat - DancerBeat::STILL_PENALTY);
        this->data->last_move = { 0, 0 };
    }

    this->data->moved_this_turn = false;
    // 移動した先の視界と見えているモンスターで観客を数える。階を移るときは古い階を更新しない
    if (!this->player_ptr->leaving) {
        handle_stuff(this->player_ptr);
    }

    this->update_stage();
}

/*!
 * @brief 拍を 0 に戻す (休憩・階の移動・アイテムの使用・麻痺・朦朧)
 */
void PlayerDancer::reset_beat()
{
    if (!this->data) {
        return;
    }

    this->set_beat(0);
    this->data->last_move = { 0, 0 };
}

/*!
 * @brief 拍を溜める
 * @param amount 溜める量
 */
void PlayerDancer::gain_beat(int amount)
{
    if (!this->data) {
        return;
    }

    this->set_beat(this->data->beat + amount);
}

/*!
 * @brief 被弾したときに、大きな被弾なら拍を減らす
 * @param damage 受けたダメージ
 */
void PlayerDancer::on_damaged(int damage)
{
    if (!this->data || this->data->is_evading) {
        return;
    }

    if (damage * DancerBeat::HEAVY_HIT_DIVISOR > this->player_ptr->mhp) {
        this->set_beat(this->data->beat - DancerBeat::HEAVY_HIT_PENALTY);
    }
}

/*!
 * @brief 観客の数を数え直し、舞台の広さによる拍の上限をかける
 * @details 観客がいないときは舞台の広さを問わない (重い鎧による上限だけをかける)
 */
void PlayerDancer::update_stage()
{
    if (!this->data) {
        return;
    }

    const auto audience = this->count_audience();
    const auto has_heavy_armor = this->has_heavy_armor();
    const auto floor_count = audience > 0 ? this->count_stage_floor() : (DancerBeat::MAX_BEAT * 2);
    const auto cap = DancerBeat::calc_stage_cap(floor_count, has_heavy_armor);
    if (audience != this->data->audience) {
        this->data->audience = audience;
        request_status_update();
    }

    if (this->data->beat > cap) {
        this->set_beat(cap);
    }
}

/*!
 * @brief スポットライトによる光源の半径の上乗せを求める
 * @return 光源の半径の上乗せ (踊り子でなければ 0)
 */
int PlayerDancer::calc_light_bonus() const
{
    return this->data ? DancerBeat::calc_light_bonus(this->data->beat) : 0;
}

/*!
 * @brief 軽い足取り (歩く行動力が少なくなる) が効いているかを返す
 * @return 効いているなら true
 */
bool PlayerDancer::has_light_step() const
{
    return this->data && (this->data->beat >= DancerBeat::LIGHT_STEP_BEAT);
}

/*!
 * @brief 軽業で罠を跳び越えられるかを判定する
 * @return 跳び越えたなら true
 */
bool PlayerDancer::try_leap_over_trap()
{
    if (!this->data || (this->data->beat == 0)) {
        return false;
    }

    return randint0(100) < (this->data->beat * DancerBeat::TRAP_LEAP_PERCENT_PER_BEAT);
}

/*!
 * @brief 範囲攻撃を見切り、拍を 1 使ってダメージを軽減する
 * @param damage 軽減する前のダメージ
 * @return 軽減した後のダメージ
 * @details 軽減した被弾では大きな被弾による拍の減少を起こさない。被弾を処理し終えたら、見切りを始める前の is_evading() の値で finish_evasion() を呼ぶこと
 */
int PlayerDancer::evade_area_attack(int damage)
{
    if (!this->data || (this->data->beat == 0) || (damage <= 0)) {
        return damage;
    }

    const auto evaded_damage = DancerBeat::calc_evaded_damage(this->data->beat, damage);
    msg_print(_("攻撃を見切った！", "You see through the attack!"));
    this->set_beat(this->data->beat - 1);
    this->data->is_evading = true;
    return evaded_damage;
}

/*!
 * @brief 範囲攻撃を見切っている最中かを返す
 * @return 見切っている最中なら true
 */
bool PlayerDancer::is_evading() const
{
    return this->data && this->data->is_evading;
}

/*!
 * @brief 範囲攻撃の見切りを終える
 * @param was_evading 見切りを始める前の状態 (入れ子の被弾で外側の見切りを保つために戻す)
 */
void PlayerDancer::finish_evasion(bool was_evading)
{
    if (this->data) {
        this->data->is_evading = was_evading;
    }
}

/*!
 * @brief 恐怖・NO_MELEE のダンジョン・両手のふさがりなどで、近接攻撃ができないかを返す
 * @return できないなら true
 * @details 足さばきや舞の攻撃が断られたのに、移動や拍だけ得られないようにするために使う
 */
bool PlayerDancer::is_melee_blocked() const
{
    const auto &floor = *this->player_ptr->current_floor_ptr;
    return this->player_ptr->effects()->fear().is_active() || floor.get_dungeon_definition().flags.has(DungeonFeatureType::NO_MELEE) || cannot_attack_in_melee(this->player_ptr);
}

/*!
 * @brief モンスターが残像に惑わされるかを判定する
 * @param monster 攻撃しようとしているモンスター
 * @return 惑わされたなら残像の位置、惑わされなければ nullopt
 * @details 残像は、直前の行動が移動だったときだけ、直前にいたマスに出る (その後に別の手段で動いていたら出ない)
 */
tl::optional<Pos2D> PlayerDancer::roll_afterimage(const MonsterEntity &monster) const
{
    if (!this->data || !this->data->has_afterimage()) {
        return tl::nullopt;
    }

    // 直前の移動の後にテレポートや階の移動で動いていたら、残像はもう無い
    const auto &prev_pos = this->data->prev_pos;
    if (!this->player_ptr->is_located_at(prev_pos + this->data->last_move)) {
        return tl::nullopt;
    }

    if (!this->player_ptr->current_floor_ptr->contains(prev_pos, FloorBoundary::OUTER_WALL_EXCLUSIVE)) {
        return tl::nullopt;
    }

    // すれ違いですり抜けた相手は、残像が自分のいるマスに重なるので惑わされない
    if (monster.get_position() == prev_pos) {
        return tl::nullopt;
    }

    const auto &monrace = monster.get_monrace();
    const auto is_unique = monrace.kind_flags.has(MonsterKindType::UNIQUE);
    const auto chance = DancerBeat::calc_afterimage_chance(this->data->beat, monrace.level, is_unique);
    if (randint0(100) >= chance) {
        return tl::nullopt;
    }

    return prev_pos;
}

/*!
 * @brief 拍を変え、変わったら能力の再計算と表示を要求する
 * @param beat 新しい拍 (0〜MAX_BEAT に収める)
 */
void PlayerDancer::set_beat(int beat)
{
    const auto new_beat = std::clamp(beat, 0, DancerBeat::MAX_BEAT);
    if (new_beat == this->data->beat) {
        return;
    }

    const auto old_light_bonus = DancerBeat::calc_light_bonus(this->data->beat);
    this->data->beat = new_beat;
    request_status_update();
    if (DancerBeat::calc_light_bonus(new_beat) != old_light_bonus) {
        DeferredUpdateRequests::get_instance().set_flag(StatusRecalculatingFlag::TORCH);
    }
}

/*!
 * @brief 観客 (視線が通り、起きていて、敵対しているモンスター) を数える
 * @return 観客の数
 */
int PlayerDancer::count_audience() const
{
    const auto &floor = *this->player_ptr->current_floor_ptr;
    const auto p_pos = this->player_ptr->get_position();
    int count = 0;
    for (short m_idx = 1; m_idx < floor.m_max; m_idx++) {
        const auto &monster = floor.m_list[m_idx];
        // 見えていないモンスターまで数えると、状態欄や AC で透明なモンスターがいると分かってしまう
        if (!monster.is_valid() || !monster.ml || !monster.is_hostile() || monster.has_timed_effect(MonsterTimedEffect::SLEEP)) {
            continue;
        }

        if ((monster.cdis > MAX_PLAYER_SIGHT) || !projectable(floor, monster.get_position(), p_pos)) {
            continue;
        }

        count++;
    }

    return count;
}

/*!
 * @brief 舞台の広さ (周囲の通れる床の数) を数える
 * @return 自分のマスを除く 5×5 の範囲の通れる床の数
 * @details 敵がいるマスは床として数える (囲まれても上限は下がらない) が、ペットがいるマスは数えない
 */
int PlayerDancer::count_stage_floor() const
{
    const auto &floor = *this->player_ptr->current_floor_ptr;
    const auto p_pos = this->player_ptr->get_position();
    const Rect2D stage(p_pos, Pos2DVec(DancerBeat::STAGE_RADIUS, DancerBeat::STAGE_RADIUS));
    return static_cast<int>(std::ranges::count_if(stage, [&](const Pos2D &pos) {
        if ((pos == p_pos) || !floor.contains(pos, FloorBoundary::OUTER_WALL_INCLUSIVE)) {
            return false;
        }

        if (!floor.has_terrain_characteristics(pos, TerrainCharacteristics::MOVE)) {
            return false;
        }

        const auto &grid = floor.get_grid(pos);
        return !grid.has_monster() || !floor.m_list[grid.m_idx].is_pet();
    }));
}

/*!
 * @brief 拍の上限が下がるほど重い防具を着ているかを返す
 * @return 重い防具を着ているなら true
 */
bool PlayerDancer::has_heavy_armor() const
{
    return calc_armor_weight(this->player_ptr) > (100 + (this->player_ptr->lev * 4));
}
