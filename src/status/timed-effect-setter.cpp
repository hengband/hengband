/*!
 * @file timed-effect-setter.cpp
 * @brief プレイヤーの時限の効果の継続時間を変える共通の処理
 */

#include "status/timed-effect-setter.h"
#include "core/disturbance.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "system/player-type-definition.h"
#include "view/display-messages.h"
#include <algorithm>

namespace {
//! 時限の効果の継続時間の上限
constexpr TIME_EFFECT MAX_TIMED_EFFECT_DURATION = 10000;
}

/*!
 * @brief 時限の効果の継続時間を 0 から上限までに収める
 * @param v 継続時間
 * @return 収めた継続時間
 */
TIME_EFFECT clamp_timed_effect_duration(TIME_EFFECT v)
{
    return std::clamp<TIME_EFFECT>(v, 0, MAX_TIMED_EFFECT_DURATION);
}

/*!
 * @brief 時限の効果の継続時間を変えたときに、効果が始まるか終わるかを判定する
 * @param current 今の継続時間
 * @param v 新しい継続時間 (clamp_timed_effect_duration() で収めたもの)
 * @param do_dec 効果が続いているときに、今より短い継続時間でも上書きするか
 * @return 変化の種類
 * @details 効果が続いているときに do_dec が false で今より短くなるなら、変えない (REJECTED)。
 * 元の各 setter と同じく、継続時間が 0 以外なら効果が続いているとみなす。
 */
TimedEffectChange judge_timed_effect_change(TIME_EFFECT current, TIME_EFFECT v, bool do_dec)
{
    if (v > 0) {
        if ((current != 0) && !do_dec && (current > v)) {
            return TimedEffectChange::REJECTED;
        }

        return current == 0 ? TimedEffectChange::STARTED : TimedEffectChange::CONTINUED;
    }

    return current != 0 ? TimedEffectChange::ENDED : TimedEffectChange::CONTINUED;
}

namespace timed_effect_detail {
/*!
 * @brief 時限の効果の継続時間を変える前に、効果の始まり・終わりを判定して伝える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param current 今の継続時間
 * @param v 新しい継続時間 (clamp_timed_effect_duration() で収めたもの)
 * @param do_dec 効果が続いているときに、今より短い継続時間でも上書きするか
 * @param setting 効果の性質
 * @return 継続時間を変えないなら tl::nullopt、変えるなら始まり・終わりを伝えたか
 */
tl::optional<bool> notice_change(PlayerType *player_ptr, TIME_EFFECT current, TIME_EFFECT v, bool do_dec, const TimedEffectSetting &setting)
{
    if (player_ptr->is_dead) {
        return tl::nullopt;
    }

    switch (judge_timed_effect_change(current, v, do_dec)) {
    case TimedEffectChange::REJECTED:
        return tl::nullopt;
    case TimedEffectChange::STARTED:
        if ((setting.can_notice_start != nullptr) && !setting.can_notice_start(player_ptr)) {
            return false;
        }

        msg_print(setting.start_message);
        if (setting.on_start != nullptr) {
            setting.on_start(player_ptr);
        }

        return true;
    case TimedEffectChange::ENDED:
        if ((setting.can_notice_end != nullptr) && !setting.can_notice_end(player_ptr)) {
            return false;
        }

        if (setting.end_sound == TimedEffectEndSound::BEFORE_MESSAGE) {
            sound(SoundKind::BUFF_EXPIRE);
        }

        msg_print(setting.end_message);
        if (setting.end_sound == TimedEffectEndSound::AFTER_MESSAGE) {
            sound(SoundKind::BUFF_EXPIRE);
        }

        if (setting.on_end != nullptr) {
            setting.on_end(player_ptr);
        }

        return true;
    case TimedEffectChange::CONTINUED:
        return false;
    }

    return false;
}

/*!
 * @brief 時限の効果の継続時間を変えた後に、描き直しと再計算を求める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param notice 効果の始まり・終わりを伝えたか
 * @param setting 効果の性質
 */
void request_updates(PlayerType *player_ptr, bool notice, const TimedEffectSetting &setting)
{
    auto &dur = DeferredUpdateRequests::get_instance();
    if (setting.redraw == TimedEffectRedraw::ALWAYS) {
        dur.set_flag(MainWindowRedrawingFlag::TIMED_EFFECT);
    }

    if (!notice) {
        return;
    }

    if (setting.redraw == TimedEffectRedraw::ON_NOTICE) {
        dur.set_flag(MainWindowRedrawingFlag::TIMED_EFFECT);
    }

    dur.set_flags(setting.recalculation);
    if (setting.finish != nullptr) {
        setting.finish(player_ptr);
    } else {
        finish_timed_effect_change(player_ptr);
    }
}
}

/*!
 * @brief 時限の効果の継続時間を変え、始まり・終わりを伝える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param duration 変える効果の継続時間
 * @param v 新しい継続時間
 * @param do_dec 効果が続いているときに、今より短い継続時間でも上書きするか
 * @param setting 効果の性質
 * @return 効果が始まったか終わったことを伝えたら true
 */
bool set_timed_effect(PlayerType *player_ptr, TIME_EFFECT &duration, TIME_EFFECT v, bool do_dec, const TimedEffectSetting &setting)
{
    return timed_effect_detail::set_duration(player_ptr, duration, v, do_dec, setting, [&duration](TIME_EFFECT new_duration) { duration = new_duration; });
}
