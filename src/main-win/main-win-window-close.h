#pragma once
/*!
 * @file main-win-window-close.h
 * @date 2026/12/10
 * @author Hourier
 * @brief メインウィンドウを閉じるときと、セッション終了のときの動作
 * @details windows.h はここには置かない。終了と緊急セーブの実行は .cpp に置く。
 */

//! メインウィンドウを閉じるときの動作
enum class WindowCloseAction {
    QUIT_NOW,
    REFUSE,
    REQUEST_QUIT_KEY,
};

//! セッション終了のときの動作
enum class SessionEndAction {
    QUIT_NOW,
    PANIC_SAVE,
};

//! ゲームの進行状況から、閉じるときの動作を決める
class GameWindowClose {
public:
    GameWindowClose(bool in_progress, bool generated);

    WindowCloseAction close(bool save_allowed) const;
    SessionEndAction end_session() const;

private:
    bool in_progress;
    bool generated;
};

//! ウィンドウを閉じる判断を、終了と緊急セーブとして実行する
class GameWindowShutdown {
public:
    static void quit();
    static void refuse();
    static void request_quit_key();
    static void panic_save();
};
