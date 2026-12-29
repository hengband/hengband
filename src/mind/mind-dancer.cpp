/*!
 * @file mind-dancer.cpp
 * @brief 踊り子の技 (足さばき・舞・決め技) の処理
 */

#include "mind/mind-dancer.h"
#include "cmd-action/cmd-attack.h"
#include "combat/combat-options-type.h"
#include "core/asking-player.h"
#include "effect/attribute-types.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "effect/spells-effect-util.h"
#include "floor/geometry.h"
#include "floor/pattern-walk.h"
#include "grid/grid.h"
#include "hpmp/hp-mp-processor.h"
#include "io/input-context.h"
#include "io/input-key-requester.h"
#include "mind/mind-numbers.h"
#include "monster-race/race-behavior-flags.h"
#include "monster/monster-describer.h"
#include "monster/monster-info.h"
#include "monster/monster-timed-effects.h"
#include "object/warning.h"
#include "player-base/player-dancer.h"
#include "player-info/dancer-beat-calculator.h"
#include "player-info/dancer-data-type.h"
#include "player-info/equipment-info.h"
#include "player/player-move.h"
#include "player/player-status-flags.h"
#include "player/player-status.h"
#include "spell-kind/spells-floor.h"
#include "spell-kind/spells-launcher.h"
#include "spell-kind/spells-teleport.h"
#include "system/angband-system.h"
#include "system/enums/terrain/terrain-characteristics.h"
#include "system/enums/terrain/terrain-kind.h"
#include "system/floor/floor-info.h"
#include "system/gamevalue.h"
#include "system/grid-type-definition.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-record.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "system/player/player-level.h"
#include "system/terrain/terrain-definition.h"
#include "target/grid-selector.h"
#include "target/projection-path-calculator.h"
#include "target/target-getter.h"
#include "term/screen-processor.h"
#include "term/z-rand.h"
#include "timed-effect/timed-effects.h"
#include "util/int-char-converter.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include "view/display-util.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <fmt/format.h>
#include <ranges>
#include <string_view>
#include <tl/optional.hpp>
#include <tuple>
#include <vector>

namespace {
/*!
 * @brief 恐怖などで攻撃できないなら、メッセージを出して技を断る
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 断ったら true
 * @details do_cmd_attack() は断る前に手番を使うので、攻撃する技は手番も拍も使う前にこれで断る
 */
bool refuse_blocked_melee(PlayerType *player_ptr)
{
    if (!PlayerDancer(player_ptr).is_melee_blocked()) {
        return false;
    }

    msg_print(_("今は攻撃できない。", "You cannot attack now."));
    return true;
}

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

    // 攻撃できないのに敵を起こして手番を使わないよう、動く前に断る
    if (refuse_blocked_melee(player_ptr)) {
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
 * @brief パ・ド・ドゥ: 隣の見えている敵と位置を入れ替えてから、その敵を攻撃する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
bool pas_de_deux(PlayerType *player_ptr)
{
    if (!can_use_footwork(player_ptr)) {
        return false;
    }

    const auto dir = get_direction(player_ptr);
    if (!dir.has_direction()) {
        return false;
    }

    const auto pos_from = player_ptr->get_position();
    const auto pos_target = player_ptr->get_neighbor(dir);
    const auto &floor = *player_ptr->current_floor_ptr;
    if (!PlayerDancer::is_visible_enemy_at(floor, pos_target)) {
        msg_print(_("その方向には敵がいない。", "You don't see any enemy in this direction."));
        return false;
    }

    // 攻撃できないのに相手を動かして拍を稼げないよう、入れ替わる前に断る
    if (refuse_blocked_melee(player_ptr)) {
        return false;
    }

    // 壁の中にいる相手や、こちらのマスに入れない相手 (深い水に入れないものなど) とは入れ替わらない。
    // 見えている罠や入口のマスへは、ほかの足さばきと同じく入らない。
    // 動かないモンスター (守護者・カビなど) を動かす手段にならないよう、それらとも入れ替わらない。
    // 敵は守りのルーン・爆発のルーンを破らなければ入れないので、ルーンの上からは入れ替わらない
    const auto &grid_target = floor.get_grid(pos_target);
    const auto &grid_from = floor.get_grid(pos_from);
    const auto &monrace = floor.m_list[grid_target.m_idx].get_monrace();
    const auto never_move = monrace.behavior_flags.has(MonsterBehaviorType::NEVER_MOVE);
    const auto on_rune = grid_from.is_rune_protection() || grid_from.is_rune_explosion();
    if (!player_can_enter(player_ptr, grid_target.feat, 0) || is_avoided_by_footwork(grid_target) || never_move || on_rune || !monster_can_cross_terrain(player_ptr, grid_from.feat, monrace, 0)) {
        msg_print(_("その敵とは入れ替われない。", "You cannot trade places with it."));
        return false;
    }

    if (!pattern_seq(player_ptr, pos_target) || !is_warning_accepted(player_ptr, pos_target)) {
        return false;
    }

    // 入れ替わった相手は、元の自分のマスにいる。
    // 剣の舞の攻撃で地震が起きるなどして動かされたら、離れた相手を攻撃しないよう打ち切る
    const auto m_idx_target = grid_target.m_idx;
    if (!step_to(player_ptr, pos_target, pos_from) || player_ptr->is_dead || player_ptr->leaving || !player_ptr->is_located_at(pos_target)) {
        return true;
    }

    // 剣の舞で相手を倒し、地震で別のモンスターが元のマスへ逃れたときは、そちらを攻撃しない
    if (floor.get_grid(pos_from).m_idx == m_idx_target) {
        (void)attack_with_footwork(player_ptr, pos_from);
    }

    return true;
}

/*!
 * @brief 扇の一閃: 拍を全て使い、前方の扇形の範囲を斬る
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
bool fan_slash(PlayerType *player_ptr)
{
    // 扇で斬り払うので遠くまでは届かない (射程はブレスの扇形の長さにも効く)
    project_length = DancerBeat::FAN_SLASH_RANGE;
    const auto dir = get_aim_dir(player_ptr);
    if (!dir) {
        project_length = 0;
        return false;
    }

    // 正面がふさがっていると、ブレスの経路が 0 マスになって自分を中心とした攻撃に切り替わってしまう
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto p_pos = player_ptr->get_position();
    const ProjectionPath path(floor, DancerBeat::FAN_SLASH_RANGE, p_pos, dir.get_target_position(p_pos, 99));
    if ((path.path_num() == 0) || !floor.has_terrain_characteristics(path.front(), TerrainCharacteristics::PROJECTION)) {
        project_length = 0;
        msg_print(_("正面がふさがっていて、扇を広げられない。", "The way ahead is blocked, so you cannot spread your fan."));
        return false;
    }

    const auto damage = DancerBeat::calc_fan_slash_damage(PlayerDancer(player_ptr).get_beat(), PlayerLevel::get_instance().current());
    msg_print(_("扇を広げるように斬り払った！", "You sweep your blade in a wide fan!"));
    (void)fire_breath(player_ptr, AttributeType::MISSILE, dir, damage, DancerBeat::FAN_SLASH_RADIUS);
    return true;
}

/*!
 * @brief 呼び込み: 視界内の眠っている敵を全て起こし、観客にする
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void call_in(PlayerType *player_ptr)
{
    msg_print(_("大きな声で観客を呼び込んだ！", "You call out loudly to draw in an audience!"));
    auto &floor = *player_ptr->current_floor_ptr;
    for (short m_idx = 1; m_idx < floor.m_max; m_idx++) {
        const auto &monster = floor.m_list[m_idx];
        // 見えていない敵は観客にならないので、起こさない
        if (!monster.is_valid() || !monster.is_hostile() || !monster.ml || !monster.has_timed_effect(MonsterTimedEffect::SLEEP)) {
            continue;
        }

        // 観客の判定と同じ射線の条件にする (ガラス壁の向こうは視線が通っても、起こした敵が観客にならない)
        if ((monster.cdis > MAX_PLAYER_SIGHT) || !projectable(floor, monster.get_position(), player_ptr->get_position())) {
            continue;
        }

        (void)floor.set_monster_timed_effect(m_idx, MonsterTimedEffect::SLEEP, 0);
    }
}

/*!
 * @brief 舞台づくり: 拍を全て使い、周囲の壁を崩す
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void make_stage(PlayerType *player_ptr)
{
    msg_print(_("周囲を踏み鳴らして舞台を広げた。", "You stamp out a wider stage around you."));
    const auto p_pos = player_ptr->get_position();
    (void)project(player_ptr, 0, DancerBeat::STAGE_MAKING_RADIUS, p_pos.y, p_pos.x, 0, AttributeType::KILL_WALL, PROJECT_GRID | PROJECT_ITEM | PROJECT_HIDE);
}

/*!
 * @brief 跳ぶ先に着地できるかを返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 跳ぶ先
 * @return 着地できるなら true
 * @details 未発見の罠や見えないモンスターでも着地できないので、着地できなくても技を使ったことにする。
 * 手番も拍も使わずに何度でも試せると、それらの位置を探れてしまう
 */
bool can_land_on(PlayerType *player_ptr, const Pos2D &pos)
{
    return cave_player_teleportable_bold(player_ptr, pos.y, pos.x, TELEPORT_SPONTANEOUS);
}

/*!
 * @brief 跳躍: 拍を全て使い、射線が通る地点へ跳ぶ
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
bool leap(PlayerType *player_ptr)
{
    const auto pos = point_target(player_ptr);
    if (!pos) {
        return false;
    }

    const auto p_pos = player_ptr->get_position();
    if (!projectable(*player_ptr->current_floor_ptr, p_pos, *pos)) {
        msg_print(_("そこまで射線が通っていない。", "You have no clear path there."));
        return false;
    }

    const auto distance = DancerBeat::calc_leap_distance(PlayerDancer(player_ptr).get_beat());
    if (Grid::calc_distance(p_pos, *pos) > distance) {
        msg_print(_("拍が足りず、そこまで跳べない (今の拍で跳べるのは {} マスまで)。", "Your beat is too low to leap that far (you can leap up to {} squares now)."), distance);
        return false;
    }

    if (!can_land_on(player_ptr, *pos)) {
        msg_print(_("跳んだが、そこには着地できなかった。", "You leap, but cannot land there."));
        return true;
    }

    if (player_ptr->anti_tele) {
        msg_print(_("不思議な力が跳躍を防いだ！", "A mysterious force prevents you from leaping!"));
        return true;
    }

    teleport_player_to(player_ptr, pos->y, pos->x, TELEPORT_SPONTANEOUS);
    return true;
}

/*!
 * @brief 狙ったモンスターのいるマスを求める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param dir 狙った方向かターゲット
 * @return 狙ったマス
 * @details 方向で狙ったときは隣のマスに限らず、その方向で最初に見えている敵を狙う (手前のペットなどは飛ばす)。
 * いなければ隣のマスを返す
 */
Pos2D get_aimed_position(PlayerType *player_ptr, const Direction &dir)
{
    const auto p_pos = player_ptr->get_position();
    if (dir.is_targetting()) {
        return dir.get_target_position(p_pos);
    }

    const auto &floor = *player_ptr->current_floor_ptr;
    const auto range = AngbandSystem::get_instance().get_max_range();
    const ProjectionPath path(floor, range, p_pos, dir.get_target_position(p_pos, range));
    for (const auto &pos : path) {
        if (PlayerDancer::is_visible_enemy_at(floor, pos)) {
            return pos;
        }
    }

    return dir.get_target_position(p_pos);
}

/*!
 * @brief 着地できそうに見えるマスかを、プレイヤーに分かっていることだけで返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 調べるマス
 * @return 着地できそうなら true
 * @details 見えないモンスターや未発見の罠で候補を選び分けると、それらの位置を探れてしまう。
 * 分からないマスは着地できるものとして試させる。ただし店・建物・クエストの出入口は、着地すると入ったり離れたりして
 * しまうので、未探索でも避ける
 */
bool looks_landable(PlayerType *player_ptr, const Pos2D &pos)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    if (!floor.contains(pos, FloorBoundary::OUTER_WALL_EXCLUSIVE)) {
        return false;
    }

    const auto &grid = floor.get_grid(pos);
    if (grid.has_monster() && floor.m_list[grid.m_idx].ml) {
        return false;
    }

    // 店・建物・クエストの出入口は、着地すると入ったりクエストを離れたりしてしまうので、自動で選ぶ着地先にしない。
    // 未探索のマスでも、着地は実際の地形で決まるので、実地形で判定する
    const auto has_doorway_flag = [](const auto &terrain_flags) {
        return terrain_flags.has_any_of({ TerrainCharacteristics::STORE, TerrainCharacteristics::BLDG, TerrainCharacteristics::QUEST_ENTER, TerrainCharacteristics::QUEST_EXIT });
    };
    if (has_doorway_flag(grid.get_terrain().flags)) {
        return false;
    }

    if (!grid.is_mark()) {
        return true;
    }

    const auto &flags = grid.get_terrain(TerrainKind::MIMIC).flags;
    const auto is_doorway = has_doorway_flag(flags);
    if (flags.has_all_of({ TerrainCharacteristics::WATER, TerrainCharacteristics::DEEP }) && !player_ptr->levitation && !player_ptr->can_swim) {
        return false;
    }

    // 着地の判定と同じく、溶岩は火炎免疫か無敵でなければ、深いものは避け、浅いものは浮遊していなければ避ける
    if (flags.has(TerrainCharacteristics::LAVA) && !has_immune_fire(player_ptr) && !is_invuln(player_ptr) && (flags.has(TerrainCharacteristics::DEEP) || !player_ptr->levitation)) {
        return false;
    }

    return flags.has(TerrainCharacteristics::TELEPORTABLE) && flags.has_not(TerrainCharacteristics::HIT_TRAP) && !is_doorway && player_can_enter(player_ptr, grid.get_terrain_id(TerrainKind::MIMIC), 0);
}

/*!
 * @brief 影踏みで回り込む先を選ぶ
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param p_pos プレイヤーの位置
 * @param pos_target 相手の位置
 * @return 回り込む先 (候補がどれも着地できそうになければ tl::nullopt)
 * @details 相手のちょうど向こう側のマスを優先し、ふさがっていればその両隣 (相手に隣接し、自分から見て相手より遠いマス) を選ぶ
 */
tl::optional<Pos2D> find_shadow_step_landing(PlayerType *player_ptr, const Pos2D &p_pos, const Pos2D &pos_target)
{
    const auto diff = pos_target - p_pos;
    const Pos2DVec vec((diff.y > 0) - (diff.y < 0), (diff.x > 0) - (diff.x < 0));
    // 斜めなら縦と横、縦横なら 45 度ずつ回した 2 方向が両隣になる
    const auto is_diagonal = (vec.y != 0) && (vec.x != 0);
    const std::array<Pos2DVec, 3> candidates = { {
        vec,
        is_diagonal ? Pos2DVec(vec.y, 0) : Pos2DVec(vec.y + vec.x, vec.x - vec.y),
        is_diagonal ? Pos2DVec(0, vec.x) : Pos2DVec(vec.y - vec.x, vec.x + vec.y),
    } };
    for (const auto &candidate : candidates) {
        const auto pos = pos_target + candidate;
        if (looks_landable(player_ptr, pos)) {
            return pos;
        }
    }

    return tl::nullopt;
}

/*!
 * @brief 影踏み: 拍を全て使い、モンスターの向こう側へ回り込んで、使った拍に応じた回数の会心の攻撃をする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
bool shadow_step(PlayerType *player_ptr)
{
    const auto dir = get_aim_dir(player_ptr);
    if (!dir) {
        return false;
    }

    const auto p_pos = player_ptr->get_position();
    const auto pos_target = get_aimed_position(player_ptr, dir);
    const auto &floor = *player_ptr->current_floor_ptr;
    // 自分のマスを狙うと、乗騎を攻撃してしまう
    // ペット・友好的なモンスター・見えないモンスターの向こうへは回り込まない
    if ((pos_target == p_pos) || !PlayerDancer::is_visible_enemy_at(floor, pos_target)) {
        msg_print(_("その方向には敵がいない。", "You don't see any enemy in this direction."));
        return false;
    }

    if (refuse_blocked_melee(player_ptr)) {
        return false;
    }

    // 素手や毒針では会心が出ないので、必ず会心になる技を使えない
    if ((!has_melee_weapon(player_ptr, INVEN_MAIN_HAND) && !has_melee_weapon(player_ptr, INVEN_SUB_HAND)) || PlayerDancer(player_ptr).wields_poison_needle()) {
        msg_print(_("会心の出る武器を持っていないと影踏みは使えない。", "You cannot slip behind it without a weapon that can land critical hits."));
        return false;
    }

    // 回り込む先は相手の陰になりやすいので、射線は相手まで通っていればよい
    if (!projectable(floor, p_pos, pos_target)) {
        msg_print(_("相手まで射線が通っていない。", "You have no clear path to it."));
        return false;
    }

    // 跳躍と同じく拍の数のマスまで離れた相手に届き、その向こう側へ回り込む
    const auto beat = PlayerDancer(player_ptr).get_beat();
    const auto distance = DancerBeat::calc_leap_distance(beat);
    if (Grid::calc_distance(p_pos, pos_target) > distance) {
        msg_print(_("拍が足りず、向こう側まで届かない (今の拍で届くのは {} マス先の敵まで)。", "Your beat is too low to slip behind it (you can reach enemies up to {} squares away now)."), distance);
        return false;
    }

    const auto pos_land = find_shadow_step_landing(player_ptr, p_pos, pos_target);
    if (!pos_land) {
        msg_print(_("向こう側へは回り込めない。", "You cannot slip behind it."));
        return false;
    }

    if (!can_land_on(player_ptr, *pos_land)) {
        msg_print(_("回り込もうとしたが、向こう側に着地できなかった。", "You try to slip behind it, but cannot land there."));
        return true;
    }

    if (player_ptr->anti_tele) {
        msg_print(_("不思議な力が影踏みを防いだ！", "A mysterious force prevents you from slipping behind it!"));
        return true;
    }

    teleport_player_to(player_ptr, pos_land->y, pos_land->x, TELEPORT_SPONTANEOUS);
    const auto m_idx = floor.get_grid(pos_target).m_idx;
    // 回り込んだ相手だけを斬り続ける。相手が倒れたり離れたり、自分が動かされたりしたら止める
    for (int blow = 0; blow < DancerBeat::calc_shadow_step_blows(beat); blow++) {
        const auto &grid = floor.get_grid(pos_target);
        if (!player_ptr->is_located_at(*pos_land) || !grid.has_monster() || (grid.m_idx != m_idx)) {
            break;
        }

        // 攻撃を断られたら (斬鉄剣で女性を斬れないなど)、同じ断りを繰り返さずに止める
        if (!try_cmd_attack(player_ptr, pos_target.y, pos_target.x, DANCER_SHADOW_STEP) || player_ptr->is_dead || player_ptr->leaving) {
            break;
        }
    }

    return true;
}

/*!
 * @brief 薔薇投げ: 拍を全て使い、くわえていた薔薇を投げて 1 体にダメージを与える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
bool toss_rose(PlayerType *player_ptr)
{
    const auto dir = get_aim_dir(player_ptr);
    if (!dir) {
        return false;
    }

    const auto damage = DancerBeat::calc_rose_toss_damage(PlayerDancer(player_ptr).get_beat(), PlayerLevel::get_instance().current());
    msg_print(_("くわえていた薔薇を投げつけた！", "You toss the rose from between your teeth!"));
    (void)fire_bolt(player_ptr, AttributeType::MISSILE, dir, damage);
    return true;
}

/*!
 * @brief 喝采: 拍を全て使い、観客を朦朧とさせて HP を回復する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (観客がいなければ false)
 */
bool applause(PlayerType *player_ptr)
{
    PlayerDancer dancer(player_ptr);
    const auto audience = dancer.collect_audience();
    if (audience.empty()) {
        msg_print(_("喝采を送る観客がいない。", "There is no audience to applaud you."));
        return false;
    }

    const auto beat = dancer.get_beat();
    msg_print(_("観客から喝采を浴びた！", "Your audience bursts into applause!"));
    dancer.project_audience(audience, AttributeType::STUN, DancerBeat::calc_applause_stun_power(beat, PlayerLevel::get_instance().current()));
    (void)hp_player(player_ptr, DancerBeat::calc_applause_heal(beat, static_cast<int>(audience.size())));
    return true;
}

/*!
 * @brief 魅了: 拍を全て使い、観客を 1 体ずつ判定して友好的にする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (観客がいなければ false)
 */
bool captivate(PlayerType *player_ptr)
{
    PlayerDancer dancer(player_ptr);
    const auto audience = dancer.collect_audience();
    if (audience.empty()) {
        msg_print(_("魅了する観客がいない。", "There is no audience to captivate."));
        return false;
    }

    msg_print(_("観客を魅了する舞を舞った。", "You dance to captivate your audience."));
    auto &floor = *player_ptr->current_floor_ptr;
    const auto beat = dancer.get_beat();
    int captivated = 0;
    for (const auto m_idx : audience) {
        auto &monster = floor.m_list[m_idx];
        auto &monrace = monster.get_monrace();
        const auto is_unique = monrace.kind_flags.has(MonsterKindType::UNIQUE);
        const auto is_questor = monrace.misc_flags.has(MonsterMiscType::QUESTOR);
        // 既存の魅了 (common_saving_throw_charm()) と同じく、闘技場の相手と全耐性・ペットにならないモンスターには効かない。
        // 反感を持っていると、既存の魅了の魔法と同じく敵意を解けない
        const auto is_immune = floor.inside_arena || monrace.resistance_flags.has(MonsterResistanceType::RESIST_ALL) || monster.mflag2.has(MonsterConstantFlagType::NOPET) || has_aggravate(player_ptr);
        if (is_unique || is_questor || is_immune) {
            continue;
        }

        // 既存の魅了と同じく、混乱しないモンスターには魅了も効かない
        if (monrace.resistance_flags.has(MonsterResistanceType::NO_CONF)) {
            if (is_original_ap_and_seen(player_ptr, monster)) {
                monster.get_record().learn_resistance(MonsterResistanceType::NO_CONF);
            }

            continue;
        }

        if (randint0(100) >= DancerBeat::calc_charm_chance(beat, PlayerLevel::get_instance().current(), monrace.level)) {
            continue;
        }

        monster.set_friendly();
        const auto m_name = monster_desc(player_ptr, monster, 0);
        msg_print(_("{}は踊りに魅了され、敵意を失った。", "{} is captivated by your dance and no longer hostile."), str_upcase_first(m_name));
        captivated++;
    }

    if (captivated == 0) {
        msg_print(_("観客は誰も踊りに魅了されなかった。", "No one in the audience is captivated."));
    }

    return true;
}

/*!
 * @brief 輪舞: 拍を全て使い、使った拍の回数だけ隣の全ての敵を 1 回ずつ攻撃する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (隣に敵がいなければ false)
 */
bool rondo(PlayerType *player_ptr)
{
    PlayerDancer dancer(player_ptr);
    if (refuse_blocked_melee(player_ptr)) {
        return false;
    }

    if (refuse_with_poison_needle(player_ptr, _("輪舞", "Rondo"))) {
        return false;
    }

    if (!dancer.has_adjacent_enemy()) {
        msg_print(_("周りに敵がいない。", "There are no enemies around you."));
        return false;
    }

    msg_print(_("周りの敵の間を舞いながら斬り続けた！", "You whirl among the enemies around you, slashing again and again!"));
    const auto beat = dancer.get_beat();
    for (int round = 0; round < beat; round++) {
        if (dancer.attack_adjacent_enemies() == 0) {
            break;
        }
    }

    return true;
}

/*!
 * @brief 乱舞で飛び込む先を選ぶ
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos_target 相手の位置
 * @return 飛び込む先 (相手の隣のマスのうち、射線が通って着地できそうな、自分にいちばん近いマス。無ければ tl::nullopt)
 */
tl::optional<Pos2D> find_wild_dance_landing(PlayerType *player_ptr, const Pos2D &pos_target)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto p_pos = player_ptr->get_position();
    tl::optional<Pos2D> landing;
    for (const auto &dir : Direction::directions_8()) {
        const auto pos = pos_target + dir.vec();
        if (!looks_landable(player_ptr, pos) || !projectable(floor, p_pos, pos)) {
            continue;
        }

        if (!landing || (Grid::calc_distance(p_pos, pos) < Grid::calc_distance(p_pos, *landing))) {
            landing = pos;
        }
    }

    return landing;
}

/*!
 * @brief 乱舞で狙える観客を集める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param attacked この乱舞ですでに攻撃した観客
 * @return 狙える観客の番号・位置と飛び込む先の一覧 (隣にいる観客は飛び込まずに攻撃するので、飛び込む先は tl::nullopt)
 */
std::vector<std::tuple<short, Pos2D, tl::optional<Pos2D>>> collect_wild_dance_targets(PlayerType *player_ptr, const std::vector<short> &attacked)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto p_pos = player_ptr->get_position();
    std::vector<std::tuple<short, Pos2D, tl::optional<Pos2D>>> targets;
    for (const auto m_idx : PlayerDancer(player_ptr).collect_audience()) {
        // 同じ観客を何度も攻撃すると、少ない相手に一方的に攻撃を重ねられるので、1 体につき 1 回にする。
        // 斬鉄剣で斬れない女性は、攻撃が断られて枠をむだにするので狙わない
        if ((std::ranges::find(attacked, m_idx) != attacked.end()) || is_attack_refused_by_zantetsu(player_ptr, floor.m_list[m_idx])) {
            continue;
        }

        const auto m_pos = floor.m_list[m_idx].get_position();
        const auto distance = Grid::calc_distance(p_pos, m_pos);
        if (distance <= 1) {
            targets.emplace_back(m_idx, m_pos, tl::nullopt);
            continue;
        }

        // 反テレポートの間は飛び込めないので、隣の観客だけを狙う
        if (player_ptr->anti_tele || !projectable(floor, p_pos, m_pos)) {
            continue;
        }

        if (const auto landing = find_wild_dance_landing(player_ptr, m_pos)) {
            targets.emplace_back(m_idx, m_pos, landing);
        }
    }

    return targets;
}

/*!
 * @brief 乱舞: 拍を全て使い、使った拍の回数まで、ランダムに選んだまだ攻撃していない観客へ飛び込んで攻撃する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (狙える観客がいなければ false)
 */
bool wild_dance(PlayerType *player_ptr)
{
    PlayerDancer dancer(player_ptr);
    if (refuse_blocked_melee(player_ptr)) {
        return false;
    }

    if (refuse_with_poison_needle(player_ptr, _("乱舞", "Wild Dance"))) {
        return false;
    }

    const auto beat = dancer.get_beat();
    std::vector<short> attacked;
    auto targets = collect_wild_dance_targets(player_ptr, attacked);
    if (targets.empty()) {
        msg_print(_("飛び込める観客がいない。", "There is no audience member you can dash at."));
        return false;
    }

    msg_print(_("観客の間を乱れ舞った！", "You dance wildly through your audience!"));
    for (int round = 0; round < beat; round++) {
        // 1 回目は、断るかを決めたときに集めた相手を使う
        if (round > 0) {
            targets = collect_wild_dance_targets(player_ptr, attacked);
            if (targets.empty()) {
                break;
            }
        }

        const auto &[m_idx, pos_target, landing] = targets[randint0(targets.size())];
        if (landing) {
            if (!can_land_on(player_ptr, *landing)) {
                msg_print(_("飛び込もうとしたが、着地できずに乱舞が途切れた。", "You try to dash in, but cannot land, and your dance breaks off."));
                break;
            }

            teleport_player_to(player_ptr, landing->y, landing->x, TELEPORT_SPONTANEOUS);
            if (!player_ptr->is_located_at(*landing)) {
                break;
            }
        }

        // 攻撃を実行したときだけ、その観客を攻撃済みにして 1 枠と数える
        if (!try_cmd_attack(player_ptr, pos_target.y, pos_target.x, DANCER_FOOTWORK)) {
            break;
        }

        attacked.push_back(m_idx);
        if (player_ptr->is_dead || player_ptr->leaving) {
            break;
        }
    }

    return true;
}

/*!
 * @brief 終幕: 拍を全て使い、観客全てにダメージを与えて息切れする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (観客がいなければ false)
 */
bool finale(PlayerType *player_ptr)
{
    PlayerDancer dancer(player_ptr);
    const auto audience = dancer.collect_audience();
    if (audience.empty()) {
        msg_print(_("幕を下ろすには観客がいない。", "There is no audience for your finale."));
        return false;
    }

    msg_print(_("終幕の舞を舞い納めた！", "You perform the grand finale!"));
    dancer.project_audience(audience, AttributeType::MISSILE, DancerBeat::calc_finale_damage(dancer.get_beat(), PlayerLevel::get_instance().current()));
    dancer.start_breathless();
    return true;
}

/*!
 * @brief 決め技を使い、使えたら拍を 0 に戻す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param is_cast 技を使ったか
 * @return is_cast をそのまま返す
 */
bool finish(PlayerType *player_ptr, bool is_cast)
{
    if (is_cast) {
        PlayerDancer(player_ptr).reset_beat();
    }

    return is_cast;
}

/*!
 * @brief 舞の選択の一覧に出す舞
 */
struct DanceMenuEntry {
    DancerDanceType dance; //!< 舞
    int min_level; //!< 舞えるようになるレベル
    std::string_view info; //!< 一覧に出す効果の説明
    std::string_view detail; //!< 大文字で選んだときに出す詳しい説明
};

constexpr std::array<DanceMenuEntry, 6> DANCE_MENU = { {
    { DancerDanceType::LURE, 1, _("見ている敵が呪文などを控えて近づいてくる", "Lures watchers in to melee"),
        _("見ている敵が、拍に応じて呪文・射撃・ブレスを使わずに近づいてきやすくなる。ユニークやレベルの高い敵ほど乗りにくい。",
            "Watching enemies close in instead of casting spells, shooting or breathing, more often with more beat."
            " Uniques and higher-level enemies resist it more.") },
    { DancerDanceType::BEWILDER, 5, _("見ている敵を混乱させる", "Confuses watchers"),
        _("見ている敵を、拍に応じて混乱させる。", "Confuses watching enemies, more often with more beat.") },
    { DancerDanceType::DISCERN, 8, _("視線の通るモンスターを感知する", "Senses monsters in line of sight"),
        _("拍に応じた距離の視線の通るモンスターを、見えないものも含めて感知し続ける。",
            "Keeps sensing monsters in line of sight, including invisible ones, within a range that grows with beat.") },
    { DancerDanceType::INSPIRE, 12, _("加速し、視界のペットも加速させる", "Hastens you and pets in sight"),
        _("拍 2 につき加速 +1 (最大 +5) を得て、視界のペットも加速させる。", "Gains +1 speed per 2 beat (up to +5) and hastens pets in sight.") },
    { DancerDanceType::DAZZLE, 20, _("残像を強め、ボルトを逸らす", "Afterimage up, deflects bolts"),
        _("残像に惑わせやすくなり、自分を狙ったボルト・ビームが拍に応じて隣のマスへ逸れる。",
            "Makes your afterimage more convincing, and makes bolts and beams aimed at you go astray, more often with more beat.") },
    { DancerDanceType::BLADE, 40, _("移動するたびに隣の敵を攻撃する", "Strikes neighbors as you move"),
        _("移動するたびに、隣の全ての見えている敵を 1 回ずつ攻撃する。毒針では舞えない。",
            "Attacks every visible adjacent enemy once whenever you move. Cannot be performed with a poison needle.") },
} };

/*!
 * @brief 舞の選択の一覧を表示する
 * @param prompt 一覧の上に出す問い
 */
void display_dance_menu(std::string_view prompt)
{
    auto &pl = PlayerLevel::get_instance();
    const auto player_level = pl.current();
    prt("", 1, 0);
    prt(prompt, 1, 14);
    prt(_(" a) 舞をやめる", " a) Stop dancing"), 2, 20);
    for (const auto &[i, entry] : std::views::zip(std::views::iota(0), DANCE_MENU)) {
        if (player_level >= entry.min_level) {
            // 英語版の舞の名前は長いので、名前の欄を広げる
            constexpr auto name_width = _(14, 22);
            prt(fmt::format(" {:c}) {:<{}}  {}", I2A(i + 1), PlayerDancer::get_dance_name(entry.dance), name_width, entry.info), 3 + i, 20);
        }
    }
}

/*!
 * @brief 舞の選択の一覧の下に、舞の詳しい説明を出す
 * @param index 一覧の位置 (0 は「舞をやめる」)
 */
void show_dance_detail(int index)
{
    if ((index < 1) || (index > static_cast<int>(DANCE_MENU.size())) || (PlayerLevel::get_instance().current() < DANCE_MENU[index - 1].min_level)) {
        return;
    }

    for (int row = 10; row < 16; row++) {
        prt("", row, 20);
    }

    (void)display_wrap_around(DANCE_MENU[index - 1].detail, 58, 11, 21);
}

/*!
 * @brief 舞の選択の一覧から舞を選ばせる
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 選んだ舞 (やめるなら NONE、キャンセルしたら tl::nullopt)
 */
tl::optional<DancerDanceType> select_dance()
{
    constexpr auto prompt = _("どの舞を舞いますか？ (大文字で説明。切り替えや中止で拍が半分)", "Which dance? (A-Z: describe; switching or stopping halves beat) ");
    screen_save();
    display_dance_menu(prompt);
    while (true) {
        const auto choice = input_key_with_context(InputKind::COMMAND_CHAR, prompt);
        if (choice == ESCAPE) {
            screen_load();
            return tl::nullopt;
        }

        // 日本語の入力の 1 バイトは負の値になるので、unsigned char にしてから文字の種類を調べる
        const auto key = static_cast<unsigned char>(choice);
        if (!std::isalpha(key)) {
            continue;
        }

        const int index = A2I(static_cast<char>(std::tolower(key)));
        if (std::isupper(key)) {
            show_dance_detail(index);
            continue;
        }

        if (index == 0) {
            screen_load();
            return DancerDanceType::NONE;
        }

        if ((index <= static_cast<int>(DANCE_MENU.size())) && (PlayerLevel::get_instance().current() >= DANCE_MENU[index - 1].min_level)) {
            screen_load();
            return DANCE_MENU[index - 1].dance;
        }
    }
}

}

/*!
 * @brief 1 ターン分と違う行動力を使う技の、その行動力を返す
 * @param spell 技
 * @return 使う行動力 (1 ターン分なら nullopt)
 */
tl::optional<int> MindDancer::get_spell_energy(MindDancerType spell)
{
    switch (spell) {
    case MindDancerType::STAGE_MAKING:
        return DancerBeat::STAGE_MAKING_ENERGY;
    default:
        return tl::nullopt;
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
    case MindDancerType::PAS_DE_DEUX:
        return pas_de_deux(player_ptr);
    case MindDancerType::FAN_SLASH:
        return finish(player_ptr, fan_slash(player_ptr));
    case MindDancerType::STAGE_SURVEY:
        msg_print(_("舞台を下見した。", "You survey the stage around you."));
        map_area(player_ptr, DancerBeat::calc_survey_range(PlayerDancer(player_ptr).get_beat()));
        return finish(player_ptr, true);
    case MindDancerType::CALL_IN:
        call_in(player_ptr);
        return true;
    case MindDancerType::STAGE_MAKING:
        make_stage(player_ptr);
        return finish(player_ptr, true);
    case MindDancerType::LEAP:
        return finish(player_ptr, leap(player_ptr));
    case MindDancerType::SHADOW_STEP:
        return finish(player_ptr, shadow_step(player_ptr));
    case MindDancerType::APPLAUSE:
        return finish(player_ptr, applause(player_ptr));
    case MindDancerType::ROSE_TOSS:
        return finish(player_ptr, toss_rose(player_ptr));
    case MindDancerType::CHARM:
        return finish(player_ptr, captivate(player_ptr));
    case MindDancerType::RONDO:
        return finish(player_ptr, rondo(player_ptr));
    case MindDancerType::WILD_DANCE:
        return finish(player_ptr, wild_dance(player_ptr));
    case MindDancerType::FINALE:
        return finish(player_ptr, finale(player_ptr));
    default:
        return false;
    }
}

/*!
 * @brief レイシャルの「舞う」: 舞を選んで舞い始める、または舞をやめる
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 舞を変えたら true (キャンセルした、舞を変えなかったなら false)
 */
bool choose_dance(PlayerType *player_ptr)
{
    const auto dance = select_dance();
    if (!dance) {
        return false;
    }

    PlayerDancer dancer(player_ptr);
    if ((*dance == DancerDanceType::BLADE) && (dancer.get_dance() != DancerDanceType::BLADE) && refuse_with_poison_needle(player_ptr, _("剣の舞", "Dance of Blades"))) {
        return false;
    }

    return dancer.switch_dance(*dance);
}
