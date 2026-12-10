/*!
 * @file main-win-music.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief Windows版固有実装(BGM)
 */

#include "main-win/main-win-music.h"
#include <mciapi.h>

#include "main-win/main-win-define.h"
#include "main-win/main-win-utils.h"
#include "main/cfg-reader.h"
#include "main/music-config.h"
#include "term/z-term.h"
#include <digitalv.h>
#include <string>

// 波形は使わない。MCI は上の mciapi.h から使うので、mmsystem.h の宣言と重ならないように消す。
#define MMNODRV
#define MMNOWAVE
#define MMNOMIDI
#define MMNOAUX
#define MMNOTIMER
#define MMNOJOY
#define MMNOMCI
#define MMNOMMIO
#include <mmsystem.h>

bool use_pause_music_inactive = false;
static CurrentMusic current_music;

MCI_OPEN_PARMSW mci_open_parms;
MCI_PLAY_PARMS mci_play_parms;
std::wstring mci_device_type;

/*
 * Directory name
 */
std::filesystem::path ANGBAND_DIR_XTRA_MUSIC;

/*
 * "music.cfg" data
 */
tl::optional<CfgData> music_cfg_data;

namespace main_win_music {

/*!
 * @brief BGMの設定を読み込む。
 * @details
 * "music_debug.cfg"ファイルを優先して読み込む。無ければ"music.cfg"ファイルを読み込む。
 */
void load_music_prefs()
{
    const auto reader = create_music_cfg_reader(ANGBAND_DIR_XTRA_MUSIC);
    constexpr auto size = 256;
    char device_type[size];
    GetPrivateProfileStringA("Device", "type", "MPEGVideo", device_type, size, reader.get_cfg_path().string().data());
    mci_device_type = to_wchar(device_type).wc_str();

    music_cfg_data = read_music_cfg(reader);
}

/*
 * Stop a music
 */
void stop_music()
{
    mciSendCommandW(mci_open_parms.wDeviceID, MCI_STOP, MCI_WAIT, 0);
    mciSendCommandW(mci_open_parms.wDeviceID, MCI_CLOSE, MCI_WAIT, 0);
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

    const auto path_music_str = path_music.wstring();
    mci_open_parms.lpstrDeviceType = mci_device_type.data();
    mci_open_parms.lpstrElementName = path_music_str.data();
    mciSendCommandW(mci_open_parms.wDeviceID, MCI_STOP, MCI_WAIT, 0);
    mciSendCommandW(mci_open_parms.wDeviceID, MCI_CLOSE, MCI_WAIT, 0);
    mciSendCommandW(mci_open_parms.wDeviceID, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_ELEMENT | MCI_NOTIFY, (DWORD)&mci_open_parms);
    // Send MCI_PLAY in the notification event once MCI_OPEN is completed
    return true;
}

/*
 * Pause a music
 */
void pause_music(void)
{
    mciSendCommandW(mci_open_parms.wDeviceID, MCI_PAUSE, MCI_WAIT, 0);
}

/*
 * Resume a music
 */
void resume_music(void)
{
    mciSendCommandW(mci_open_parms.wDeviceID, MCI_RESUME, MCI_WAIT, 0);
}

/*
 * Play a music matches a situation
 */
void play_music_scene(int val)
{
    play_music_for_scene(val, play_music);
}

void set_music_volume(int volume)
{
    if (current_music.is_mute()) {
        return;
    }

    MCI_DGV_SETAUDIO_PARMSW mci_vol{};
    mci_vol.dwItem = MCI_DGV_SETAUDIO_VOLUME;
    mci_vol.dwValue = volume;
    mciSendCommandW(
        mci_open_parms.wDeviceID,
        MCI_SETAUDIO,
        MCI_DGV_SETAUDIO_ITEM | MCI_DGV_SETAUDIO_VALUE,
        (DWORD)&mci_vol);
}

/*
 * Notify event
 */
void on_mci_notify(WPARAM wFlags, LONG lDevID, int volume)
{
    if (wFlags == MCI_NOTIFY_SUCCESSFUL) {
        // play a music (repeat)
        set_music_volume(volume);
        mciSendCommandW(lDevID, MCI_SEEK, MCI_SEEK_TO_START | MCI_WAIT, 0);
        mciSendCommandW(lDevID, MCI_PLAY, MCI_NOTIFY, (DWORD)&mci_play_parms);
    }
}

}

/*!
 * @brief Initialize music
 */
void init_music()
{
    // Flag set once "music" has been initialized
    static bool can_use_music = false;

    if (!can_use_music) {
        main_win_music::load_music_prefs();
        can_use_music = true;
    }
}

/*!
 * @brief MCI用設定の初期化
 * @param hWnd MCI コマンドのコールバックウィンドウ
 */
void setup_mci(HWND hWnd)
{
    mci_open_parms.dwCallback = (DWORD)hWnd;
    mci_play_parms.dwCallback = (DWORD)hWnd;
}
