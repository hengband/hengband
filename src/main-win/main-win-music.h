#pragma once
/*!
 * @file main-win-music.h
 * @date 2026/12/11
 * @author Hourier
 * @brief Windows版の BGM
 * @details プロセスに 1 つ。曲のディレクトリは起動時に set_directory() で覚える。
 */

#include "main/music-config.h"
#include <array>
#include <filesystem>
#include <string>

#define NOMINMAX
#include <windows.h>

#include <mciapi.h>

/*!
 * @brief BGM の再生と、非アクティブのときに止めるかを管理する
 */
class AngbandMusic {
public:
    AngbandMusic(const AngbandMusic &) = delete;
    AngbandMusic(AngbandMusic &&) = delete;
    AngbandMusic &operator=(const AngbandMusic &) = delete;
    AngbandMusic &operator=(AngbandMusic &&) = delete;

    static AngbandMusic &get_instance();

    void set_directory(const std::filesystem::path &directory);
    const std::filesystem::path &get_directory() const;
    bool pauses_when_inactive() const;
    void set_pauses_when_inactive(bool pauses);

    void init();
    void setup_mci(HWND window);
    void stop();
    bool play(int type, int val);
    void play_scene(int val);
    void pause();
    void resume();
    void set_volume(int volume);
    void on_mci_notify(WPARAM flags, LONG device_id, int volume);

private:
    AngbandMusic() = default;

    void load_prefs();

    static AngbandMusic instance;

    bool pause_when_inactive = false; //!< 非アクティブのときに再生を止める
    bool prefs_loaded = false; //!< 設定を読み終えた
    CurrentMusic current_music; //!< 再生中の曲
    MCI_OPEN_PARMSW open_parms{}; //!< MCI で開いている装置
    MCI_PLAY_PARMS play_parms{}; //!< MCI の再生通知
    std::wstring device_type; //!< music.cfg の装置種別
    std::filesystem::path music_directory; //!< 曲ファイルのディレクトリ
    tl::optional<CfgData> cfg; //!< music.cfg の内容
};

namespace main_win_music {
//! 音量 100%,90%,…,10% それぞれに割り当てる実際の値(音量の指定可能範囲:0～1000)
constexpr std::array<int, 10> VOLUME_TABLE = { { 1000, 800, 600, 450, 350, 250, 170, 100, 50, 20 } };
}
