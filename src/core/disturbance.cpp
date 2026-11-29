#include "core/disturbance.h"
#include "action/travel-execution.h"
#include "core/stuff-handler.h"
#include "game-option/disturbance-options.h"
#include "game-option/map-screen-options.h"
#include "io/input-key-requester.h"
#include "player/attack-defense-types.h"
#include "status/action-setter.h"
#include "system/deferred-update-requests.h"
#include "system/player-type-definition.h"
#include "target/target-checker.h"
#include "term/screen-processor.h"

/*!
 * @brief 走っていれば走るのをやめる
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 走っている間は画面をプレイヤーに合わせない (center_running がオフのとき) ので、合わせ直す。
 * 足元・発見済みのアイテムの一覧も描き直していないので、描き直しを要求する
 */
void stop_running(PlayerType *player_ptr)
{
    if (!player_ptr->running) {
        return;
    }

    player_ptr->running = 0;
    if (center_player && !center_running) {
        verify_panel(player_ptr);
    }

    static constexpr auto flags = {
        StatusRecalculatingFlag::TORCH,
        StatusRecalculatingFlag::FLOW,
    };
    auto &dur = DeferredUpdateRequests::get_instance();
    dur.set_flags(flags);
    dur.request_floor_item_lists_redrawing();
}

/*
 * Something has happened to disturb the player.
 * The first arg indicates a major disturbance, which affects search.
 * The second arg is currently unused, but could induce output flush.
 * All disturbance cancels repeated commands, resting, and running.
 */
void disturb(PlayerType *player_ptr, bool stop_search, bool stop_travel)
{
    auto &dur = DeferredUpdateRequests::get_instance();
    if (command_rep) {
        command_rep = 0;
        dur.set_flag(MainWindowRedrawingFlag::ACTION);
    }

    if ((player_ptr->action == ACTION_REST) || (player_ptr->action == ACTION_FISH) || (stop_search && (player_ptr->action == ACTION_SEARCH))) {
        set_action(player_ptr, ACTION_NONE);
    }

    stop_running(player_ptr);

    if (stop_travel) {
        Travel::get_instance().stop();
        if (center_player && !center_running) {
            verify_panel(player_ptr);
        }

        dur.set_flag(StatusRecalculatingFlag::TORCH);
    }

    if (flush_disturb) {
        flush();
    }
}

/*!
 * @brief 時限効果が掛かった・切れたときの後始末を行う
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 設定 (disturb_state) が有効かトラベル中なら行動とトラベルを止め、予約されている更新をすぐに反映する。
 * 加速・一時耐性・祝福など、この決まりで止める setter が使う。時限効果の setter には、トラベル中かどうかによらず
 * 設定が有効なときだけ止めるもの (悪い状態異常・光速移動・ESP など) もあり、それらは使わない
 * (光速移動・視覚の効果は finish_timed_effect_change_keeping_travel() を使う)。
 * 能力の再計算などの要求は、呼び出し元で先に行う。
 */
void finish_timed_effect_change(PlayerType *player_ptr)
{
    if (disturb_state || Travel::get_instance().is_ongoing()) {
        disturb(player_ptr, false, true);
    }

    handle_stuff(player_ptr);
}

/*!
 * @brief 時限効果が掛かった・切れたときの後始末を、トラベルを止めずに行う
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 設定 (disturb_state) が有効なときだけ行動を止め (トラベルは止めない)、予約されている更新をすぐに反映する。
 * 光速移動・ESP・透明視・赤外線視力の setter が使う。能力の再計算などの要求は、呼び出し元で先に行う。
 */
void finish_timed_effect_change_keeping_travel(PlayerType *player_ptr)
{
    if (disturb_state) {
        disturb(player_ptr, false, false);
    }

    handle_stuff(player_ptr);
}
