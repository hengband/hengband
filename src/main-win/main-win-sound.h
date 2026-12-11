#pragma once
/*!
 * @file main-win-sound.h
 * @date 2026/12/11
 * @author Hourier
 * @brief Windows版の効果音
 * @details プロセスに 1 つ。効果音のディレクトリは起動時に set_directory() で覚える。
 * windows.h はここには置かない。波形の再生は cpp が行う。
 */

#include "main/cfg-reader.h"
#include <array>
#include <filesystem>
#include <memory>
#include <queue>
#include <tl/optional.hpp>

/*!
 * @brief 効果音の読み込みと再生を管理する
 */
class AngbandSound {
public:
    AngbandSound(const AngbandSound &) = delete;
    AngbandSound(AngbandSound &&) = delete;
    AngbandSound &operator=(const AngbandSound &) = delete;
    AngbandSound &operator=(AngbandSound &&) = delete;
    ~AngbandSound();

    static AngbandSound &get_instance();

    void set_directory(const std::filesystem::path &directory);
    const std::filesystem::path &get_directory() const;
    void change_mode(bool new_mode);
    void finalize();
    int play(int val, int volume);

private:
    AngbandSound() = default;

    struct SoundResource;

    void load_prefs();
    bool play_file(const std::filesystem::path &path, int volume);

    static AngbandSound instance;

    bool prefs_loaded = false; //!< 設定を読み終えた
    std::filesystem::path sound_directory; //!< 効果音ファイルのディレクトリ
    tl::optional<CfgData> cfg; //!< sound.cfg の内容
    std::queue<std::unique_ptr<SoundResource>> sound_queue; //!< 再生中の効果音。終わったものから捨てる
};

//! 音量 100%,90%,…,10% それぞれに割り当てる実際の値(効果音の音声データの振幅を volume/SOUND_VOLUME_MAX 倍する)
constexpr std::array<int, 10> SOUND_VOLUME_TABLE = { { 1000, 800, 600, 450, 350, 250, 170, 100, 50, 20 } };
constexpr auto SOUND_VOLUME_MAX = SOUND_VOLUME_TABLE.front();
