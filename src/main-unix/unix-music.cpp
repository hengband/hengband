/*!
 * @file unix-music.cpp
 * @brief unix用のBGM処理
 * @details "./playmusic.sh"に音楽のファイルパスを渡し､signalを送ることで制御する｡
 *  シェルは/hengband/直下を想定｡
 *
 *  playmusic.shの実装例(ffmpeg)
 *  #!/usr/bin/bash
 *
 *  FILE="$1"
 *  # ファイルがあるか確認
 *  if [ ! -f "$FILE" ]; then
 *      echo "Error: File '$FILE' not found."
 *      exit 1
 *  fi
 *
 *  #BGMをループ再生
 *  ffplay -nodisp -autoexit -loop 0 -volume 100 "$FILE" >/dev/null 2>&1 &
 *  #プロセスIDを取得
 *  PID="$!"
 *  # signalのスクリプト側処理
 *  trap "kill $PID" SIGINT SIGTERM
 *  trap "kill -STOP $PID" SIGSTOP
 *  trap "kill -CONT $PID" SIGCONT
 *  # BGMが止まるまで待機
 *  wait "$PID"
 */

#include "main-unix/unix-music.h"
#include "main/cfg-reader.h"
#include "main/music-config.h"
#include "term/z-term.h"
#include <csignal>
#include <ranges>
#include <spawn.h>
#include <string>
#include <sys/types.h>
#include <tl/optional.hpp>
#include <unistd.h>
#include <vector>

#include <sys/wait.h>
extern char **environ;

static CurrentMusic current_music;

static pid_t music_player_pid = 0;

/*
 * Directory name
 */
static std::filesystem::path ANGBAND_DIR_XTRA_MUSIC;

/*
 * "music.cfg" data
 */
static tl::optional<CfgData> music_cfg_data;

namespace unix_music {

/*!
 * @brief BGM の設定のディレクトリを覚え、設定を読み込む
 * @param music_path BGM の設定と曲を置いたディレクトリ
 * @details
 * 設定の読み込みはダンジョン・クエスト・町・モンスターの一覧を使うので、init_angband() の後に呼ぶこと。
 * 読み直すことは想定していないので、呼び出し元で 1 回だけ呼ぶこと。
 */
void init_music(std::filesystem::path music_path)
{
    ANGBAND_DIR_XTRA_MUSIC = music_path;
    music_cfg_data = read_music_cfg(create_music_cfg_reader(ANGBAND_DIR_XTRA_MUSIC));
}

bool is_music_player_exist()
{
    if (music_player_pid > 0) {
        return kill(music_player_pid, 0) == 0;
    }
    return false;
}

/*
 * Stop a music
 */
void stop_music()
{
    auto status = 0;
    if (!is_music_player_exist()) {
        return;
    }

    kill(music_player_pid, SIGTERM);
    waitpid(music_player_pid, &status, 0);
    music_player_pid = 0;
    current_music.reset();
}

/*
 * Play a music
 */
bool play_music(int type, int val)
{
    if (type == TERM_XTRA_MUSIC_MUTE) {
        stop_music();
        return true;
    }

    const auto [result, path_music] = current_music.request(music_cfg_data, ANGBAND_DIR_XTRA_MUSIC, type, val);
    if (result != MusicRequestResult::START) {
        return result == MusicRequestResult::ALREADY_PLAYING;
    }

    // kill the player when change music
    if (music_player_pid) {
        stop_music();
    }

    const std::string_view music_player = "./playmusic.sh";
    auto argv_music_player_buf = music_player | std::ranges::to<std::vector>();
    argv_music_player_buf.push_back('\0');
    auto argv_path_music_buf = path_music.string() | std::ranges::to<std::vector>();
    argv_path_music_buf.push_back('\0');
    //  argv must has null end
    char *const argv[] = { argv_music_player_buf.data(), argv_path_music_buf.data(), nullptr };
    // explicitly pass environment
    char **envp = environ;
    auto ret = posix_spawnp(&music_player_pid, argv_music_player_buf.data(), nullptr, nullptr, argv, envp);
    if (ret != 0) { // failed to spawn process
        music_player_pid = 0;
        return false;
    }
    if (kill(music_player_pid, 0) == -1) { // Test signal 0 (no action)
        music_player_pid = 0;
        return false;
    }
    return true;
}

/*
 * Pause a music
 */
void pause_music(void)
{
    if (!is_music_player_exist()) {
        return;
    }
    kill(music_player_pid, SIGSTOP);
}

/*
 * Resume a music
 */
void resume_music(void)
{
    if (!is_music_player_exist()) {
        return;
    }
    kill(music_player_pid, SIGCONT);
}

/*
 * Play a music matches a situation
 */
void play_music_scene(int val)
{
    play_music_for_scene(val, play_music);
}
}
