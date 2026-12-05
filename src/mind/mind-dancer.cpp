/*!
 * @file mind-dancer.cpp
 * @brief 踊り子の技 (足さばき・舞・決め技) の処理
 */

#include "mind/mind-dancer.h"
#include "cmd-action/cmd-attack.h"
#include "combat/combat-options-type.h"
#include "effect/attribute-types.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "effect/spells-effect-util.h"
#include "floor/geometry.h"
#include "floor/pattern-walk.h"
#include "grid/grid.h"
#include "hpmp/hp-mp-processor.h"
#include "io/input-key-requester.h"
#include "mind/mind-numbers.h"
#include "monster/monster-describer.h"
#include "monster/monster-description-types.h"
#include "object/warning.h"
#include "player-base/player-dancer.h"
#include "player-info/dancer-beat-calculator.h"
#include "player-info/dancer-data-type.h"
#include "player/player-move.h"
#include "spell-kind/spells-floor.h"
#include "spell-kind/spells-launcher.h"
#include "spell-kind/spells-teleport.h"
#include "system/angband-system.h"
#include "system/enums/terrain/terrain-characteristics.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "system/terrain/terrain-definition.h"
#include "target/grid-selector.h"
#include "target/projection-path-calculator.h"
#include "target/target-getter.h"
#include "term/z-rand.h"
#include "util/string-processor.h"
#include "view/display-messages.h"

/*!
 * @brief 踊り子が足さばきで入れるマスかを返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 調べるマス
 * @return 入れるなら true
 */
static bool can_step_to(PlayerType *player_ptr, const Pos2D &pos)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    if (!floor.contains(pos, FloorBoundary::OUTER_WALL_EXCLUSIVE)) {
        return false;
    }

    // 見えている罠へは、歩くときのように解除を試みずに踏み込んでしまうので踏み出さない。
    // 店・建物・クエストの入口は、歩けば手番を使わずに入るのに、足さばきでは手番を使ってしまうので踏み出さない
    const auto &grid = floor.get_grid(pos);
    const auto &flags = grid.get_terrain().flags;
    const auto is_known_trap = flags.has(TerrainCharacteristics::DISARM) && !grid.mimic;
    const auto is_entrance = flags.has_any_of({ TerrainCharacteristics::STORE, TerrainCharacteristics::BLDG, TerrainCharacteristics::QUEST_ENTER });
    return !grid.has_monster() && !is_known_trap && !is_entrance && player_can_enter(player_ptr, grid.feat, 0);
}

/*!
 * @brief 足さばきを使えるかを確かめる
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 使えるなら true
 * @details 乗馬中は乗騎の動けない・怯え・朦朧などの確認を通らずに動いてしまうので、足さばきは使えない
 */
static bool can_use_footwork(PlayerType *player_ptr)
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
static bool is_warning_accepted(PlayerType *player_ptr, const Pos2D &pos)
{
    return !player_ptr->warning || process_warning(player_ptr, pos);
}

/*!
 * @brief 足さばきで動き、拍を溜める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 動く先
 * @param pos_prev 1 マス分の移動とみなしたときに直前にいたマス (向きの拍と残像の位置に使う)
 * @return 動けたら true
 */
static bool step_to(PlayerType *player_ptr, const Pos2D &pos, const Pos2D &pos_prev)
{
    if (!move_player_effect(player_ptr, pos.y, pos.x, MPE_FORGET_FLOW | MPE_HANDLE_STUFF | MPE_DONT_PICKUP)) {
        return false;
    }

    PlayerDancer(player_ptr).on_move(pos_prev, player_ptr->get_position());
    return true;
}

/*!
 * @brief 足さばきで 1 回だけ攻撃し、拍を溜める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 攻撃するマス
 * @return 攻撃できたら true (恐怖などで断られたら false)
 * @details do_cmd_attack() の戻り値は倒したかなので、攻撃したかどうかは前もって確かめる。
 * 断られたときも、理由のメッセージを出すために do_cmd_attack() を呼ぶ
 */
static bool attack_once(PlayerType *player_ptr, const Pos2D &pos)
{
    const auto is_blocked = PlayerDancer(player_ptr).is_melee_blocked();
    (void)do_cmd_attack(player_ptr, pos.y, pos.x, DANCER_SINGLE_BLOW);
    if (is_blocked) {
        return false;
    }

    PlayerDancer(player_ptr).gain_beat(1);
    return true;
}

/*!
 * @brief ステップ斬り: 1 マス動いてから隣のモンスターを 1 回攻撃する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
static bool step_slash(PlayerType *player_ptr)
{
    if (!can_use_footwork(player_ptr)) {
        return false;
    }

    const auto move_dir = get_direction(player_ptr);
    if (!move_dir.has_direction()) {
        return false;
    }

    const auto pos_to = player_ptr->get_neighbor(move_dir);
    if (!can_step_to(player_ptr, pos_to)) {
        msg_print(_("そこへは踏み出せない。", "You cannot step there."));
        return false;
    }

    if (!pattern_seq(player_ptr, pos_to) || !is_warning_accepted(player_ptr, pos_to)) {
        return false;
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

    (void)attack_once(player_ptr, pos_target);
    return true;
}

/*!
 * @brief すれ違い: 隣のモンスターを 1 回攻撃しながら、その向こう側のマスへすり抜ける
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
static bool pass_by(PlayerType *player_ptr)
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
    if (!player_ptr->current_floor_ptr->get_grid(pos_target).has_monster()) {
        msg_print(_("その方向にはモンスターはいません。", "You don't see any monster in this direction"));
        return false;
    }

    // 壁の中にいるモンスターの向こうへ抜けて、壁を通り抜けないようにする
    const auto pos_beyond = pos_target + dir.vec();
    const auto &target_feat = player_ptr->current_floor_ptr->get_grid(pos_target).feat;
    if (!player_can_enter(player_ptr, target_feat, 0) || !can_step_to(player_ptr, pos_beyond)) {
        msg_print(_("向こう側へはすり抜けられない。", "There is no room to slip past."));
        return false;
    }

    if (!pattern_seq(player_ptr, pos_beyond) || !is_warning_accepted(player_ptr, pos_beyond)) {
        return false;
    }

    // 恐怖などで攻撃を断られたら、相手の向こうへもすり抜けない
    if (!attack_once(player_ptr, pos_target) || player_ptr->is_dead || player_ptr->leaving || !player_ptr->is_located_at(pos_from) || !can_step_to(player_ptr, pos_beyond)) {
        return true;
    }

    // 2 マス動くが、すり抜けた相手のマスから 1 歩動いたものとして拍と残像を扱う
    (void)step_to(player_ptr, pos_beyond, pos_target);
    return true;
}

/*!
 * @brief 扇の一閃: 拍を全て使い、前方の扇形の範囲を斬る
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
static bool fan_slash(PlayerType *player_ptr)
{
    // 扇で斬り払うので遠くまでは届かない (射程はブレスの扇形の長さにも効く)
    project_length = dancer_beat::FAN_SLASH_RANGE;
    const auto dir = get_aim_dir(player_ptr);
    if (!dir) {
        project_length = 0;
        return false;
    }

    const auto damage = dancer_beat::calc_fan_slash_damage(PlayerDancer(player_ptr).get_beat(), player_ptr->lev);
    msg_print(_("扇を広げるように斬り払った！", "You sweep your blade in a wide fan!"));
    (void)fire_breath(player_ptr, AttributeType::MISSILE, dir, damage, dancer_beat::FAN_SLASH_RADIUS);
    return true;
}

/*!
 * @brief 舞台づくり: 拍を全て使い、周囲の壁を崩す
 * @param player_ptr プレイヤーへの参照ポインタ
 */
static void make_stage(PlayerType *player_ptr)
{
    msg_print(_("周囲を踏み鳴らして舞台を広げた。", "You stamp out a wider stage around you."));
    const auto p_pos = player_ptr->get_position();
    (void)project(player_ptr, 0, dancer_beat::STAGE_MAKING_RADIUS, p_pos.y, p_pos.x, 0, AttributeType::KILL_WALL, PROJECT_GRID | PROJECT_ITEM | PROJECT_HIDE);
}

/*!
 * @brief 跳躍や影踏みで狙える地点 (跳べる距離にあり、視線が通る) かを返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 跳ぶ先
 * @param distance 跳べる距離
 * @return 狙えるなら true
 */
static bool is_in_leap_range(PlayerType *player_ptr, const Pos2D &pos, int distance)
{
    const auto p_pos = player_ptr->get_position();
    return (Grid::calc_distance(p_pos, pos) <= distance) && projectable(*player_ptr->current_floor_ptr, p_pos, pos);
}

/*!
 * @brief 跳ぶ先に着地できるかを返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 跳ぶ先
 * @return 着地できるなら true
 * @details 未発見の罠や見えないモンスターでも着地できないので、着地できなくても技を使ったことにする。
 * 手番も拍も使わずに何度でも試せると、それらの位置を探れてしまう
 */
static bool can_land_on(PlayerType *player_ptr, const Pos2D &pos)
{
    return cave_player_teleportable_bold(player_ptr, pos.y, pos.x, TELEPORT_SPONTANEOUS);
}

/*!
 * @brief 跳躍: 拍を全て使い、見えている地点へ跳ぶ
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
static bool leap(PlayerType *player_ptr)
{
    const auto pos = point_target(player_ptr);
    if (!pos) {
        return false;
    }

    if (!is_in_leap_range(player_ptr, *pos, dancer_beat::calc_leap_distance(PlayerDancer(player_ptr).get_beat()))) {
        msg_print(_("そこへは跳べない。", "You cannot leap there."));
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
static Pos2D get_aimed_position(PlayerType *player_ptr, const Direction &dir)
{
    const auto p_pos = player_ptr->get_position();
    if (dir.is_targetting()) {
        return dir.get_target_position(p_pos);
    }

    const auto &floor = *player_ptr->current_floor_ptr;
    const auto range = AngbandSystem::get_instance().get_max_range();
    const ProjectionPath path(floor, range, p_pos, dir.get_target_position(p_pos, range));
    for (const auto &pos : path) {
        if (is_visible_enemy_at(floor, pos)) {
            return pos;
        }
    }

    return dir.get_target_position(p_pos);
}

/*!
 * @brief 影踏み: 拍を全て使い、モンスターの向こう側へ回り込んで会心の攻撃をする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
static bool shadow_step(PlayerType *player_ptr)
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
    if ((pos_target == p_pos) || !is_visible_enemy_at(floor, pos_target)) {
        msg_print(_("その方向には敵がいない。", "You don't see any enemy in this direction."));
        return false;
    }

    if (PlayerDancer(player_ptr).is_melee_blocked()) {
        msg_print(_("今は攻撃できない。", "You cannot attack now."));
        return false;
    }

    const auto diff = pos_target - p_pos;
    const auto pos_beyond = pos_target + Pos2DVec((diff.y > 0) - (diff.y < 0), (diff.x > 0) - (diff.x < 0));
    const auto distance = dancer_beat::calc_leap_distance(PlayerDancer(player_ptr).get_beat()) + 1;
    if (!is_in_leap_range(player_ptr, pos_beyond, distance)) {
        msg_print(_("向こう側へは回り込めない。", "You cannot slip behind it."));
        return false;
    }

    if (!can_land_on(player_ptr, pos_beyond)) {
        msg_print(_("回り込もうとしたが、向こう側に着地できなかった。", "You try to slip behind it, but cannot land there."));
        return true;
    }

    if (player_ptr->anti_tele) {
        msg_print(_("不思議な力が影踏みを防いだ！", "A mysterious force prevents you from slipping behind it!"));
        return true;
    }

    teleport_player_to(player_ptr, pos_beyond.y, pos_beyond.x, TELEPORT_SPONTANEOUS);
    if (player_ptr->is_located_at(pos_beyond) && floor.get_grid(pos_target).has_monster()) {
        (void)do_cmd_attack(player_ptr, pos_target.y, pos_target.x, DANCER_SHADOW_STEP);
    }

    return true;
}

/*!
 * @brief 喝采: 拍を全て使い、観客を朦朧とさせて HP を回復する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (観客がいなければ false)
 */
static bool applause(PlayerType *player_ptr)
{
    PlayerDancer dancer(player_ptr);
    const auto audience = dancer.collect_audience();
    if (audience.empty()) {
        msg_print(_("喝采を送る観客がいない。", "There is no audience to applaud you."));
        return false;
    }

    const auto beat = dancer.get_beat();
    msg_print(_("観客から喝采を浴びた！", "Your audience bursts into applause!"));
    dancer.project_audience(audience, AttributeType::STUN, dancer_beat::calc_applause_stun_power(beat, player_ptr->lev));
    (void)hp_player(player_ptr, dancer_beat::calc_applause_heal(beat, static_cast<int>(audience.size())));
    return true;
}

/*!
 * @brief 魅了: 拍を全て使い、見ている敵 1 体を友好的にする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (キャンセルしたら false)
 */
static bool captivate(PlayerType *player_ptr)
{
    const auto dir = get_aim_dir(player_ptr);
    if (!dir) {
        return false;
    }

    const auto pos_target = get_aimed_position(player_ptr, dir);
    auto &floor = *player_ptr->current_floor_ptr;
    const auto m_idx = floor.contains(pos_target, FloorBoundary::OUTER_WALL_EXCLUSIVE) ? floor.get_grid(pos_target).m_idx : 0;
    if ((m_idx == 0) || !PlayerDancer(player_ptr).is_audience(floor.m_list[m_idx])) {
        msg_print(_("そこには見ている敵がいない。", "There is no watching enemy there."));
        return false;
    }

    auto &monster = floor.m_list[m_idx];
    const auto &monrace = monster.get_monrace();
    const auto m_name = monster_desc(player_ptr, monster, 0);
    const auto is_unique = monrace.kind_flags.has(MonsterKindType::UNIQUE);
    const auto is_questor = monrace.misc_flags.has(MonsterMiscType::QUESTOR);
    // 既存の魅了 (common_saving_throw_charm()) と同じく、闘技場の相手と全耐性・ペットにならないモンスターには効かない
    const auto is_immune = floor.inside_arena || monrace.resistance_flags.has(MonsterResistanceType::RESIST_ALL) || monster.mflag2.has(MonsterConstantFlagType::NOPET);
    const auto chance = dancer_beat::calc_charm_chance(PlayerDancer(player_ptr).get_beat(), player_ptr->lev, monrace.level);
    if (is_unique || is_questor || is_immune || (randint0(100) >= chance)) {
        msg_print(_("{}は踊りに見向きもしない。", "{} is unmoved by your dance."), str_upcase_first(m_name));
        return true;
    }

    monster.set_friendly();
    msg_print(_("{}は踊りに魅了され、敵意を失った。", "{} is captivated by your dance and no longer hostile."), str_upcase_first(m_name));
    return true;
}

/*!
 * @brief 輪舞: 拍を全て使い、使った拍の回数だけ隣の全ての敵を 1 回ずつ攻撃する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (隣に敵がいなければ false)
 */
static bool rondo(PlayerType *player_ptr)
{
    PlayerDancer dancer(player_ptr);
    // 恐怖などで攻撃できないときは、手番も拍も使わずに断る (do_cmd_attack() は断る前に手番を使う)
    if (dancer.is_melee_blocked()) {
        msg_print(_("今は攻撃できない。", "You cannot attack now."));
        return false;
    }

    if (!dancer.has_adjacent_enemy()) {
        msg_print(_("周りに敵がいない。", "There are no enemies around you."));
        return false;
    }

    msg_print(_("周りの敵の間を舞いながら斬り続けた！", "You whirl among the enemies around you, slashing again and again!"));
    const auto beat = dancer.get_beat();
    for (auto round = 0; round < beat; round++) {
        if (dancer.attack_adjacent_enemies() == 0) {
            break;
        }
    }

    return true;
}

/*!
 * @brief 終幕: 拍を全て使い、観客全てにダメージを与える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 技を使ったら true (観客がいなければ false)
 */
static bool finale(PlayerType *player_ptr)
{
    PlayerDancer dancer(player_ptr);
    const auto audience = dancer.collect_audience();
    if (audience.empty()) {
        msg_print(_("幕を下ろすには観客がいない。", "There is no audience for your finale."));
        return false;
    }

    msg_print(_("終幕の舞を舞い納めた！", "You perform the grand finale!"));
    dancer.project_audience(audience, AttributeType::MISSILE, dancer_beat::calc_finale_damage(dancer.get_beat(), player_ptr->lev));
    return true;
}

/*!
 * @brief 決め技を使い、使えたら拍を 0 に戻す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param is_cast 技を使ったか
 * @return is_cast をそのまま返す
 */
static bool finish(PlayerType *player_ptr, bool is_cast)
{
    if (is_cast) {
        PlayerDancer(player_ptr).reset_beat();
    }

    return is_cast;
}

/*!
 * @brief 舞の技に対応する舞を返す
 * @param spell 舞の技
 * @return 舞の種類
 */
static DancerDanceType to_dance(MindDancerType spell)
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

/*!
 * @brief 1 ターン分と違う行動力を使う技の、その行動力を返す
 * @param spell 技
 * @return 使う行動力 (1 ターン分なら nullopt)
 */
tl::optional<int> get_dancer_spell_energy(MindDancerType spell)
{
    switch (spell) {
    case MindDancerType::STAGE_MAKING:
        return dancer_beat::STAGE_MAKING_ENERGY;
    case MindDancerType::FINALE:
        return dancer_beat::FINALE_ENERGY;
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
    case MindDancerType::LURE:
    case MindDancerType::BEWILDER:
    case MindDancerType::DISCERN:
    case MindDancerType::INSPIRE:
    case MindDancerType::DAZZLE:
    case MindDancerType::BLADE:
        PlayerDancer(player_ptr).switch_dance(to_dance(spell));
        return true;
    case MindDancerType::FAN_SLASH:
        return finish(player_ptr, fan_slash(player_ptr));
    case MindDancerType::STAGE_SURVEY:
        msg_print(_("舞台を下見した。", "You survey the stage around you."));
        map_area(player_ptr, dancer_beat::calc_survey_range(PlayerDancer(player_ptr).get_beat()));
        return finish(player_ptr, true);
    case MindDancerType::STAGE_MAKING:
        make_stage(player_ptr);
        return finish(player_ptr, true);
    case MindDancerType::LEAP:
        return finish(player_ptr, leap(player_ptr));
    case MindDancerType::SHADOW_STEP:
        return finish(player_ptr, shadow_step(player_ptr));
    case MindDancerType::APPLAUSE:
        return finish(player_ptr, applause(player_ptr));
    case MindDancerType::CHARM:
        return finish(player_ptr, captivate(player_ptr));
    case MindDancerType::RONDO:
        return finish(player_ptr, rondo(player_ptr));
    case MindDancerType::FINALE:
        return finish(player_ptr, finale(player_ptr));
    default:
        return false;
    }
}
