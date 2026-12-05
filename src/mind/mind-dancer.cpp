/*!
 * @file mind-dancer.cpp
 * @brief 踊り子の技 (足さばき・舞) の処理
 */

#include "mind/mind-dancer.h"
#include "cmd-action/cmd-attack.h"
#include "combat/combat-options-type.h"
#include "floor/geometry.h"
#include "floor/pattern-walk.h"
#include "grid/grid.h"
#include "io/input-key-requester.h"
#include "mind/mind-numbers.h"
#include "object/warning.h"
#include "player-base/player-dancer.h"
#include "player-info/dancer-data-type.h"
#include "player/player-move.h"
#include "system/enums/terrain/terrain-characteristics.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "system/terrain/terrain-definition.h"
#include "target/target-getter.h"
#include "timed-effect/timed-effects.h"
#include "view/display-messages.h"
#include <string_view>

namespace {
/*!
 * @brief 毒針を持っているなら、メッセージを出して舞を断る
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param name 舞の名前
 * @return 断ったら true
 */
bool refuse_with_poison_needle(PlayerType *player_ptr, std::string_view name)
{
    if (!PlayerDancer(player_ptr).wields_poison_needle()) {
        return false;
    }

    msg_print(_("毒針では{}を舞えない。", "You cannot perform the {} with a poison needle."), name);
    return true;
}

/*!
 * @brief 足さばきで踏み込まない地形かを返す
 * @param grid 調べるマス
 * @return 踏み込まないなら true
 * @details 見えている罠へは、歩くときのように解除を試みずに踏み込んでしまうので踏み込まない。
 * 店・建物・クエストの入口は、歩けば手番を使わずに入るのに、足さばきでは手番を使ってしまうので踏み込まない。
 * クエストの出口は、踏み込むとクエストを離れてしまう (未達成で再挑戦できないクエストは失敗になる) ので踏み込まない
 */
bool is_avoided_by_footwork(const Grid &grid)
{
    const auto &flags = grid.get_terrain().flags;
    const auto is_known_trap = flags.has(TerrainCharacteristics::DISARM) && !grid.mimic;
    const auto is_entrance = flags.has_any_of({ TerrainCharacteristics::STORE, TerrainCharacteristics::BLDG, TerrainCharacteristics::QUEST_ENTER, TerrainCharacteristics::QUEST_EXIT });
    return is_known_trap || is_entrance;
}

/*!
 * @brief 踊り子が足さばきで入れるマスかを、見えている情報だけで返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 調べるマス
 * @return 入れるなら true (見えていないモンスターがいても true)
 */
bool can_step_to(PlayerType *player_ptr, const Pos2D &pos)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    if (!floor.contains(pos, FloorBoundary::OUTER_WALL_EXCLUSIVE)) {
        return false;
    }

    const auto &grid = floor.get_grid(pos);
    // 見えていないモンスターのいるマスで断ると、手番を使わずに位置が分かってしまうので、見えている敵だけを断る。
    // 見えていないモンスターは、動こうとしたときに阻まれる
    const auto is_blocked_by_visible_monster = grid.has_monster() && floor.m_list[grid.m_idx].ml;
    return !is_blocked_by_visible_monster && !is_avoided_by_footwork(grid) && player_can_enter(player_ptr, grid.feat, 0);
}

/*!
 * @brief 動く先が、見えておらず記憶にもない踏み込めない地形なら、ぶつかって覚える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 動く先
 * @return ぶつかったら true (呼び出し元は手番を使う)
 * @details 手番を使わずに断ると知らない地形が無償で分かるので、歩いてぶつかるときと同じく手番を使う。
 * 見えているモンスターのいるマスは、モンスターを理由に断れるので対象にしない
 */
bool bump_into_unknown_terrain(PlayerType *player_ptr, const Pos2D &pos)
{
    auto &floor = *player_ptr->current_floor_ptr;
    auto &grid = floor.get_grid(pos);
    const auto is_known = grid.is_mark() || player_can_see_bold(player_ptr, pos.y, pos.x);
    const auto has_visible_monster = grid.has_monster() && floor.m_list[grid.m_idx].ml;
    if (is_known || has_visible_monster || (!is_avoided_by_footwork(grid) && player_can_enter(player_ptr, grid.feat, 0))) {
        return false;
    }

    msg_print(_("{}が行く手をはばんでいるようだ。", "You feel the {} blocking your way."), grid.get_terrain(TerrainKind::MIMIC).name);
    grid.info |= CAVE_MARK;
    lite_spot(player_ptr, pos);
    return true;
}

/*!
 * @brief 足さばきを使えるかを確かめる
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 使えるなら true
 * @details 乗馬中は乗騎の動けない・怯え・朦朧などの確認を通らずに動いてしまうので、足さばきは使えない
 */
bool can_use_footwork(PlayerType *player_ptr)
{
    if (player_ptr->riding) {
        msg_print(_("乗馬中は足さばきを使えない。", "You cannot use footwork while riding."));
        return false;
    }

    return true;
}

/*!
 * @brief 動く先が警告に引っかかったときに、それでも動くかを確かめる
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 動く先
 * @return 動くなら true
 */
bool is_warning_accepted(PlayerType *player_ptr, const Pos2D &pos)
{
    return !player_ptr->warning || process_warning(player_ptr, pos);
}

/*!
 * @brief 足さばきで動き、拍を溜める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 動く先
 * @param pos_prev 1 マス分の移動とみなしたときに直前にいたマス (向きの拍と残像の位置に使う)
 * @return 動けて、続けて動作できるなら true (動けなかったときや、罠で麻痺したときは false)
 */
bool step_to(PlayerType *player_ptr, const Pos2D &pos, const Pos2D &pos_prev)
{
    if (!move_player_effect(player_ptr, pos.y, pos.x, MPE_FORGET_FLOW | MPE_HANDLE_STUFF | MPE_DONT_PICKUP)) {
        return false;
    }

    // 罠で麻痺したら移動した手番だけで終え、拍を溜め直さず、後の打撃にも進まない
    if (player_ptr->effects()->paralysis().is_active()) {
        return false;
    }

    PlayerDancer(player_ptr).on_move(pos_prev, player_ptr->get_position());
    return true;
}

/*!
 * @brief 足さばきで攻撃し、拍を溜める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 攻撃するマス
 * @return 攻撃できたら true (恐怖・両手のふさがり・友好的な相手への確認で断ったときなどは false)
 * @details 攻撃を断った理由のメッセージは try_cmd_attack() が出す。断られたときは拍を溜めない
 */
bool attack_with_footwork(PlayerType *player_ptr, const Pos2D &pos)
{
    if (!try_cmd_attack(player_ptr, pos.y, pos.x, DANCER_FOOTWORK)) {
        return false;
    }

    PlayerDancer(player_ptr).gain_beat(1);
    return true;
}

/*!
 * @brief ステップ斬り: 1 マス動いてから隣のモンスターを攻撃する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
bool step_slash(PlayerType *player_ptr)
{
    if (!can_use_footwork(player_ptr)) {
        return false;
    }

    const auto move_dir = get_direction(player_ptr);
    if (!move_dir.has_direction()) {
        return false;
    }

    const auto pos_to = player_ptr->get_neighbor(move_dir);
    if (bump_into_unknown_terrain(player_ptr, pos_to)) {
        return true;
    }

    if (!can_step_to(player_ptr, pos_to)) {
        msg_print(_("そこへは踏み出せない。", "You cannot step there."));
        return false;
    }

    if (!pattern_seq(player_ptr, pos_to) || !is_warning_accepted(player_ptr, pos_to)) {
        return false;
    }

    // 見えていないモンスターがいたら、動けずに手番だけを使う
    if (player_ptr->current_floor_ptr->get_grid(pos_to).has_monster()) {
        msg_print(_("何かが行く手をふさいでいる。", "Something blocks your way."));
        return true;
    }

    if (!step_to(player_ptr, pos_to, player_ptr->get_position()) || player_ptr->is_dead || player_ptr->leaving) {
        return true;
    }

    // 動く向きを使い回さないよう、攻撃する向きは改めて尋ねる
    command_dir = Direction::none();
    const auto attack_dir = get_direction(player_ptr);
    if (!attack_dir.has_direction()) {
        return true;
    }

    const auto pos_target = player_ptr->get_neighbor(attack_dir);
    if (!player_ptr->current_floor_ptr->get_grid(pos_target).has_monster()) {
        msg_print(_("その方向にはモンスターはいません。", "You don't see any monster in this direction"));
        return true;
    }

    (void)attack_with_footwork(player_ptr, pos_target);
    return true;
}

/*!
 * @brief すれ違い: 隣のモンスターを攻撃しながら、その向こう側のマスへすり抜ける
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
bool pass_by(PlayerType *player_ptr)
{
    if (!can_use_footwork(player_ptr)) {
        return false;
    }

    const auto dir = get_direction(player_ptr);
    if (!dir.has_direction()) {
        return false;
    }

    const auto pos_from = player_ptr->get_position();
    // 見えていないモンスターは、いないときと同じに扱い、手番を使わずに位置が分からないようにする
    const auto pos_target = player_ptr->get_neighbor(dir);
    const auto &grid_target = player_ptr->current_floor_ptr->get_grid(pos_target);
    if (!grid_target.has_monster() || !player_ptr->current_floor_ptr->m_list[grid_target.m_idx].ml) {
        msg_print(_("その方向にはモンスターはいません。", "You don't see any monster in this direction"));
        return false;
    }

    // 壁の中にいるモンスターの向こうへ抜けて、壁を通り抜けないようにする
    const auto pos_beyond = pos_target + dir.vec();
    const auto &target_feat = player_ptr->current_floor_ptr->get_grid(pos_target).feat;
    const auto can_pass_target = player_can_enter(player_ptr, target_feat, 0);
    if (can_pass_target && bump_into_unknown_terrain(player_ptr, pos_beyond)) {
        return true;
    }

    if (!can_pass_target || !can_step_to(player_ptr, pos_beyond)) {
        msg_print(_("向こう側へはすり抜けられない。", "There is no room to slip past."));
        return false;
    }

    if (!pattern_seq(player_ptr, pos_beyond) || !is_warning_accepted(player_ptr, pos_beyond)) {
        return false;
    }

    // 恐怖や確認の取りやめなどで攻撃を断られたら、相手の向こうへもすり抜けず、手番も使わない
    const auto energy_use = player_ptr->energy_use;
    if (!attack_with_footwork(player_ptr, pos_target)) {
        player_ptr->energy_use = energy_use;
        return false;
    }

    // 向こう側に見えていないモンスターがいたときや、攻撃の地震で相手のマスが埋まったときも、すり抜けられずに手番だけを使う
    if (player_ptr->is_dead || player_ptr->leaving || !player_ptr->is_located_at(pos_from) || !player_can_enter(player_ptr, target_feat, 0) || !can_step_to(player_ptr, pos_beyond) || player_ptr->current_floor_ptr->get_grid(pos_beyond).has_monster()) {
        return true;
    }

    // 2 マス動くが、すり抜けた相手のマスから 1 歩動いたものとして拍と残像を扱う
    (void)step_to(player_ptr, pos_beyond, pos_target);
    return true;
}

/*!
 * @brief 舞の技に対応する舞を返す
 * @param spell 舞の技
 * @return 舞の種類
 */
DancerDanceType to_dance(MindDancerType spell)
{
    switch (spell) {
    case MindDancerType::LURE:
        return DancerDanceType::LURE;
    case MindDancerType::BEWILDER:
        return DancerDanceType::BEWILDER;
    case MindDancerType::DISCERN:
        return DancerDanceType::DISCERN;
    case MindDancerType::INSPIRE:
        return DancerDanceType::INSPIRE;
    case MindDancerType::DAZZLE:
        return DancerDanceType::DAZZLE;
    case MindDancerType::BLADE:
        return DancerDanceType::BLADE;
    default:
        return DancerDanceType::NONE;
    }
}

}

/*!
 * @brief 踊り子の技を使う
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param spell 技の種類
 * @return 技を使ったら true (キャンセルしたら false)
 */
bool cast_dancer_spell(PlayerType *player_ptr, MindDancerType spell)
{
    switch (spell) {
    case MindDancerType::STEP_SLASH:
        return step_slash(player_ptr);
    case MindDancerType::PASS_BY:
        return pass_by(player_ptr);
    case MindDancerType::LURE:
    case MindDancerType::BEWILDER:
    case MindDancerType::DISCERN:
    case MindDancerType::INSPIRE:
    case MindDancerType::DAZZLE:
        PlayerDancer(player_ptr).switch_dance(to_dance(spell));
        return true;
    case MindDancerType::BLADE: {
        PlayerDancer dancer(player_ptr);
        // 舞をやめるときは断らない
        if ((dancer.get_dance() != DancerDanceType::BLADE) && refuse_with_poison_needle(player_ptr, _("剣の舞", "Dance of Blades"))) {
            return false;
        }

        dancer.switch_dance(DancerDanceType::BLADE);
        return true;
    }
    default:
        return false;
    }
}
