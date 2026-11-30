#include "mind/mind-magic-resistance.h"
#include "status/timed-effect-setter.h"
#include "system/player-type-definition.h"

/*!
 * @brief 連奇術師の耐魔法防御 / 鏡使いの水鏡の盾 の継続時間をセットする / Set "resist_magic", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_resist_magic(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("魔法への耐性がついた。", "You have been protected from magic!"),
        .end_message = _("魔法に弱くなった。", "You are no longer protected from magic."),
    };
    return set_timed_effect(player_ptr, player_ptr->resist_magic, v, do_dec, setting);
}
