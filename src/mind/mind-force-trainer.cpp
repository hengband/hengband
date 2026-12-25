/*!
 * @file mind-force-trainer.cpp
 * @brief 練気術師の気の管理と練気術の処理
 */

#include "mind/mind-force-trainer.h"
#include "avatar/avatar.h"
#include "core/disturbance.h"
#include "effect/attribute-types.h"
#include "effect/spells-effect-util.h"
#include "floor/geometry.h"
#include "grid/grid.h"
#include "mind/mind-magic-resistance.h"
#include "mind/mind-numbers.h"
#include "monster-floor/monster-summon.h"
#include "monster-floor/place-monster-types.h"
#include "monster/monster-describer.h"
#include "monster/monster-status.h"
#include "monster/monster-update.h"
#include "monster/monster-util.h"
#include "pet/pet-util.h"
#include "player-base/player-class.h"
#include "player-info/equipment-info.h"
#include "player-info/force-trainer-data-type.h"
#include "player/player-damage.h"
#include "spell-kind/spells-launcher.h"
#include "spell-kind/spells-lite.h"
#include "spell/summon-types.h"
#include "status/temporary-resistance.h"
#include "status/timed-effect-setter.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "target/projection-path-calculator.h"
#include "target/target-checker.h"
#include "target/target-getter.h"
#include "target/target-setter.h"
#include "target/target-types.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include "world/world.h"

/*!
 * @brief 練気術師が「練気」で溜めた気の量を返す
 * @param player_ptr プレイヤーの参照ポインタ
 * @return 現在溜まっている気の量
 */
int32_t get_current_ki(PlayerType *player_ptr)
{
    auto data = PlayerClass(player_ptr).get_specific_data<force_trainer_data_type>();

    return data ? data->ki : 0;
}

/*!
 * @brief 練気術師において、気を溜める
 * @param player_ptr プレイヤーの参照ポインタ
 * @param is_reset TRUEなら気の量をkiにセットし、FALSEなら加減算を行う
 * @param ki 気の量
 */
void set_current_ki(PlayerType *player_ptr, bool is_reset, int32_t ki)
{
    auto data = PlayerClass(player_ptr).get_specific_data<force_trainer_data_type>();
    if (!data) {
        return;
    }

    if (is_reset) {
        data->ki = ki;
        return;
    }

    data->ki += ki;
}

bool clear_mind(PlayerType *player_ptr)
{
    if (total_friends) {
        msg_print(_("今はペットを操ることに集中していないと。", "Your pets demand all of your attention."));
        return false;
    }

    msg_print(_("少し頭がハッキリした。", "You feel your head clear a little."));

    player_ptr->csp += (3 + player_ptr->lev / 20);
    if (player_ptr->csp >= player_ptr->msp) {
        player_ptr->csp = player_ptr->msp;
        player_ptr->csp_frac = 0;
    }

    DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::MP);
    return true;
}

namespace {
/*!
 * @brief 光速移動が始まったときに徳を変える
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void start_lightspeed(PlayerType *player_ptr)
{
    chg_virtue(player_ptr, Virtue::PATIENCE, -1);
    chg_virtue(player_ptr, Virtue::DILIGENCE, 1);
}
}

/*!
 * @brief 光速移動の継続時間をセットする / Set "lightspeed", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 */
void set_lightspeed(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    if (AngbandWorld::get_instance().is_wild_mode()) {
        v = 0;
    }

    static constexpr TimedEffectSetting setting{
        .start_message = _("非常に素早く動けるようになった！", "You feel yourself moving extremely fast!"),
        .end_message = _("動きの素早さがなくなったようだ。", "You feel yourself slow down."),
        .on_start = start_lightspeed,
        .finish = finish_timed_effect_change_keeping_travel,
    };
    set_timed_effect(player_ptr, player_ptr->lightspeed, v, do_dec, setting);
}

/*!
 * @brief 一時的闘気のオーラの継続時間をセットする / Set "tim_sh_touki", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_tim_sh_force(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("体が闘気のオーラで覆われた。", "You are enveloped by an aura of the Force!"),
        .end_message = _("闘気が消えた。", "The aura of the Force disappeared."),
        .recalculation = {},
    };
    return set_timed_effect(player_ptr, player_ptr->tim_sh_touki, v, do_dec, setting);
}

/*!
 * @brief 衝波
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 方向の入力を取り消したらfalse、それ以外は命中しなくてもtrue
 * @details 離れたマスをターゲットにしたときも、ビームが当たるのは隣のマスだけなので、そこにいるモンスターを吹き飛ばす
 */
bool shock_power(PlayerType *player_ptr)
{
    auto boost = get_current_ki(player_ptr);
    if (heavy_armor(player_ptr)) {
        boost /= 2;
    }

    constexpr auto range = 1;
    project_length = range;
    const auto dir = get_aim_dir(player_ptr);
    if (!dir) {
        return false;
    }

    // ターゲットのモンスターをビームで倒すと位置が分からなくなるので、経路は撃つ前に求める
    const auto p_pos = player_ptr->get_position();
    auto &floor = *player_ptr->current_floor_ptr;
    const ProjectionPath path(floor, range, p_pos, dir.get_target_position(p_pos));
    PLAYER_LEVEL plev = player_ptr->lev;
    const auto dam = Dice::roll(8 + ((plev - 5) / 4) + boost / 12, 8);
    fire_beam(player_ptr, AttributeType::MISSILE, dir, dam);
    if (path.path_num() == 0) {
        return true;
    }

    auto pos = path.front();
    const auto vec = pos - p_pos;
    const auto &grid = floor.get_grid(pos);
    if (!grid.has_monster()) {
        return true;
    }

    auto pos_target = pos;
    const auto pos_origin = pos;
    const auto m_idx = grid.m_idx;
    auto &monster = floor.m_list[m_idx];
    const auto &monrace = monster.get_monrace();
    const auto m_name = monster_desc(player_ptr, monster, 0);

    const auto resistance_power = randint1(monrace.level * 3 / 2);
    if (resistance_power > randint0(dam / 2) + dam / 2) {
        msg_print(_("{}は飛ばされなかった。", "{} was not blown away."), str_upcase_first(m_name));
        return true;
    }

    for (auto i = 0; i < 5; i++) {
        pos += vec;
        if (floor.is_empty_at(pos) && (pos != p_pos)) {
            pos_target = pos;
        } else {
            break;
        }
    }

    if (pos_target == pos_origin) {
        return true;
    }

    msg_print(_("{}を吹き飛ばした！", "You blow {} away!"), m_name);
    monster.set_target(player_ptr->get_position());
    move_monster_to(player_ptr, monster, pos_target);

    return true;
}

/*!
 * @brief 練気術の発動
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param spell 発動する特殊技能のID
 * @return 方向や対象の選択を取り消したらfalse、それ以外はtrue
 * @details 技を使うと溜めた気は0に戻る。気を練って暴走しなかったときだけは溜めたままにする。
 */
bool cast_force_spell(PlayerType *player_ptr, MindForceTrainerType spell)
{
    PLAYER_LEVEL plev = player_ptr->lev;
    int boost = get_current_ki(player_ptr);
    if (heavy_armor(player_ptr)) {
        boost /= 2;
    }

    auto &dur = DeferredUpdateRequests::get_instance();
    switch (spell) {
    case MindForceTrainerType::SMALL_FORCE_BALL: {
        const auto dir = get_aim_dir(player_ptr);
        if (!dir) {
            return false;
        }

        fire_ball(player_ptr, AttributeType::MISSILE, dir, Dice::roll(3 + ((plev - 1) / 5) + boost / 12, 4), 0);
        break;
    }
    case MindForceTrainerType::FLASH_LIGHT:
        (void)lite_area(player_ptr, Dice::roll(2, (plev / 2)), (plev / 10) + 1);
        break;
    case MindForceTrainerType::FLYING_TECHNIQUE:
        set_tim_levitation(player_ptr, randint1(30) + 30 + boost / 5, false);
        break;
    case MindForceTrainerType::KAMEHAMEHA: {
        project_length = plev / 8 + 3;
        const auto dir = get_aim_dir(player_ptr);
        if (!dir) {
            return false;
        }

        fire_beam(player_ptr, AttributeType::MISSILE, dir, Dice::roll(5 + ((plev - 1) / 5) + boost / 10, 5));
        break;
    }
    case MindForceTrainerType::MAGIC_RESISTANCE:
        set_resist_magic(player_ptr, randint1(20) + 20 + boost / 5, false);
        break;
    case MindForceTrainerType::IMPROVE_FORCE:
        msg_print(_("気を練った。", "You improved the Force."));
        set_current_ki(player_ptr, false, 70 + plev);
        dur.set_flag(StatusRecalculatingFlag::BONUS);
        if (randint1(get_current_ki(player_ptr)) > (plev * 4 + 120)) {
            msg_print(_("気が暴走した！", "The Force exploded!"));
            fire_ball(player_ptr, AttributeType::MANA, Direction::self(), get_current_ki(player_ptr) / 2, 10);
            auto data = PlayerClass(player_ptr).get_specific_data<force_trainer_data_type>();
            take_hit(player_ptr, DAMAGE_LOSELIFE, data->ki / 2, _("気の暴走", "Explosion of the Force"));
        } else {
            return true;
        }

        break;
    case MindForceTrainerType::AURA_OF_FORCE:
        set_tim_sh_force(player_ptr, randint1(plev / 2) + 15 + boost / 7, false);
        break;
    case MindForceTrainerType::SHOCK_POWER:
        if (!shock_power(player_ptr)) {
            return false;
        }

        break;
    case MindForceTrainerType::LARGE_FORCE_BALL: {
        const auto dir = get_aim_dir(player_ptr);
        if (!dir) {
            return false;
        }

        fire_ball(player_ptr, AttributeType::MISSILE, dir, Dice::roll(10, 6) + plev * 3 / 2 + boost * 3 / 5, (plev < 30) ? 2 : 3);
        break;
    }
    case MindForceTrainerType::DISPEL_MAGIC: {
        const auto pos = target_set(player_ptr, TARGET_KILL).get_position();
        if (!pos) {
            return false;
        }

        const auto &floor = *player_ptr->current_floor_ptr;
        const auto &grid = floor.get_grid(*pos);
        const auto m_idx = grid.m_idx;
        const auto p_pos = player_ptr->get_position();
        const auto is_projectable = projectable(floor, p_pos, *pos);
        if ((m_idx == 0) || !grid.has_los() || !is_projectable) {
            break;
        }

        dispel_monster_status(player_ptr, m_idx);
        break;
    }
    case MindForceTrainerType::SUMMON_GHOST: {
        bool success = false;
        for (int i = 0; i < 1 + boost / 100; i++) {
            if (summon_specific(player_ptr, player_ptr->y, player_ptr->x, plev, SUMMON_PHANTOM, PM_FORCE_PET)) {
                success = true;
            }
        }

        if (success) {
            msg_print(_("御用でございますが、御主人様？", "'Your wish, master?'"));
        } else {
            msg_print(_("何も現れなかった。", "Nothing happens."));
        }

        break;
    }
    case MindForceTrainerType::EXPLODING_FLAME:
        fire_ball(player_ptr, AttributeType::FIRE, Direction::self(), 200 + (2 * plev) + boost * 2, 10);
        break;
    case MindForceTrainerType::SUPER_KAMEHAMEHA: {
        const auto dir = get_aim_dir(player_ptr);
        if (!dir) {
            return false;
        }

        fire_beam(player_ptr, AttributeType::MANA, dir, Dice::roll(10 + (plev / 2) + boost * 3 / 10, 15));
        break;
    }
    case MindForceTrainerType::LIGHT_SPEED:
        set_lightspeed(player_ptr, randint1(16) + 16 + boost / 20, false);
        break;
    default:
        msg_print(_("なに？", "Zap?"));
    }

    set_current_ki(player_ptr, true, 0);
    dur.set_flag(StatusRecalculatingFlag::BONUS);
    return true;
}
