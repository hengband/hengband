/*!
 * @file main-win-plog-quit-plan.cpp
 * @brief 初期化後の警告とエラー、終了時にターミナルを閉じる順
 */

#include "main-win/main-win-plog-quit-plan.h"
#include "locale/language-switcher.h"

/*!
 * @brief 通知の文を覚える
 * @param notice 表示する文字列。空ならダイアログは出さない
 */
StatusDialogPlan::StatusDialogPlan(std::string_view notice)
    : notice_text(notice)
{
}

/*!
 * @brief 空かどうかだけを決めたダイアログを返す
 * @return 空なら出さない。空でなければ文を載せ、種類はまだ無し
 */
StatusDialog StatusDialogPlan::base_dialog() const
{
    StatusDialog dialog;
    dialog.show = !this->notice_text.empty();
    dialog.style = StatusDialogStyle::None;
    if (dialog.show) {
        dialog.message = this->notice_text;
    }

    return dialog;
}

/*!
 * @brief 警告のダイアログを返す
 * @return 空なら出さない。空でなければ題は「警告！」
 */
StatusDialog StatusDialogPlan::warning() const
{
    auto dialog = this->base_dialog();
    if (!dialog.show) {
        return dialog;
    }

    dialog.style = StatusDialogStyle::Warning;
    dialog.title = _(L"警告！", L"Warning");
    return dialog;
}

/*!
 * @brief エラーのダイアログを返す
 * @return 空なら出さない。空でなければ題は「エラー！」
 */
StatusDialog StatusDialogPlan::error() const
{
    auto dialog = this->base_dialog();
    if (!dialog.show) {
        return dialog;
    }

    dialog.style = StatusDialogStyle::Error;
    dialog.title = _(L"エラー！", L"Error");
    return dialog;
}
