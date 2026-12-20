/*!
 * @file body-improvement.cpp
 * @date 2026/12/20
 * @author Slimebreath6078
 * @brief 肉体を強化する時限効果を設定する処理の実装
 */

#include "status/body-improvement.h"
#include "avatar/avatar.h"
#include "core/speed-table.h"
#include "core/window-redrawer.h"
#include "player/player-status.h"
#include "realm/realm-song-numbers.h"
#include "spell-realm/spells-song.h"
#include "status/timed-effect-setter.h"
#include "system/deferred-update-requests.h"
#include "system/player-type-definition.h"
#include "timed-effect/timed-effects.h"

BodyImprovement::BodyImprovement(PlayerType *player_ptr)
    : player_ptr(player_ptr)
{
}

bool BodyImprovement::has_effect() const
{
    return this->is_affected;
}

void BodyImprovement::mod_protection(short v, bool is_decrease)
{
    this->set_protection(this->player_ptr->effects()->protection().current() + v, is_decrease);
}

namespace {
/*!
 * @brief 無敵が始まったときに徳を変え、モンスターの表示を更新する
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void start_invuln(PlayerType *player_ptr)
{
    chg_virtue(player_ptr, Virtue::UNLIFE, -2);
    chg_virtue(player_ptr, Virtue::HONOUR, -2);
    chg_virtue(player_ptr, Virtue::SACRIFICE, -3);
    chg_virtue(player_ptr, Virtue::VALOUR, -5);
    DeferredUpdateRequests::get_instance().request_monster_update_and_map_redrawing();
}

/*!
 * @brief 無敵が終わったときにモンスターの表示を更新し、行動を遅らせる
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void end_invuln(PlayerType *player_ptr)
{
    DeferredUpdateRequests::get_instance().request_monster_update_and_map_redrawing();
    player_ptr->energy_need += ENERGY_NEED();
}
}

/*!
 * @brief 対邪悪結界の継続時間をセットする
 * @param v 継続時間
 * @param is_decrease ターン経過による減少か魔力消去の場合のみtrue
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
void BodyImprovement::set_protection(short v, bool is_decrease)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("邪悪なる存在から守られているような感じがする！", "You feel safe from evil!"),
        .end_message = _("邪悪なる存在から守られている感じがなくなった。", "You no longer feel safe from evil."),
        .recalculation = {},
    };
    this->is_affected = set_timed_effect(this->player_ptr, this->player_ptr->effects()->protection(), v, is_decrease, setting);
}

/*!
 * @brief 無敵状態の継続時間をセットする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param v 継続時間
 * @param do_dec 効果が続いているときに、今より短い継続時間でも上書きするか (ターン経過による減少か魔力消去の場合のみ true)
 * @return 無敵状態が始まったか終わったことを伝えたら true
 */
bool set_invuln(PlayerType *player_ptr, short v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("無敵だ！", "Invulnerability!"),
        .end_message = _("無敵ではなくなった。", "The invulnerability wears off."),
        .can_notice_start = [](PlayerType *player) { return !is_invuln(player); },
        .can_notice_end = [](PlayerType *player) { return !music_singing(player, MUSIC_INVULN); },
        .on_start = start_invuln,
        .on_end = end_invuln,
    };
    return set_timed_effect(player_ptr, player_ptr->effects()->invulnerability(), v, do_dec, setting);
}

/*!
 * @brief 時限急回復の継続時間をセットする / Set "tim_regen", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_tim_regen(PlayerType *player_ptr, short v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("回復力が上がった！", "You feel yourself regenerating quickly!"),
        .end_message = _("素早く回復する感じがなくなった。", "You feel you are no longer regenerating quickly."),
    };
    return set_timed_effect(player_ptr, player_ptr->tim_regen, v, do_dec, setting);
}

/*!
 * @brief 一時的反射の継続時間をセットする / Set "tim_reflect", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_tim_reflect(PlayerType *player_ptr, short v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("体の表面が滑かになった気がする。", "Your body becames smooth."),
        .end_message = _("体の表面が滑かでなくなった。", "Your body is no longer smooth."),
    };
    return set_timed_effect(player_ptr, player_ptr->tim_reflect, v, do_dec, setting);
}

/*!
 * @brief 一時的壁抜けの継続時間をセットする / Set "tim_pass_wall", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_pass_wall(PlayerType *player_ptr, short v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("体が半物質の状態になった。", "You became ethereal."),
        .end_message = _("体が物質化した。", "You are no longer ethereal."),
    };
    return set_timed_effect(player_ptr, player_ptr->tim_pass_wall, v, do_dec, setting);
}

/*!
 * @brief 一時的光源強化の継続時間をセットする / Set "tim_emission", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_tim_emission(PlayerType *player_ptr, short v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("体が発光した。", "Your body emit light."),
        .end_message = _("体の光が消え去った。", "Your body stopped emitting light."),
        .recalculation = { StatusRecalculatingFlag::BONUS, StatusRecalculatingFlag::TORCH },
    };
    return set_timed_effect(player_ptr, player_ptr->tim_emission, v, do_dec, setting);
}
/*!
 * @brief 一時的悪魔祓いの継続時間をセットする / Set "tim_exorcism", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_tim_exorcism(PlayerType *player_ptr, short v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("浄化の力を得た気がする。", "You feel you become an exorcist."),
        .end_message = _("浄化の力を失った。", "You are no longer exorcist."),
    };
    return set_timed_effect(player_ptr, player_ptr->tim_exorcism, v, do_dec, setting);
}
