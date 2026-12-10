/*!
 * @file main-win-window-close.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief メインウィンドウを閉じるときと、セッション終了のときの動作
 */

#include "main-win/main-win-window-close.h"
#include "core/special-internal-keys.h"
#include "io/signal-handlers.h"
#include "io/write-diary.h"
#include "locale/language-switcher.h"
#include "save/save.h"
#include "system/angband-system.h"
#include "system/floor/floor-info.h"
#include "system/player-type-definition.h"
#include "term/z-term.h"
#include "term/z-util.h"
#include "view/display-messages.h"

/*!
 * @brief ゲームが始まっているかと、キャラクターがいるかを覚える
 * @param in_progress ゲームの開始後
 * @param generated キャラクターが作成済み
 */
GameWindowClose::GameWindowClose(const bool in_progress, const bool generated)
    : in_progress(in_progress)
    , generated(generated)
{
}

/*!
 * @brief メインウィンドウを閉じるときの動作を決める
 * @param save_allowed 今セーブできる
 * @return 直ちに終了する、断る、ゲームへ終了キーを渡す、のいずれか
 */
WindowCloseAction GameWindowClose::close(const bool save_allowed) const
{
    if (!this->in_progress || !this->generated) {
        return WindowCloseAction::QUIT_NOW;
    }
    if (!save_allowed) {
        return WindowCloseAction::REFUSE;
    }
    return WindowCloseAction::REQUEST_QUIT_KEY;
}

/*!
 * @brief セッション終了のときの動作を決める
 * @return キャラクターがいなければ直ちに終了し、いれば緊急セーブする
 */
SessionEndAction GameWindowClose::end_session() const
{
    if (!this->in_progress || !this->generated) {
        return SessionEndAction::QUIT_NOW;
    }
    return SessionEndAction::PANIC_SAVE;
}

/*!
 * @brief セーブせずにゲームを終える
 */
void GameWindowShutdown::quit()
{
    ::quit("");
}

/*!
 * @brief 今は終了できないことを知らせる
 */
void GameWindowShutdown::refuse()
{
    plog(_("今は終了できません。", "You may not do that right now."));
}

/*!
 * @brief 照明を忘れ、ゲームへ終了キーを渡す
 */
void GameWindowShutdown::request_quit_key()
{
    msg_flag = false;
    auto &floor = *p_ptr->current_floor_ptr;
    floor.forget_lite();
    floor.forget_view();
    floor.forget_mon_lite();
    term_key_push(SPECIAL_KEY_QUIT);
}

/*!
 * @brief 緊急セーブをしてからゲームを終える
 */
void GameWindowShutdown::panic_save()
{
    msg_flag = false;
    if (p_ptr->chp < 0) {
        p_ptr->is_dead = false;
    }
    exe_write_diary(*p_ptr->current_floor_ptr, DiaryKind::GAMESTART, 0, _("----ゲーム中断----", "---- Save and Exit Game ----"));
    AngbandSystem::get_instance().set_panic_save(true);
    signals_ignore_tstp();
    p_ptr->died_from = _("(緊急セーブ)", "(panic save)");
    (void)save_player(p_ptr);
    ::quit("");
}
