#pragma once
/*!
 * @file main-win-game-start-plan.h
 * @brief ゲーム開始時のセーブファイルと、ファイルメニューの案内
 * @details windows.h はここには置かない。ファイルの確認と画面への表示は呼び出し側に残す。
 */

#include <string_view>

//! セーブファイルの指定を捨てるか、採用するか
enum class SavefileChoiceKind {
    Ignore,
    Adopt,
};

//! コマンドラインのセーブファイルの扱い
struct SavefileChoice {
    SavefileChoiceKind kind{};
    std::string_view path{};
};

//! コマンドラインのセーブファイル指定から、採用するかを決める
class SavefileOption {
public:
    explicit SavefileOption(std::string_view option);

    SavefileChoice choice() const;

private:
    std::string_view option_text;
};

//! ファイルメニューの案内
struct FileMenuPrompt {
    bool show = false;
    std::string_view text{};
    int row = 0;
    int column = 0;
};

//! 案内を出すかと、出すときの文と位置を決める
class FileMenuPromptPlan {
public:
    explicit FileMenuPromptPlan(const bool prompt_shown);

    FileMenuPrompt prompt() const;

private:
    bool prompt_enabled;
};
