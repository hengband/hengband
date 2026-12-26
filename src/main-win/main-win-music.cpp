/*!
 * @file main-win-music.cpp
 * @brief Windows版の BGM
 */

#include "main-win/main-win-music.h"

#include "main-win/main-win-utils.h"
#include "term/z-term.h"
#include "util/enum-converter.h"
#include <digitalv.h>

// 波形は使わない。MCI はヘッダの mciapi.h から使うので、mmsystem.h の宣言と重ならないように消す。
#define MMNODRV
#define MMNOWAVE
#define MMNOMIDI
#define MMNOAUX
#define MMNOTIMER
#define MMNOJOY
#define MMNOMCI
#define MMNOMMIO
#include <mmsystem.h>

namespace {

/*!
 * @brief 場面の選曲が、再生を関数ポインタで呼ぶ入口
 * @param type BGM の種類
 * @param val 種類ごとの番号
 * @return 再生の要求を受け付けたか
 */
bool play_requested(int type, int val)
{
    return AngbandMusic::get_instance().play(type, val);
}

}

AngbandMusic AngbandMusic::instance;

/*!
 * @brief 共有している BGM を返す
 * @return プロセスに 1 つある BGM
 */
AngbandMusic &AngbandMusic::get_instance()
{
    return instance;
}

/*!
 * @brief 曲ファイルのディレクトリを覚える
 * @param directory xtra/music のパス
 */
void AngbandMusic::set_directory(const std::filesystem::path &directory)
{
    this->music_directory = directory;
}

/*!
 * @brief 曲ファイルのディレクトリを返す
 * @return xtra/music のパス
 */
const std::filesystem::path &AngbandMusic::get_directory() const
{
    return this->music_directory;
}

/*!
 * @brief 非アクティブのときに再生を止めるかを返す
 * @return 止めるなら true
 */
bool AngbandMusic::pauses_when_inactive() const
{
    return this->pause_when_inactive;
}

/*!
 * @brief 非アクティブのときに再生を止めるかを覚える
 * @param pauses 止めるなら true
 */
void AngbandMusic::set_pauses_when_inactive(bool pauses)
{
    this->pause_when_inactive = pauses;
}

/*!
 * @brief 曲のディレクトリから、装置種別と曲の一覧を読む
 */
void AngbandMusic::load_prefs()
{
    const auto reader = create_music_cfg_reader(this->music_directory);
    constexpr auto size = 256;
    char configured_type[size];
    GetPrivateProfileStringA("Device", "type", "MPEGVideo", configured_type, size, reader.get_cfg_path().string().data());
    this->device_type = to_wchar(configured_type).wc_str();
    this->cfg = read_music_cfg(reader);
}

/*!
 * @brief 設定を一度だけ読む
 * @details 起動時と、メニューで BGM をオンにしたときに呼ぶ。
 */
void AngbandMusic::init()
{
    if (this->prefs_loaded) {
        return;
    }

    this->load_prefs();
    this->prefs_loaded = true;
}

/*!
 * @brief MCI の通知先ウィンドウを覚える
 * @param window 通知を受け取るウィンドウ
 */
void AngbandMusic::setup_mci(HWND window)
{
    this->open_parms.dwCallback = (DWORD)window;
    this->play_parms.dwCallback = (DWORD)window;
}

/*!
 * @brief 再生を止め、開いている装置を閉じる
 */
void AngbandMusic::stop()
{
    mciSendCommandW(this->open_parms.wDeviceID, MCI_STOP, MCI_WAIT, 0);
    mciSendCommandW(this->open_parms.wDeviceID, MCI_CLOSE, MCI_WAIT, 0);
    this->current_music.reset();
}

/*!
 * @brief BGM を再生する
 * @param type BGM の種類。MUSIC_MUTE の番号なら止める
 * @param val 種類ごとの番号
 * @return 再生を始めるか、同じ曲を鳴らし続けるか、停止できたなら true
 * @details ファイルを開く通知が来てから、on_mci_notify() が再生を始める。
 */
bool AngbandMusic::play(int type, int val)
{
    if (type == enum2i(TerminalRequest::MUSIC_MUTE)) {
        this->stop();
        return true;
    }

    const auto [result, path_music] = this->current_music.request(this->cfg, this->music_directory, i2enum<TerminalRequest>(type), val);
    if (result != MusicRequestResult::START) {
        return result == MusicRequestResult::ALREADY_PLAYING;
    }

    const auto path_music_str = path_music.wstring();
    this->open_parms.lpstrDeviceType = this->device_type.data();
    this->open_parms.lpstrElementName = path_music_str.data();
    mciSendCommandW(this->open_parms.wDeviceID, MCI_STOP, MCI_WAIT, 0);
    mciSendCommandW(this->open_parms.wDeviceID, MCI_CLOSE, MCI_WAIT, 0);
    mciSendCommandW(this->open_parms.wDeviceID, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_ELEMENT | MCI_NOTIFY, (DWORD) & this->open_parms);
    return true;
}

/*!
 * @brief 場面に合う BGM を選んで再生する
 * @param val 場面の番号
 */
void AngbandMusic::play_scene(int val)
{
    play_music_for_scene(val, play_requested);
}

/*!
 * @brief 再生を一時停止する
 */
void AngbandMusic::pause()
{
    mciSendCommandW(this->open_parms.wDeviceID, MCI_PAUSE, MCI_WAIT, 0);
}

/*!
 * @brief 一時停止した再生を再開する
 */
void AngbandMusic::resume()
{
    mciSendCommandW(this->open_parms.wDeviceID, MCI_RESUME, MCI_WAIT, 0);
}

/*!
 * @brief 再生中の音量を変える
 * @param volume MCI に渡す音量。無音のときは何もしない
 */
void AngbandMusic::set_volume(int volume)
{
    if (this->current_music.is_mute()) {
        return;
    }

    MCI_DGV_SETAUDIO_PARMSW mci_vol{};
    mci_vol.dwItem = MCI_DGV_SETAUDIO_VOLUME;
    mci_vol.dwValue = volume;
    mciSendCommandW(
        this->open_parms.wDeviceID,
        MCI_SETAUDIO,
        MCI_DGV_SETAUDIO_ITEM | MCI_DGV_SETAUDIO_VALUE,
        (DWORD)&mci_vol);
}

/*!
 * @brief MCI の通知を受ける
 * @param flags 通知の種類
 * @param device_id 通知してきた装置
 * @param volume 繰り返し再生に合わせる音量
 * @details 再生が終わったら音量を合わせて、先頭から繰り返す。
 */
void AngbandMusic::on_mci_notify(WPARAM flags, LONG device_id, int volume)
{
    if (flags != MCI_NOTIFY_SUCCESSFUL) {
        return;
    }

    this->set_volume(volume);
    mciSendCommandW(device_id, MCI_SEEK, MCI_SEEK_TO_START | MCI_WAIT, 0);
    mciSendCommandW(device_id, MCI_PLAY, MCI_NOTIFY, (DWORD) & this->play_parms);
}
