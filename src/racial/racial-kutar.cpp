#include "racial/racial-kutar.h"
#include "status/timed-effect-setter.h"
#include "system/player-type-definition.h"
#include "timed-effect/timed-effects.h"

/*!
 * @brief 横に伸びるの継続時間をセットする / Set "expand", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_leveling(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("横に伸びた。", "Your body expands horizontally."),
        .end_message = _("もう横に伸びていない。", "Your body returns to normal."),
    };
    return set_timed_effect(player_ptr, player_ptr->effects()->expand(), v, do_dec, setting);
}
