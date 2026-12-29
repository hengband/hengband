/*!
 * @file player-dancer.cpp
 * @brief 踊り子の拍・舞台の広さ・観客の処理
 * @details 拍は動き続けると溜まり、足を止めると減る。拍の上限は、視界に観客がいる間は周囲の通れる床の数 (舞台の広さ) で決まる。
 */

#include "player-base/player-dancer.h"
#include "artifact/fixed-art-types.h"
#include "cmd-action/cmd-attack.h"
#include "combat/combat-options-type.h"
#include "core/stuff-handler.h"
#include "dungeon/dungeon-flag-types.h"
#include "effect/attribute-types.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "floor/geometry.h"
#include "inventory/inventory-slot-types.h"
#include "monster-race/race-ability-mask.h"
#include "monster/monster-timed-effects.h"
#include "player-base/player-class.h"
#include "player-info/dancer-beat-calculator.h"
#include "player-info/dancer-data-type.h"
#include "player-info/equipment-info.h"
#include "sv-definition/sv-weapon-types.h"
#include "system/angband-system.h"
#include "system/baseitem/baseitem-key.h"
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
#include "util/enum-converter.h"
#include "view/display-messages.h"
#include <algorithm>
#include <ranges>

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

    return DancerBeat::calc_ac_bonus(this->data->beat, this->data->audience, PlayerLevel::get_instance().current());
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
    // 舞台が狭いと拍の上限が 0 で、剣の舞は効かない (上限は行動の終わりまで待たずにここでかける)
    if (this->data->dance == DancerDanceType::BLADE) {
        this->update_stage();
    }

    if (this->is_dancing(DancerDanceType::BLADE)) {
        this->dance_with_blades();
    }
}

/*!
 * @brief 行動力を使った行動の後の処理を行う
 * @details 移動しなかった行動の後は拍が減り (舞を切り替えた行動を除く)、直前の移動の向きと残像も消える。息切れの残りの行動を数え、最後に舞台の広さによる上限をかける
 */
void PlayerDancer::finish_action()
{
    if (!this->data) {
        return;
    }

    if (!this->data->moved_this_turn) {
        // 舞を切り替えた行動は、舞の半減だけで、止まった分の拍は減らさない
        if (!this->data->switched_dance_this_turn) {
            const auto penalty = this->wears_ame_no_uzume() ? DancerBeat::STILL_PENALTY_IN_UZUME : DancerBeat::STILL_PENALTY;
            this->set_beat(this->data->beat - penalty);
        }

        this->data->last_move = { 0, 0 };
    }

    this->data->moved_this_turn = false;
    this->data->switched_dance_this_turn = false;
    if (this->data->breathless > 0) {
        this->data->breathless--;
        if (this->data->breathless == 0) {
            msg_print(_("息が整った。", "You catch your breath."));
            // 拍が変わらなくても、灰色にしていた拍の表示を戻す
            request_status_update();
        }
    }

    // 移動した先の視界と見えているモンスターで観客を数える。階を移るときは古い階を更新しない
    if (!this->player_ptr->leaving) {
        handle_stuff(this->player_ptr);
    }

    this->update_stage();
    this->perform_dance();
}

/*!
 * @brief 『アメノウズメ』を着ているかを返す
 * @return 着ていれば true
 */
bool PlayerDancer::wears_ame_no_uzume() const
{
    return this->player_ptr->inventory[INVEN_BODY]->is_specific_artifact(FixedArtifactId::AME_NO_UZUME);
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
 * @brief 息切れを始める (終幕の後)
 * @details 息切れの間は拍が溜まらない。終幕の行動そのものの後始末 (finish_action()) でも 1 減るので、その分を足しておく
 */
void PlayerDancer::start_breathless()
{
    if (!this->data) {
        return;
    }

    this->data->breathless = DancerBeat::BREATHLESS_ACTIONS + 1;
    msg_print(_("息が切れた！", "You are out of breath!"));
}

/*!
 * @brief 息切れで拍が溜まらない状態かを返す
 * @return 息切れしていれば true
 */
bool PlayerDancer::is_breathless() const
{
    return this->data && (this->data->breathless > 0);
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
 * @brief 毒針を持っているかを返す
 * @return どちらかの手に毒針を持っていれば true
 * @details 毒針は当たれば急所を突くので、隣の敵すべてを何度も攻撃する剣の舞・輪舞では使えない
 */
bool PlayerDancer::wields_poison_needle() const
{
    const BaseitemKey poison_needle(ItemKindType::SWORD, SV_POISON_NEEDLE);
    for (const auto slot : { INVEN_MAIN_HAND, INVEN_SUB_HAND }) {
        if (this->player_ptr->inventory[enum2i(slot)]->bi_key == poison_needle) {
            return true;
        }
    }

    return false;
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
    auto chance = DancerBeat::calc_afterimage_chance(this->data->beat, monrace.level, is_unique);
    if (this->is_dancing(DancerDanceType::DAZZLE)) {
        chance = DancerBeat::calc_dazzled_afterimage_chance(chance);
    }

    if (randint0(100) >= chance) {
        return tl::nullopt;
    }

    return prev_pos;
}

/*!
 * @brief 幻惑の舞で、自分を狙ったボルト・ビームが逸れるかを判定する
 * @param monster ボルト・ビームを放とうとしているモンスター
 * @return 逸れたなら狙いが逸れた先のマス、逸れなければ nullopt
 * @details 逸れた先は隣のマスのうち、モンスターからの射線が自分を通らないもの
 */
tl::optional<Pos2D> PlayerDancer::roll_deflection(const MonsterEntity &monster) const
{
    if (!this->is_dancing(DancerDanceType::DAZZLE)) {
        return tl::nullopt;
    }

    const auto &monrace = monster.get_monrace();
    const auto is_unique = monrace.kind_flags.has(MonsterKindType::UNIQUE);
    if (randint0(100) >= DancerBeat::calc_deflect_chance(this->data->beat, monrace.level, is_unique)) {
        return tl::nullopt;
    }

    const auto &floor = *this->player_ptr->current_floor_ptr;
    const auto p_pos = this->player_ptr->get_position();
    const auto m_pos = monster.get_position();
    const auto directions = Direction::directions_8();
    const auto num_directions = static_cast<int>(directions.size());
    const auto start = randint0(num_directions);
    for (int i = 0; i < num_directions; i++) {
        const auto pos = p_pos + directions[(start + i) % num_directions].vec();
        if (!floor.contains(pos, FloorBoundary::OUTER_WALL_INCLUSIVE)) {
            continue;
        }

        // ビームは狙ったマスを越えて進むので、越えた先も含めて自分を通らないかを確かめる
        const ProjectionPath path(floor, AngbandSystem::get_instance().get_max_range(), p_pos, m_pos, pos, PROJECT_THRU);
        if (std::ranges::find(path, p_pos) == path.end()) {
            return pos;
        }
    }

    return tl::nullopt;
}

/*!
 * @brief 舞っている舞を返す
 * @return 舞 (舞っていない、または踊り子でなければ NONE)
 */
DancerDanceType PlayerDancer::get_dance() const
{
    return this->data ? this->data->dance : DancerDanceType::NONE;
}

/*!
 * @brief 舞を切り替える
 * @param dance 新しく舞う舞 (NONE なら舞をやめる)
 * @return 舞を変えたら true (舞っている舞を選んだ、舞っていないのにやめようとしたなら false)
 * @details 別の舞へ切り替えるか、舞をやめると拍が半分になる。舞っていない状態から舞い始めるときは拍を減らさない
 */
bool PlayerDancer::switch_dance(DancerDanceType dance)
{
    if (!this->data) {
        return false;
    }

    if (this->data->dance == dance) {
        if (dance == DancerDanceType::NONE) {
            msg_print(_("もともと舞っていない。", "You are not dancing."));
        } else {
            msg_print(_("すでに{}を舞っている。", "You are already performing the {}."), PlayerDancer::get_dance_name(dance));
        }

        return false;
    }

    const auto was_discerning = (this->data->dance == DancerDanceType::DISCERN);
    if (dance == DancerDanceType::NONE) {
        msg_print(_("舞をやめた。", "You stop dancing."));
    } else {
        msg_print(_("{}を舞い始めた。", "You begin the {}."), PlayerDancer::get_dance_name(dance));
    }

    // 一度やめてから舞い直すと半減を避けられないよう、やめるときも半分にする
    if (this->data->dance != DancerDanceType::NONE) {
        this->set_beat(this->data->beat / 2);
    }

    this->data->dance = dance;
    this->data->switched_dance_this_turn = true;

    request_status_update();
    if (was_discerning || (this->data->dance == DancerDanceType::DISCERN)) {
        // 見切りの舞の有無で、透明なモンスターなどが見えるかが変わる
        DeferredUpdateRequests::get_instance().set_flag(StatusRecalculatingFlag::MONSTER_STATUSES);
    }

    return true;
}

/*!
 * @brief モンスターが誘いの舞に乗せられ、呪文・射撃・ブレスをやめるかを判定する
 * @param monster 呪文などを使おうとしているモンスター
 * @return やめるなら true
 */
bool PlayerDancer::is_lured(const MonsterEntity &monster) const
{
    if (!this->is_dancing(DancerDanceType::LURE) || !this->is_audience(monster)) {
        return false;
    }

    const auto &monrace = monster.get_monrace();
    const auto is_unique = monrace.kind_flags.has(MonsterKindType::UNIQUE);
    return randint0(100) < DancerBeat::calc_lure_chance(this->data->beat, monrace.level, is_unique);
}

/*!
 * @brief 鼓舞の舞による加速を求める
 * @return 加速 (踊り子でなければ 0)
 */
int PlayerDancer::calc_speed_bonus() const
{
    return this->is_dancing(DancerDanceType::INSPIRE) ? DancerBeat::calc_inspire_speed(this->data->beat) : 0;
}

/*!
 * @brief モンスターの放つボルト・ビームを、残像や幻惑の舞で逸らす
 * @param spell 放つ特技
 * @param monster 放つモンスター
 * @return 逸らした先のマスと、幻惑の舞で逸れたか (逸らさなければ nullopt)
 * @details 残像に惑わされると、ボルトを残像のマスへ放つ。射線上にプレイヤーがいれば当たる。
 * ロケットは残像のマスで爆発してもプレイヤーを巻き込むので、残像に逸らさない。
 * 幻惑の舞を舞っていると、残像に関係なくボルト・ビームが隣のマスへ逸れることがある。
 */
tl::optional<std::pair<Pos2D, bool>> PlayerDancer::redirect_spell(MonsterAbilityType spell, const MonsterEntity &monster) const
{
    const auto is_bolt = RF_ABILITY_BOLT_MASK.has(spell) && (spell != MonsterAbilityType::ROCKET);
    if (is_bolt) {
        if (const auto afterimage = this->roll_afterimage(monster)) {
            return std::make_pair(*afterimage, false);
        }
    }

    if (is_bolt || RF_ABILITY_BEAM_MASK.has(spell)) {
        if (const auto pos_deflected = this->roll_deflection(monster)) {
            return std::make_pair(*pos_deflected, true);
        }
    }

    return tl::nullopt;
}

/*!
 * @brief 隣に見えている敵がいて、攻撃を断られないかを返す
 * @return いれば true
 */
bool PlayerDancer::has_adjacent_enemy() const
{
    const auto p_pos = this->player_ptr->get_position();
    return std::ranges::any_of(Direction::directions_8(), [&](const Direction &dir) { return this->is_attackable_enemy_at(p_pos + dir.vec()); });
}

/*!
 * @brief 見えている敵がいて、攻撃を断られない (斬鉄剣で見えている女性を斬れない、ではない) マスかを返す
 * @param pos 調べるマス
 * @return 攻撃できる敵がいれば true
 */
bool PlayerDancer::is_attackable_enemy_at(const Pos2D &pos) const
{
    const auto &floor = *this->player_ptr->current_floor_ptr;
    return PlayerDancer::is_visible_enemy_at(floor, pos) && !is_attack_refused_by_zantetsu(this->player_ptr, floor.m_list[floor.get_grid(pos).m_idx]);
}

/*!
 * @brief 隣の見えている敵すべてを 1 回ずつ攻撃する
 * @return 攻撃した敵の数 (断られた攻撃は数えない)
 * @details 透明な敵がいると分からないように、見えている敵だけを狙う。
 * 攻撃で地震が起きるなどして動いたら、元の位置の周りの敵は隣にいないので、そこで打ち切る
 */
int PlayerDancer::attack_adjacent_enemies()
{
    const auto p_pos = this->player_ptr->get_position();
    int count = 0;
    for (const auto &dir : Direction::directions_8()) {
        if (this->player_ptr->is_dead || this->player_ptr->leaving || !this->player_ptr->is_located_at(p_pos)) {
            break;
        }

        const auto pos = p_pos + dir.vec();
        if (!this->is_attackable_enemy_at(pos)) {
            continue;
        }

        // 断られた攻撃は数えない (斬鉄剣で女性を斬れないなど)
        if (try_cmd_attack(this->player_ptr, pos.y, pos.x, DANCER_SINGLE_BLOW)) {
            count++;
        }
    }

    return count;
}

/*!
 * @brief 観客に効果を及ぼす
 * @param audience 観客のモンスター ID の一覧
 * @param type 効果の属性
 * @param power 効果の強さ
 * @param chance 1 体ごとに効果を及ぼす確率 (%)
 */
void PlayerDancer::project_audience(const std::vector<short> &audience, AttributeType type, int power, int chance)
{
    const auto &floor = *this->player_ptr->current_floor_ptr;
    for (const auto m_idx : audience) {
        // 前のモンスターへの効果で倒れたり動いたりしていることがある
        const auto &monster = floor.m_list[m_idx];
        if (!monster.is_valid() || ((chance < 100) && (randint0(100) >= chance))) {
            continue;
        }

        const auto m_pos = monster.get_position();
        (void)project(this->player_ptr, 0, 0, m_pos.y, m_pos.x, power, type, PROJECT_JUMP | PROJECT_KILL | PROJECT_HIDE);
    }
}

/*!
 * @brief 見えている敵がいるマスかを返す
 * @param floor フロアへの参照
 * @param pos 調べるマス
 * @return 見えている敵がいれば true
 */
bool PlayerDancer::is_visible_enemy_at(const FloorType &floor, const Pos2D &pos)
{
    if (!floor.contains(pos, FloorBoundary::OUTER_WALL_INCLUSIVE)) {
        return false;
    }

    const auto &grid = floor.get_grid(pos);
    if (!grid.has_monster()) {
        return false;
    }

    const auto &monster = floor.m_list[grid.m_idx];
    return monster.ml && monster.is_hostile();
}

/*!
 * @brief 舞の名前を返す
 * @param dance 舞の種類
 * @return 舞の名前
 */
std::string_view PlayerDancer::get_dance_name(DancerDanceType dance)
{
    switch (dance) {
    case DancerDanceType::LURE:
        return _("誘いの舞", "Dance of Luring");
    case DancerDanceType::BEWILDER:
        return _("惑わしの舞", "Dance of Bewilderment");
    case DancerDanceType::DISCERN:
        return _("見切りの舞", "Dance of Discernment");
    case DancerDanceType::INSPIRE:
        return _("鼓舞の舞", "Dance of Inspiration");
    case DancerDanceType::DAZZLE:
        return _("幻惑の舞", "Dance of Dazzlement");
    case DancerDanceType::BLADE:
        return _("剣の舞", "Dance of Blades");
    default:
        return "";
    }
}

/*!
 * @brief 舞の短い名前 (状態の欄に出す 1 文字) を返す
 * @param dance 舞の種類
 * @return 短い名前 (舞っていなければ拍を表す文字)
 */
std::string_view PlayerDancer::get_dance_short_name(DancerDanceType dance)
{
    switch (dance) {
    case DancerDanceType::LURE:
        return _("誘", "Lu");
    case DancerDanceType::BEWILDER:
        return _("惑", "Bw");
    case DancerDanceType::DISCERN:
        return _("見", "Ds");
    case DancerDanceType::INSPIRE:
        return _("鼓", "In");
    case DancerDanceType::DAZZLE:
        return _("幻", "Dz");
    case DancerDanceType::BLADE:
        return _("剣", "Bl");
    default:
        return _("拍", "Bt");
    }
}

/*!
 * @brief 行動の後に、維持している舞の効果を及ぼす
 */
void PlayerDancer::perform_dance()
{
    if (this->data->beat == 0) {
        return;
    }

    switch (this->data->dance) {
    case DancerDanceType::BEWILDER:
        this->bewilder_audience();
        return;
    case DancerDanceType::INSPIRE:
        this->inspire_pets();
        return;
    default:
        return;
    }
}

/*!
 * @brief 惑わしの舞: 観客を確率で混乱させる
 */
void PlayerDancer::bewilder_audience()
{
    const auto chance = this->data->beat * DancerBeat::BEWILDER_PERCENT_PER_BEAT;
    const auto power = DancerBeat::calc_bewilder_power(this->data->beat, PlayerLevel::get_instance().current());
    this->project_audience(this->collect_audience(), AttributeType::OLD_CONF, power, chance);
}

/*!
 * @brief 見切りの舞で、視線の通るモンスターを見えないものも含めて感知できるかを返す
 * @param distance モンスターまでの距離
 * @return 見切りの舞を舞っていて、拍で決まる距離以内なら true
 * @details 視線の判定は呼び出し元 (モンスターの見えるかの判定) で行う。盲目でも効く
 */
bool PlayerDancer::can_discern(int distance) const
{
    return this->is_dancing(DancerDanceType::DISCERN) && (distance <= DancerBeat::calc_discern_range(this->data->beat));
}

/*!
 * @brief 鼓舞の舞: 視界のペットを加速させる
 */
void PlayerDancer::inspire_pets()
{
    auto &floor = *this->player_ptr->current_floor_ptr;
    const auto p_pos = this->player_ptr->get_position();
    for (short m_idx = 1; m_idx < floor.m_max; m_idx++) {
        const auto &monster = floor.m_list[m_idx];
        if (!monster.is_valid() || !monster.is_pet() || monster.has_timed_effect(MonsterTimedEffect::FAST)) {
            continue;
        }

        if ((monster.cdis > MAX_PLAYER_SIGHT) || !projectable(floor, p_pos, monster.get_position())) {
            continue;
        }

        (void)floor.set_monster_timed_effect(m_idx, MonsterTimedEffect::FAST, this->data->beat);
    }
}

/*!
 * @brief 剣の舞: 動いた先で、隣の見えている敵すべてを 1 回ずつ攻撃する
 */
void PlayerDancer::dance_with_blades()
{
    // 恐怖などで攻撃できないときは、断られるメッセージを隣の敵の数だけ出したり、眠っている敵を起こしたりしない
    // 舞い始めた後に毒針へ持ち替えたときも斬らない
    if (this->is_melee_blocked() || this->wields_poison_needle()) {
        return;
    }

    // 攻撃は行動力を 100 にするが、剣の舞は移動のついでなので、移動の行動力 (木の 2 倍など) を残す
    const auto energy_use = this->player_ptr->energy_use;
    (void)this->attack_adjacent_enemies();
    this->player_ptr->energy_use = energy_use;
}

/*!
 * @brief 拍が溜まった状態で、指定の舞を舞っているかを返す
 * @param dance 舞の種類
 * @return 舞っていて、拍が 1 以上なら true
 */
bool PlayerDancer::is_dancing(DancerDanceType dance) const
{
    return this->data && (this->data->dance == dance) && (this->data->beat > 0);
}

/*!
 * @brief 拍を変え、変わったら能力の再計算と表示を要求する
 * @param beat 新しい拍 (0〜MAX_BEAT に収める。息切れの間は増やさない)
 */
void PlayerDancer::set_beat(int beat)
{
    const auto max_beat = (this->data->breathless > 0) ? this->data->beat : DancerBeat::MAX_BEAT;
    const auto new_beat = std::clamp(beat, 0, max_beat);
    if (new_beat == this->data->beat) {
        return;
    }

    const auto old_light_bonus = DancerBeat::calc_light_bonus(this->data->beat);
    this->data->beat = new_beat;
    request_status_update();
    if (this->data->dance == DancerDanceType::DISCERN) {
        // 見切りの舞で感知する距離が変わるので、モンスターが見えるかも判定し直す
        DeferredUpdateRequests::get_instance().set_flag(StatusRecalculatingFlag::MONSTER_STATUSES);
    }
    if (DancerBeat::calc_light_bonus(new_beat) != old_light_bonus) {
        DeferredUpdateRequests::get_instance().set_flag(StatusRecalculatingFlag::TORCH);
    }
}

/*!
 * @brief 観客 (見えていて、視線が通り、起きていて、敵対しているモンスター) を集める
 * @return 観客のモンスター ID の一覧
 */
std::vector<short> PlayerDancer::collect_audience() const
{
    const auto &floor = *this->player_ptr->current_floor_ptr;
    std::vector<short> audience;
    for (short m_idx = 1; m_idx < floor.m_max; m_idx++) {
        const auto &monster = floor.m_list[m_idx];
        if (monster.is_valid() && this->is_audience(monster)) {
            audience.push_back(m_idx);
        }
    }

    return audience;
}

/*!
 * @brief モンスターが観客 (自分を見ている敵対モンスター) かを返す
 * @param monster 調べるモンスター
 * @return 観客なら true
 * @details 見えていないモンスターまで数えると、状態欄や AC で透明なモンスターがいると分かってしまう
 */
bool PlayerDancer::is_audience(const MonsterEntity &monster) const
{
    if (!monster.ml || !monster.is_hostile() || monster.has_timed_effect(MonsterTimedEffect::SLEEP)) {
        return false;
    }

    const auto &floor = *this->player_ptr->current_floor_ptr;
    return (monster.cdis <= MAX_PLAYER_SIGHT) && projectable(floor, monster.get_position(), this->player_ptr->get_position());
}

/*!
 * @brief 観客を数える
 * @return 観客の数
 */
int PlayerDancer::count_audience() const
{
    const auto &floor = *this->player_ptr->current_floor_ptr;
    return static_cast<int>(std::ranges::count_if(std::views::iota(1, static_cast<int>(floor.m_max)), [&](int m_idx) {
        const auto &monster = floor.m_list[m_idx];
        return monster.is_valid() && this->is_audience(monster);
    }));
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
    return calc_armor_weight(this->player_ptr) > (100 + (PlayerLevel::get_instance().current() * 4));
}
