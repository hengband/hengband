/*!
 * @file unix-sound.cpp
 * @brief Unix版固有実装(効果音)
 * @details posix_spawnp()を使用し非同期的にSEを再生する｡
 * 生成した子プロセスは終了時Linux環境下でゾンビプロセスとなってしまうため､
 * 溢れないよう再生時にcleanup_processes()で都度回収する｡
 * @note 設計の都合上1~QueueLimit個のゾンビプロセスを残してしまう｡
 */
#include "main-unix/unix-sound.h"
#include "main-unix/unix-spawn-player.h"
#include "main/cfg-reader.h"
#include "main/sound-config.h"
#include "main/sound-definitions-table.h"
#include "util/enum-converter.h"
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <queue>
#include <sys/wait.h>
#include <tl/optional.hpp>

namespace unix_sound {

/*
 * "sound.cfg" data
 */
static tl::optional<CfgData> sound_cfg_data;

static std::filesystem::path sound_player;

static std::filesystem::path ANGBAND_DIR_XTRA_SOUND;
static std::queue<pid_t> sound_pids;
static constexpr auto QueueLimit = 8;

/*!
 * @brief cleanup finished child processes
 *
 */
void cleanup_processes()
{
    while (!sound_pids.empty()) {
        auto status = 0;
        auto pid = sound_pids.front();
        auto ret = waitpid(pid, &status, WNOHANG);
        if (ret > 0) {
            sound_pids.pop(); // Process finished
        } else if (ret == 0) {
            break; // Front process still running

        } else { // error handling
            auto err = errno;
            if (err == ECHILD) {
                sound_pids.pop(); // Invalid pid
            } else {
                break; // Unexpected error; avoid spinning
            }
        }
    }
    return;
}

/*!
 * @brief 効果音の設定を読み込む。
 * @param sound_path 効果音の設定とファイルを置いたディレクトリ
 * @param player 効果音を鳴らすプログラム
 * @return 効果音を鳴らすプログラムがあれば true
 * @details
 * "sound_debug.cfg"ファイルを優先して読み込む。無ければ"sound.cfg"ファイルを読み込む。
 */
bool init_sound(std::filesystem::path sound_path, std::filesystem::path player)
{
    ANGBAND_DIR_XTRA_SOUND = sound_path;

    if (!std::filesystem::exists(player)) {
        return false;
    }

    sound_player = player;
    sound_cfg_data = read_sound_cfg(sound_path);
    return true;
}

void finalize_sound()
{
    cleanup_processes();
    return;
}

/*!
 * @brief 指定の効果音を鳴らす。
 * @param val see SoundKind
 * @retval true 正常終了
 * @retval false 正常終了以外
 */
bool play_sound(int val)
{
    if ((val < 0) || (val >= enum2i(SoundKind::MAX))) {
        return false;
    }

    if (!sound_pids.empty()) {
        cleanup_processes();
    }

    if (sound_pids.size() > QueueLimit) {
        return false;
    }

    const auto path = choose_sound_file(sound_cfg_data, ANGBAND_DIR_XTRA_SOUND, val);
    if (!path) {
        return false;
    }

    const auto sound_player_pid = spawn_player(sound_player, *path);
    if (!sound_player_pid) {
        return false;
    }

    sound_pids.push(*sound_player_pid);
    return true;
}
};
