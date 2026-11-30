/*!
 * @file unix-spawn-player.cpp
 * @brief BGM・効果音を鳴らす外部のプログラムの起動 (Unix 系)
 */

#include "main-unix/unix-spawn-player.h"
#include <spawn.h>
#include <string>

extern char **environ;

/*!
 * @brief 曲や効果音のファイルを引数に渡して、鳴らすプログラムを起動する
 * @param player 起動するプログラム (名前に / を含まなければ PATH から探す)
 * @param file プログラムに渡すファイルのパス
 * @return 起動したプロセスの ID。起動できなければ tl::nullopt
 * @details 終了を待たずに戻る。環境変数はゲームのものをそのまま渡す。
 */
tl::optional<pid_t> spawn_player(const std::filesystem::path &player, const std::filesystem::path &file)
{
    auto player_arg = player.string();
    auto file_arg = file.string();

    // posix_spawnp() の argv は書き換え可能な文字列を求め、末尾を nullptr で終える
    char *const argv[] = { player_arg.data(), file_arg.data(), nullptr };
    pid_t pid = 0;
    if (posix_spawnp(&pid, player_arg.data(), nullptr, nullptr, argv, environ) != 0) {
        return tl::nullopt;
    }

    return pid;
}
