/*!
 * @file timed-effect-setter.h
 * @brief プレイヤーの時限の効果の継続時間を変える共通の処理
 */

#pragma once

#include "system/angband.h"
#include "system/deferred-update-requests.h"
#include "util/flag-group.h"
#include <string_view>

class PlayerType;

//! 時限の効果の継続時間を変えようとしたときの変化
enum class TimedEffectChange {
    REJECTED, //!< 今の継続時間の方が長いので変えない
    STARTED, //!< 効果が始まる
    ENDED, //!< 効果が終わる
    CONTINUED, //!< 効果が続く、または無いまま
};

//! set_timed_effect() で変える効果の性質
struct TimedEffectSetting {
    std::string_view start_message; //!< 効果が始まったときのメッセージ
    std::string_view end_message; //!< 効果が終わったときのメッセージ
    bool (*can_notice_start)(PlayerType *) = nullptr; //!< 始まりを伝えるか (nullptr なら常に伝える)
    bool (*can_notice_end)(PlayerType *) = nullptr; //!< 終わりを伝えるか (nullptr なら常に伝える)
    EnumClassFlagGroup<StatusRecalculatingFlag> recalculation{ StatusRecalculatingFlag::BONUS }; //!< 始まり・終わりを伝えたときに求める再計算
};

TIME_EFFECT clamp_timed_effect_duration(TIME_EFFECT v);
TimedEffectChange judge_timed_effect_change(TIME_EFFECT current, TIME_EFFECT v, bool do_dec);
bool set_timed_effect(PlayerType *player_ptr, TIME_EFFECT &duration, TIME_EFFECT v, bool do_dec, const TimedEffectSetting &setting);
