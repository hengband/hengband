/*!
 * @file unix-music.cpp
 * @brief unix用のBGM処理
 * @details "./playmusic.sh"に音楽のファイルパスを渡し､signalを送ることで制御する｡
 *  シェルは/hengband/直下を想定｡
 *  シェルは曲を止めるまで終わらずに待つこと (下の例の wait)。シェルが終わると曲も終わったとみなし、
 *  同じ曲を求められたときに鳴らし直す。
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
#include "main-unix/unix-spawn-player.h"
#include "main/cfg-reader.h"
#include "main/music-config.h"
#include "term/z-term.h"
#include "util/enum-converter.h"
#include <csignal>
#include <sys/types.h>
#include <tl/optional.hpp>
#include <unistd.h>

#include <sys/wait.h>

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

/*!
 * @brief BGM を鳴らしているプレイヤーが動いているかを返す
 * @return 動いていれば true
 * @details 終わったプレイヤーは回収し、プレイヤーが居ないことにする。
 * kill(pid, 0) は、終わった後に回収していない子プロセスにも成功するので、終わったことを確かめられない。
 */
static bool is_music_player_exist()
{
    if (music_player_pid <= 0) {
        return false;
    }

    auto status = 0;
    if (waitpid(music_player_pid, &status, WNOHANG) == 0) {
        return true;
    }

    music_player_pid = 0;
    return false;
}

/*!
 * @brief BGM を鳴らしているプレイヤーを終わらせる
 * @details 再生中の曲として覚えたものは変えない。曲を替えるときは、新しい曲を覚えた後に呼ぶため。
 */
static void terminate_music_player()
{
    if (is_music_player_exist()) {
        auto status = 0;
        kill(music_player_pid, SIGTERM);
        waitpid(music_player_pid, &status, 0);
    }

    music_player_pid = 0;
}

/*
 * Stop a music
 */
void stop_music()
{
    terminate_music_player();
    current_music.reset();
}

/*
 * Play a music
 */
bool play_music(int type, int val)
{
    if (type == enum2i(TerminalRequest::MUSIC_MUTE)) {
        stop_music();
        return true;
    }

    // プレイヤーが終わっていれば、同じ曲を求められたときに鳴らし直すよう、覚えた曲を忘れる
    if (!is_music_player_exist()) {
        current_music.reset();
    }

    const auto [result, path_music] = current_music.request(music_cfg_data, ANGBAND_DIR_XTRA_MUSIC, i2enum<TerminalRequest>(type), val);
    if (result != MusicRequestResult::START) {
        return result == MusicRequestResult::ALREADY_PLAYING;
    }

    // 曲を替えるので、前の曲のプレイヤーを終わらせる
    terminate_music_player();

    const auto pid = spawn_player("./playmusic.sh", path_music);
    if (!pid || (kill(*pid, 0) == -1)) { // Test signal 0 (no action)
        // 鳴らせなかった曲を再生中として覚えたままにすると、次に同じ曲を求められても鳴らさないので忘れる
        current_music.reset();
        return false;
    }

    music_player_pid = *pid;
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
