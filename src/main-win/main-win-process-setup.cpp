/*!
 * @file main-win-process-setup.cpp
 * @brief 起動時のロケール、インスタンス、プログラム名
 */

#include "main-win/main-win-process-setup.h"
#include "main-win/main-win-startup-plan.h"
#include "main-win/main-win-state.h"
#include "system/angband-version.h"
#include "term/z-util.h"
#include <clocale>

/*!
 * @brief 起動時のインスタンスハンドルを覚える
 * @param startup_instance WinMain が受け取ったインスタンス
 */
ProcessSetup::ProcessSetup(const HINSTANCE startup_instance)
    : instance(startup_instance)
{
}

/*!
 * @brief C ランタイムのロケールを起動用の名前にする
 */
void ProcessSetup::prepare_locale() const
{
#ifdef JP
    // C ランタイムのナローの文字列 (ctype・mbstowcs など) も内部の文字コードの UTF-8 にする (言語と地域は旧版と同じく日本)
    const auto startup_locale = StartupLocale(true);
#else
    const auto startup_locale = StartupLocale(false);
#endif
    const auto preferred_failed = setlocale(LC_ALL, startup_locale.preferred().data()) == nullptr;
    if (startup_locale.fallback_needed(preferred_failed)) {
        setlocale(LC_ALL, startup_locale.fallback().data());
    }
}

/*!
 * @brief インスタンスハンドルを、後の起動処理から見える場所へ置く
 */
void ProcessSetup::publish_instance() const
{
    hInstance = this->instance;
}

/*!
 * @brief 診断メッセージに出すプログラム名を決める
 */
void ProcessSetup::note_program_name() const
{
    // コマンドライン引数の解釈中に出力し得る診断メッセージに名前を付けるため、
    // plog()/quit()を呼び得る処理より先に設定する
    program_name = VARIANT_NAME;
}
