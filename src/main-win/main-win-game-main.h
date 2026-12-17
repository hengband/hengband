#pragma once
/*!
 * @file main-win-game-main.h
 * @date 2026/12/12
 * @author Hourier
 * @brief ゲームのメインルーチン
 */

#define NOMINMAX
#include <windows.h>

/*!
 * @brief アプリケーションのインスタンスハンドル
 * @details プロセスに 1 つ。WinMain が受け取った値を publish() が覚える。
 */
class AngbandProcess {
public:
    AngbandProcess(const AngbandProcess &) = delete;
    AngbandProcess(AngbandProcess &&) = delete;
    AngbandProcess &operator=(const AngbandProcess &) = delete;
    AngbandProcess &operator=(AngbandProcess &&) = delete;

    static AngbandProcess &get_instance();

    HINSTANCE handle() const;
    void publish(const HINSTANCE startup_instance);

private:
    AngbandProcess() = default;

    static AngbandProcess instance;

    HINSTANCE module = nullptr; //!< WinMain が受け取ったインスタンスハンドル
};

int WINAPI game_main(_In_ HINSTANCE hInst);
