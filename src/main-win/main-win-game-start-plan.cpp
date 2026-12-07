/*!
 * @file main-win-game-start-plan.cpp
 * @brief ゲーム開始時のセーブファイルと、ファイルメニューの案内
 */

#include "main-win/main-win-game-start-plan.h"
#include "locale/language-switcher.h"

/*!
 * @brief セーブファイルの指定を覚える
 * @param option コマンドラインのパス。空なら採用しない
 */
SavefileOption::SavefileOption(std::string_view option)
    : option_text(option)
{
}

/*!
 * @brief セーブファイルを採用するかを返す
 * @return 空なら捨てる。空でなければ、渡されたパスをそのまま採用する
 */
SavefileChoice SavefileOption::choice() const
{
    SavefileChoice choice;
    if (this->option_text.empty()) {
        choice.kind = SavefileChoiceKind::Ignore;
        return choice;
    }

    choice.kind = SavefileChoiceKind::Adopt;
    choice.path = this->option_text;
    return choice;
}

/*!
 * @brief 案内を出すかを覚える
 * @param prompt_shown [ファイル]メニューの操作を促すとき真
 */
FileMenuPromptPlan::FileMenuPromptPlan(const bool prompt_shown)
    : prompt_enabled(prompt_shown)
{
}

/*!
 * @brief ファイルメニューの案内を返す
 * @return 出さないときは show が偽。出すときは 23 行目で、列は日本語版が 8、英語版が 17
 */
FileMenuPrompt FileMenuPromptPlan::prompt() const
{
    FileMenuPrompt prompt;
    prompt.show = this->prompt_enabled;
    if (!this->prompt_enabled) {
        return prompt;
    }

    prompt.text = _("[ファイル] メニューの [新規] または [開く] を選択してください。", "[Choose 'New' or 'Open' from the 'File' menu]");
    prompt.row = 23;
    prompt.column = _(8, 17);
    return prompt;
}
