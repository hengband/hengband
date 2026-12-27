#pragma once
/*!
 * @file main-win-plog-quit-plan.h
 * @brief 初期化後の警告とエラー、終了時にターミナルを閉じる順
 * @details windows.h はここには置かない。MessageBox とウィンドウの破棄は呼び出し側に残す。
 */

#include "system/gamevalue.h"
#include <array>
#include <cstddef>
#include <string_view>

//! 出さないか、警告か、エラーか
enum class StatusDialogStyle {
    None,
    Warning,
    Error,
};

//! 初期化後に出すダイアログ。題は Windows API へ .data() で渡す
struct StatusDialog {
    bool show = false;
    std::string_view message{};
    std::wstring_view title{};
    StatusDialogStyle style{};
};

//! 空でない通知だけ、警告またはエラーとして出す
class StatusDialogPlan {
public:
    explicit StatusDialogPlan(std::string_view notice);

    StatusDialog warning() const;
    StatusDialog error() const;

private:
    StatusDialog base_dialog() const;

    std::string_view notice_text;
};

//! 終了時に一つのターミナルへ行う操作
enum class TerminalCloseAction {
    RestoreFont,
    ClearFontRequest,
    DestroyWindow,
    ClearHandle,
};

//! 終了時にターミナルを閉じる順番と、各ターミナルでの操作の順
class TerminalShutdownOrder {
public:
    /*!
     * @brief 終了時にターミナルを閉じる順番を返す
     * @return 大きい番号から 0 まで
     * @details ヘッダで定義する。std::array を別の翻訳単位から返すと C4686 になる
     */
    static constexpr std::array<int, MAX_TERM_DATA> indices()
    {
        std::array<int, MAX_TERM_DATA> order{};
        for (auto step = 0; step < MAX_TERM_DATA; ++step) {
            order[static_cast<size_t>(step)] = MAX_TERM_DATA - 1 - step;
        }
        return order;
    }

    /*!
     * @brief 一つのターミナルを閉じるときの操作の順を返す
     * @return フォントを戻し、希望フォントを消し、ウィンドウを破棄する段、ハンドルを 0 にする段
     * @details ヘッダで定義する。std::array を別の翻訳単位から返すと C4686 になる。
     * ウィンドウを実際に破棄するかは、ウィンドウがあるかどうかで別に決める。
     */
    static constexpr std::array<TerminalCloseAction, 4> actions()
    {
        return { {
            TerminalCloseAction::RestoreFont,
            TerminalCloseAction::ClearFontRequest,
            TerminalCloseAction::DestroyWindow,
            TerminalCloseAction::ClearHandle,
        } };
    }
};
