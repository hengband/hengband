/*!
 * @file mind-mirror-master.cpp
 * @brief 鏡使いの鏡魔法コマンド処理
 * @todo 作りかけの部分複数あり
 */

#include "mind/mind-mirror-master.h"
#include "effect/attribute-types.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-feature.h"
#include "effect/effect-item.h"
#include "effect/effect-monster.h"
#include "effect/effect-processor.h"
#include "effect/spells-effect-util.h"
#include "game-option/special-options.h"
#include "grid/grid.h"
#include "io/cursor.h"
#include "io/screen-util.h"
#include "mind/mind-magic-resistance.h"
#include "mind/mind-numbers.h"
#include "pet/pet-util.h"
#include "spell-class/spells-mirror-master.h"
#include "spell-kind/spells-detection.h"
#include "spell-kind/spells-floor.h"
#include "spell-kind/spells-launcher.h"
#include "spell-kind/spells-lite.h"
#include "spell-kind/spells-sight.h"
#include "spell-kind/spells-teleport.h"
#include "spell-kind/spells-world.h"
#include "status/body-improvement.h"
#include "status/buff-setter.h"
#include "status/sight-setter.h"
#include "status/timed-effect-setter.h"
#include "system/angband-system.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/player-type-definition.h"
#include "target/grid-selector.h"
#include "target/projection-path-calculator.h"
#include "target/target-getter.h"
#include "timed-effect/timed-effects.h"
#include "util/point-2d.h"
#include "util/triangle.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <algorithm>
#include <ranges>
#include <vector>

/*
 * @brief Multishadow effects is determined by turn
 */
bool check_multishadow(PlayerType *player_ptr)
{
    return (player_ptr->multishadow != 0) && ((AngbandWorld::get_instance().game_turn & 1) != 0);
}

namespace {
/*!
 * @brief 「封魔結界」の頂点にできる鏡の座標を集める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return プレイヤーの足元を除く、視線と射線が通る射程内の鏡の座標
 */
std::vector<Pos2D> collect_binding_field_mirrors(PlayerType *player_ptr)
{
    const auto max_range = AngbandSystem::get_instance().get_max_range();
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto p_pos = player_ptr->get_position();
    std::vector<Pos2D> mirrors;
    for (const auto &pos : floor.get_area()) {
        const auto &grid = floor.get_grid(pos);
        if (!grid.is_mirror()) {
            continue;
        }

        const auto dist = Grid::calc_distance(p_pos, pos);
        if ((dist == 0) || (dist > max_range) || !grid.has_los() || !projectable(floor, p_pos, pos)) {
            continue;
        }

        mirrors.push_back(pos);
    }

    return mirrors;
}

/*!
 * @brief 「封魔結界」の領域の 1 マスを描画する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 描画する座標
 */
void draw_binding_field(PlayerType *player_ptr, const Pos2D &pos)
{
    if (player_ptr->effects()->blindness().is_active() || !panel_contains(pos)) {
        return;
    }

    print_bolt_pict(player_ptr, pos, pos, AttributeType::MANA);
    move_cursor_relative(pos.y, pos.x);
    term_fresh();
    term_request(TerminalRequest::DELAY, delay_factor);
}
}

/*!
 * @brief 鏡魔法「封魔結界」の効果処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param dam ダメージ量
 * @return 効果があったらTRUEを返す
 * @details
 * 2 つの鏡とプレイヤーを頂点とする三角形の領域に、地形・アイテム・モンスターの順で効果を及ぼす。
 * 先に及ぼした効果で射線が変わり得るので、射線は効果ごとに判定し直す。
 */
bool binding_field(PlayerType *player_ptr, int dam)
{
    /* Default target of monsterspell is player */
    monster_target_y = player_ptr->y;
    monster_target_x = player_ptr->x;

    const auto mirrors = collect_binding_field_mirrors(player_ptr);
    if (mirrors.size() < 2) {
        return false;
    }

    const auto pos_mirror1 = rand_choice(mirrors);
    auto pos_mirror2 = rand_choice(mirrors);
    while (pos_mirror1 == pos_mirror2) {
        pos_mirror2 = rand_choice(mirrors);
    }

    const auto p_pos = player_ptr->get_position();
    const Triangle triangle(pos_mirror1, pos_mirror2, p_pos);
    if (triangle.is_degenerate()) {
        return false;
    }

    const auto &floor = *player_ptr->current_floor_ptr;
    const auto area = triangle.get_bounding_area();
    const auto is_affected = std::views::filter([&](const Pos2D &pos) {
        return triangle.contains(pos) && floor.has_los_at(pos) && projectable(floor, p_pos, pos);
    });
    for (const auto &pos : area | is_affected) {
        draw_binding_field(player_ptr, pos);
    }

    for (const auto &pos : area | is_affected) {
        (void)affect_feature(player_ptr, 0, 0, pos.y, pos.x, dam, AttributeType::MANA);
    }

    for (const auto &pos : area | is_affected) {
        (void)affect_item(player_ptr, 0, 0, pos.y, pos.x, dam, AttributeType::MANA);
    }

    constexpr auto flags = PROJECT_GRID | PROJECT_ITEM | PROJECT_KILL | PROJECT_JUMP;
    for (const auto &pos : area | is_affected) {
        (void)affect_monster(player_ptr, 0, 0, pos.y, pos.x, dam, AttributeType::MANA, flags, true);
    }

    if (one_in_(7)) {
        msg_print(_("鏡が結界に耐えきれず、壊れてしまった。", "The field broke a mirror"));
        SpellsMirrorMaster(player_ptr).remove_mirror(pos_mirror1.y, pos_mirror1.x);
    }

    return true;
}

/*!
 * 幻惑の光 @ 鏡使いだけでなく混沌の戦士も使える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 常にTRUE
 */
bool confusing_light(PlayerType *player_ptr)
{
    const auto player_level = PlayerLevel::get_instance().current();
    msg_print(_("辺りを睨んだ...", "You glare at nearby monsters..."));
    slow_monsters(player_ptr, player_level);
    stun_monsters(player_ptr, player_level * 4);
    confuse_monsters(player_ptr, player_level * 4);
    turn_monsters(player_ptr, player_level * 4);
    stasis_monsters(player_ptr, player_level * 4);
    return true;
}

/*
 * Set "multishadow", notice observable changes
 */
bool set_multishadow(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("あなたの周りに幻影が生まれた。", "Your Shadow enveloped you."),
        .end_message = _("幻影が消えた。", "Your Shadow disappears."),
    };
    return set_timed_effect(player_ptr, player_ptr->multishadow, v, do_dec, setting);
}

/*!
 * @brief 一時的破片のオーラの継続時間をセットする / Set "dustrobe", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_dustrobe(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("体が鏡のオーラで覆われた。", "You are enveloped by mirror shards."),
        .end_message = _("鏡のオーラが消えた。", "The mirror shards disappear."),
    };
    return set_timed_effect(player_ptr, player_ptr->dustrobe, v, do_dec, setting);
}

/*!
 * @brief 現在フロアに存在している鏡の数を数える / calculate mirrors
 * @return 鏡の枚数
 */
static int number_of_mirrors(const FloorType &floor)
{
    const auto has_mirror = [&](const Pos2D &pos) { return floor.get_grid(pos).is_mirror(); };
    return std::ranges::count_if(floor.get_area(), has_mirror);
}

/*!
 * @brief 鏡魔法の発動 /
 * do_cmd_cast calls this function if the player's class is 'Mirror magic'.
 * @param spell 発動する特殊技能のID
 * @return 処理を実行したらTRUE、キャンセルした場合FALSEを返す。
 */
bool cast_mirror_spell(PlayerType *player_ptr, MindMirrorMasterType spell)
{
    const auto plev = PlayerLevel::get_instance().current();
    int tmp;
    TIME_EFFECT t;
    const auto &grid = player_ptr->current_floor_ptr->grid_array[player_ptr->y][player_ptr->x];
    switch (spell) {
    case MindMirrorMasterType::MIRROR_SEEING:
        tmp = grid.is_mirror() ? 4 : 0;
        if (plev + tmp > 4) {
            detect_monsters_normal(player_ptr, DETECT_RAD_DEFAULT);
        }
        if (plev + tmp > 18) {
            detect_monsters_invis(player_ptr, DETECT_RAD_DEFAULT);
        }
        if (plev + tmp > 28) {
            set_tim_esp(player_ptr, (TIME_EFFECT)plev, false);
        }
        if (plev + tmp > 38) {
            map_area(player_ptr, DETECT_RAD_MAP);
        }
        if (tmp == 0 && plev < 5) {
            msg_print(_("鏡がなくて集中できなかった！", "You need a mirror to concentrate!"));
        }
        break;
    case MindMirrorMasterType::MAKE_MIRROR:
        if (number_of_mirrors(*player_ptr->current_floor_ptr) < 4 + plev / 10) {
            const auto error = SpellsMirrorMaster(player_ptr).place_mirror();
            if (error) {
                msg_print(*error);
            }
        } else {
            msg_print(_("これ以上鏡は制御できない！", "There are too many mirrors to control!"));
        }

        break;
    case MindMirrorMasterType::DRIP_LIGHT: {
        const auto dir = get_aim_dir(player_ptr);
        if (!dir) {
            return false;
        }

        if (plev > 9 && grid.is_mirror()) {
            fire_beam(player_ptr, AttributeType::LITE, dir, Dice::roll(3 + ((plev - 1) / 5), 4));
        } else {
            fire_bolt(player_ptr, AttributeType::LITE, dir, Dice::roll(3 + ((plev - 1) / 5), 4));
        }

        break;
    }
    case MindMirrorMasterType::WRAPPED_MIRROR:
        teleport_player(player_ptr, 10, TELEPORT_SPONTANEOUS);
        break;
    case MindMirrorMasterType::MIRROR_LIGHT:
        (void)lite_area(player_ptr, Dice::roll(2, (plev / 2)), (plev / 10) + 1);
        break;
    case MindMirrorMasterType::WANDERING_MIRROR:
        teleport_player(player_ptr, plev * 5, TELEPORT_SPONTANEOUS);
        break;
    case MindMirrorMasterType::ROBE_DUST:
        set_dustrobe(player_ptr, 20 + randint1(20), false);
        break;
    case MindMirrorMasterType::BANISHING_MIRROR: {
        const auto dir = get_aim_dir(player_ptr);
        if (!dir) {
            return false;
        }

        (void)fire_beam(player_ptr, AttributeType::AWAY_ALL, dir, plev);
        break;
    }
    case MindMirrorMasterType::MIRROR_CRASHING: {
        const auto dir = get_aim_dir(player_ptr);
        if (!dir) {
            return false;
        }

        fire_ball(player_ptr, AttributeType::SHARDS, dir, Dice::roll(8 + ((plev - 5) / 4), 8), (plev > 20 ? (plev - 20) / 8 + 1 : 0));
        break;
    }
    case MindMirrorMasterType::SLEEPING_MIRROR:
        for (const auto &pos : player_ptr->current_floor_ptr->get_area()) {
            if (player_ptr->current_floor_ptr->get_grid(pos).is_mirror()) {
                project(player_ptr, 0, 2, pos.y, pos.x, (int)plev, AttributeType::OLD_SLEEP,
                    (PROJECT_GRID | PROJECT_ITEM | PROJECT_KILL | PROJECT_JUMP | PROJECT_NO_HANGEKI));
            }
        }

        break;
    case MindMirrorMasterType::SEEKER_RAY: {
        const auto dir = get_aim_dir(player_ptr);
        if (!dir) {
            return false;
        }

        SpellsMirrorMaster(player_ptr).seeker_ray(dir, Dice::roll(11 + (plev - 5) / 4, 8));
        break;
    }
    case MindMirrorMasterType::SEALING_MIRROR:
        SpellsMirrorMaster(player_ptr).seal_of_mirror(plev * 4 + 100);
        break;
    case MindMirrorMasterType::WATER_SHIELD:
        t = 20 + randint1(20);
        set_shield(player_ptr, t, false);
        if (plev > 31) {
            set_tim_reflect(player_ptr, t, false);
        }

        if (plev > 39) {
            set_resist_magic(player_ptr, t, false);
        }

        break;
    case MindMirrorMasterType::SUPER_RAY: {
        const auto dir = get_aim_dir(player_ptr);
        if (!dir) {
            return false;
        }

        SpellsMirrorMaster(player_ptr).super_ray(dir, 150 + randint1(2 * plev));
        break;
    }
    case MindMirrorMasterType::ILLUSION_LIGHT:
        tmp = grid.is_mirror() ? 4 : 3;
        slow_monsters(player_ptr, plev);
        stun_monsters(player_ptr, plev * tmp * 2);
        confuse_monsters(player_ptr, plev * tmp);
        turn_monsters(player_ptr, plev * tmp);
        stasis_monsters(player_ptr, plev * tmp);
        break;
    case MindMirrorMasterType::MIRROR_SHIFT:
        if (!grid.is_mirror()) {
            msg_print(_("鏡の国の場所がわからない！", "You cannot find out where the mirror is!"));
            break;
        }

        reserve_alter_reality(player_ptr, randint0(21) + 15);
        break;
    case MindMirrorMasterType::MIRROR_TUNNEL:
        msg_print(_("鏡の世界を通り抜け…  ", "You try to enter the mirror..."));
        return SpellsMirrorMaster(player_ptr).mirror_tunnel();
    case MindMirrorMasterType::RECALL_MIRROR:
        return recall_player(player_ptr, randint0(21) + 15);
    case MindMirrorMasterType::MULTI_SHADOW:
        set_multishadow(player_ptr, 6 + randint1(6), false);
        break;
    case MindMirrorMasterType::BINDING_FIELD:
        if (!binding_field(player_ptr, plev * 11 + 5)) {
            msg_print(_("適当な鏡を選べなかった！", "You were not able to choose suitable mirrors!"));
        }

        break;
    case MindMirrorMasterType::RUFFNOR_MIRROR:
        (void)set_invuln(player_ptr, randint1(4) + 4, false);
        break;
    default:
        msg_print(_("なに？", "Zap?"));
        break;
    }

    return true;
}
