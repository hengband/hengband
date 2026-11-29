/*!
 * @brief 破邪魔法処理
 * @date 2020/06/05
 * @author Hourier
 */

#include "spell-realm/spells-crusade.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "player-info/race-info.h"
#include "spell-kind/spells-detection.h"
#include "spell-kind/spells-floor.h"
#include "spell-kind/spells-sight.h"
#include "spell/range-calc.h"
#include "status/timed-effect-setter.h"
#include "system/enums/terrain/terrain-characteristics.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/player-type-definition.h"
#include "target/target-checker.h"
#include "target/target-getter.h"
#include <cmath>

/*!
 * @brief 一時的聖なるのオーラの継続時間をセットする / Set "tim_sh_holy", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_tim_sh_holy(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("体が聖なるオーラで覆われた。", "You are enveloped by a holy aura!"),
        .end_message = _("聖なるオーラが消えた。", "The holy aura disappeared."),
    };
    return set_timed_effect(player_ptr, player_ptr->tim_sh_holy, v, do_dec, setting);
}

/*!
 * @brief 目には目をの残り時間をセットする / Set "tim_eyeeye", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す
 * @details 呪術領域でも使えるが、汎用性と行数の兼ね合いを考えて破邪側に入れた
 */
bool set_tim_eyeeye(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("法の守り手になった気がした！", "You feel like a keeper of commandments!"),
        .end_message = _("懲罰を執行することができなくなった。", "You lost your aura of retribution."),
    };
    return set_timed_effect(player_ptr, player_ptr->tim_eyeeye, v, do_dec, setting);
}

void check_emission(PlayerType *player_ptr)
{
    if (player_ptr->tim_emission > 0) {
        if (player_ptr->lev > 29) {
            map_area(player_ptr, player_ptr->cur_lite);
        }
        if (player_ptr->lev > 24) {
            detect_traps(player_ptr, player_ptr->cur_lite, true, DetectionNotice::NEW_ONLY);
        }
        if (player_ptr->lev > 19) {
            detect_monsters_evil(player_ptr, player_ptr->cur_lite, DetectionNotice::NEW_ONLY);
        }
    }
}

void check_demigod(PlayerType *player_ptr)
{
    if (player_ptr->mimic_form == MimicKindType::DEMIGOD) {
        const Dice dice(1, player_ptr->lev * 4);

        dispel_evil(player_ptr, dice.roll());
    }
}

bool has_slay_demon_from_exorcism(const PlayerType *player_ptr)
{
    if (player_ptr->tim_exorcism > 0) {
        if (player_ptr->lev < THRESHOLD_KILL_FROM_EXORCISM) {
            return true;
        }
    }
    return false;
}

bool has_kill_demon_from_exorcism(const PlayerType *player_ptr)
{
    if (player_ptr->tim_exorcism > 0) {
        if (player_ptr->lev >= THRESHOLD_KILL_FROM_EXORCISM) {
            return true;
        }
    }
    return false;
}

bool has_slay_undead_from_exorcism(const PlayerType *player_ptr)
{
    if (player_ptr->tim_exorcism > 0) {
        if (player_ptr->lev < THRESHOLD_KILL_FROM_EXORCISM) {
            return true;
        }
    }
    return false;
}

bool has_kill_undead_from_exorcism(const PlayerType *player_ptr)
{
    if (player_ptr->tim_exorcism > 0) {
        if (player_ptr->lev >= THRESHOLD_KILL_FROM_EXORCISM) {
            return true;
        }
    }
    return false;
}
