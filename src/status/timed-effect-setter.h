/*!
 * @file timed-effect-setter.h
 * @brief プレイヤーの時限の効果の継続時間を変える共通の処理
 */

#pragma once

#include "system/angband.h"
#include "system/deferred-update-requests.h"
#include "timed-effect/timed-effect.h"
#include "util/flag-group.h"
#include <string_view>
#include <tl/optional.hpp>

class PlayerType;

//! 時限の効果の継続時間を変えようとしたときの変化
enum class TimedEffectChange {
    REJECTED, //!< 今の継続時間の方が長いので変えない
    STARTED, //!< 効果が始まる
    ENDED, //!< 効果が終わる
    CONTINUED, //!< 効果が続く、または無いまま
};

//! 効果が終わったときの効果音
enum class TimedEffectEndSound {
    AFTER_MESSAGE, //!< メッセージの後に鳴らす
    BEFORE_MESSAGE, //!< メッセージの前に鳴らす
    NONE, //!< 鳴らさない
};

//! 時限の効果の表示の描き直しを求める場合
enum class TimedEffectRedraw {
    ALWAYS, //!< 継続時間を変えるたびに求める
    ON_NOTICE, //!< 始まり・終わりを伝えたときだけ求める
    NONE, //!< 求めない
};

//! set_timed_effect() で変える効果の性質
struct TimedEffectSetting {
    std::string_view start_message; //!< 効果が始まったときのメッセージ
    std::string_view end_message; //!< 効果が終わったときのメッセージ
    bool (*can_notice_start)(PlayerType *) = nullptr; //!< 始まりを伝えるか (nullptr なら常に伝える)
    bool (*can_notice_end)(PlayerType *) = nullptr; //!< 終わりを伝えるか (nullptr なら常に伝える)
    void (*on_start)(PlayerType *) = nullptr; //!< 始まりを伝えた後の処理 (継続時間を変える前に行う)
    void (*on_end)(PlayerType *) = nullptr; //!< 終わりを伝えた後の処理 (継続時間を変える前に行う)
    TimedEffectEndSound end_sound = TimedEffectEndSound::AFTER_MESSAGE;
    TimedEffectRedraw redraw = TimedEffectRedraw::ALWAYS;
    EnumClassFlagGroup<StatusRecalculatingFlag> recalculation{ StatusRecalculatingFlag::BONUS }; //!< 始まり・終わりを伝えたときに求める再計算
    void (*finish)(PlayerType *) = nullptr; //!< 始まり・終わりを伝えたときの最後の処理 (nullptr なら finish_timed_effect_change())
};

TIME_EFFECT clamp_timed_effect_duration(TIME_EFFECT v);
TimedEffectChange judge_timed_effect_change(TIME_EFFECT current, TIME_EFFECT v, bool do_dec);
bool set_timed_effect(PlayerType *player_ptr, TIME_EFFECT &duration, TIME_EFFECT v, bool do_dec, const TimedEffectSetting &setting);

//! set_timed_effect() の内部の処理 (テンプレートから呼ぶためにヘッダに置く)
namespace timed_effect_detail {
tl::optional<bool> notice_change(PlayerType *player_ptr, TIME_EFFECT current, TIME_EFFECT v, bool do_dec, const TimedEffectSetting &setting);
void request_updates(PlayerType *player_ptr, bool notice, const TimedEffectSetting &setting);

/*!
 * @brief 時限の効果の継続時間を変え、始まり・終わりを伝える (継続時間の持ち方によらない共通の流れ)
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param current 今の継続時間
 * @param v 新しい継続時間
 * @param do_dec 効果が続いているときに、今より短い継続時間でも上書きするか
 * @param setting 効果の性質
 * @param store 継続時間を書き込む関数
 * @return 効果が始まったか終わったことを伝えたら true
 */
template <class Store>
bool set_duration(PlayerType *player_ptr, TIME_EFFECT current, TIME_EFFECT v, bool do_dec, const TimedEffectSetting &setting, Store store)
{
    v = clamp_timed_effect_duration(v);
    const auto notice = notice_change(player_ptr, current, v, do_dec, setting);
    if (!notice.has_value()) {
        return false;
    }

    store(v);
    request_updates(player_ptr, *notice, setting);
    return *notice;
}
}

/*!
 * @brief TimedEffect で持つ時限の効果の継続時間を変え、始まり・終わりを伝える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param effect 変える効果
 * @param v 新しい継続時間
 * @param do_dec 効果が続いているときに、今より短い継続時間でも上書きするか
 * @param setting 効果の性質
 * @return 効果が始まったか終わったことを伝えたら true
 * @details 継続時間を TimedEffect::set() で書くだけなので、TimedEffect を継承して独自の処理を持つ型 (朦朧・切り傷など) には使わない。
 */
template <class Tag>
bool set_timed_effect(PlayerType *player_ptr, TimedEffect<Tag> &effect, TIME_EFFECT v, bool do_dec, const TimedEffectSetting &setting)
{
    return timed_effect_detail::set_duration(player_ptr, effect.current(), v, do_dec, setting, [&effect](TIME_EFFECT duration) { effect.set(duration); });
}
