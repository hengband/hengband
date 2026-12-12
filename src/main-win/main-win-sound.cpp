/*!
 * @file main-win-sound.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief Windows版固有実装(効果音)
 */

#define NOMINMAX
#include <windows.h>

#include "game-option/special-options.h"
#include "main-win/main-win-define.h"
#include "main-win/main-win-sound.h"
#include "main-win/main-win-utils.h"
#include "main/cfg-reader.h"
#include "main/sound-config.h"
#include <cstdint>
#include <memory>
#include <mmsystem.h>
#include <queue>
#include <span>
#include <vector>

/*
 * Directory name
 */
std::filesystem::path ANGBAND_DIR_XTRA_SOUND;

/*
 * "sound.cfg" data
 */
tl::optional<CfgData> sound_cfg_data;

/*!
 * 効果音データ
 */
struct sound_res {
    sound_res(std::vector<uint8_t> &&_buf)
        : buf(std::move(_buf))
    {
        this->wh.lpData = reinterpret_cast<LPSTR>(this->buf.data());
        this->wh.dwBufferLength = this->buf.size();
        this->wh.dwFlags = 0;
    }
    sound_res(const sound_res &) = delete;
    sound_res &operator=(const sound_res &) = delete;

    ~sound_res()
    {
        if (this->hwo == nullptr) {
            return;
        }

        ::waveOutReset(this->hwo);
        ::waveOutUnprepareHeader(this->hwo, &this->wh, sizeof(WAVEHDR));
        ::waveOutClose(this->hwo);
    }

    HWAVEOUT hwo = NULL;
    /*!
     * PCMデータバッファ
     */
    std::vector<uint8_t> buf;
    WAVEHDR wh{};

    /*!
     * 再生完了判定
     * @retval true 完了
     * @retval false 再生中
     */
    bool isDone() const
    {
        return (this->hwo == NULL) || (this->wh.dwFlags & WHDR_DONE);
    }
};

/*!
 * 効果音リソースの管理キュー
 */
std::queue<std::unique_ptr<sound_res>> sound_queue;

/*!
 * @brief PCMデータの振幅を変調する
 *
 * 引数で与えられたPCMデータの振幅を mult/div 倍に変調する。
 * PCMデータのサンプリングビット数は bits_per_sample 引数で指定する。
 * 変調した値がサンプリングビット数で表現可能な範囲に収まらない場合は表現可能な範囲の最大値/最小値に制限する。
 * サンプリングビット数で有効なのは 8 か 16 のみであり、それ以外の値が指定された場合はなにも行わない。
 *
 * @param bits_per_sample PCMデータのサンプリングビット数 (8 or 16)
 * @param pcm_buf PCMデータ
 * @param mult 振幅変調倍率 mult/div の mult
 * @param div 振幅変調倍率 mult/div の div
 */
static void modulate_amplitude(int bits_per_sample, std::span<uint8_t> pcm_buf, int mult, int div)
{
    auto modulate = [mult, div](auto sample, int standard = 0) {
        using sample_t = decltype(sample);
        constexpr auto min = std::numeric_limits<sample_t>::min();
        constexpr auto max = std::numeric_limits<sample_t>::max();
        const auto diff = sample - standard;
        const auto modulated_sample = std::clamp<int>(standard + diff * mult / div, min, max);
        return static_cast<sample_t>(modulated_sample);
    };

    switch (bits_per_sample) {
    case 8:
        for (auto &sample : pcm_buf) {
            sample = modulate(sample, 128);
        }
        break;

    case 16:
        for (auto i = 0; i < std::ssize(pcm_buf) - 1; i += 2) {
            const auto sample = static_cast<int16_t>(pcm_buf[i] | (pcm_buf[i + 1] << 8));
            const auto modulated_sample = static_cast<uint16_t>(modulate(sample));
            pcm_buf[i + 1] = modulated_sample >> 8;
            pcm_buf[i] = modulated_sample & 0xff;
        }
        break;

    default:
        break;
    }
}

/*!
 * 効果音の再生と管理キューへの追加.
 *
 * @param wf WAVEFORMATEXへのポインタ
 * @param buf PCMデータバッファ
 * @retval true 正常に処理された
 * @retval false 処理エラー
 */
static bool add_sound_queue(const WAVEFORMATEX *wf, std::vector<uint8_t> &&buf, int volume)
{
    if (buf.empty()) {
        return false;
    }

    // 再生完了データをキューから削除する
    while (!sound_queue.empty()) {
        if (!sound_queue.front()->isDone()) {
            break;
        }
        sound_queue.pop();
    }

    modulate_amplitude(wf->wBitsPerSample, buf, volume, SOUND_VOLUME_MAX);

    auto res = std::make_unique<sound_res>(std::move(buf));

    if (auto mr = ::waveOutOpen(&res->hwo, WAVE_MAPPER, wf, NULL, NULL, CALLBACK_NULL); mr != MMSYSERR_NOERROR) {
        return false;
    }
    if (auto mr = ::waveOutPrepareHeader(res->hwo, &res->wh, sizeof(WAVEHDR)); mr != MMSYSERR_NOERROR) {
        return false;
    }
    if (auto mr = ::waveOutWrite(res->hwo, &res->wh, sizeof(WAVEHDR)); mr != MMSYSERR_NOERROR) {
        return false;
    }

    sound_queue.push(std::move(res));
    while (sound_queue.size() >= 16) {
        sound_queue.pop();
    }

    return true;
}

/*!
 * WAVファイルの読み込み
 */
class wav_reader {
public:
    wav_reader()
        : hmmio(NULL)
    {
    }
    wav_reader(const wav_reader &) = delete;
    wav_reader &operator=(const wav_reader &) = delete;

    ~wav_reader()
    {
        close();
    }

    /*!
     * WAVファイルを開く
     *
     * @param path ファイルパス
     * @retval true 正常に処理された
     * @retval false 処理エラー
     */
    bool open(const std::filesystem::path &path);

    /*!
     * PCMデータ取得
     *
     * @return PCMデータ
     */
    std::vector<uint8_t> retrieve_data();

    const WAVEFORMATEX *get_waveformat() const
    {
        return &waveformatex;
    }
    void close();

protected:
    HMMIO hmmio;
    MMCKINFO riff_chunk{};
    MMCKINFO fmt_chunk{};
    WAVEFORMATEX waveformatex{};
    MMCKINFO data_chunk{};
    std::vector<uint8_t> buffer;
};

bool wav_reader::open(const std::filesystem::path &path)
{
    close();

    this->hmmio = ::mmioOpenW(path.wstring().data(), NULL, MMIO_READ);
    if (this->hmmio == NULL) {
        return false;
    }

    MMRESULT mmresult;
    LONG read_size;
    LONG readed_size;

    this->riff_chunk.fccType = mmioFOURCC('W', 'A', 'V', 'E');
    mmresult = ::mmioDescend(this->hmmio, &this->riff_chunk, NULL, MMIO_FINDRIFF);
    if (mmresult != MMSYSERR_NOERROR) {
        return false;
    }

    this->fmt_chunk.ckid = mmioFOURCC('f', 'm', 't', ' ');
    mmresult = ::mmioDescend(this->hmmio, &this->fmt_chunk, &this->riff_chunk, MMIO_FINDCHUNK);
    if (mmresult != MMSYSERR_NOERROR) {
        return false;
    }

    if (this->fmt_chunk.cksize > sizeof(this->waveformatex)) {
        return false;
    }
    read_size = this->fmt_chunk.cksize;
    readed_size = ::mmioRead(this->hmmio, (HPSTR) & this->waveformatex, read_size);
    if (readed_size != read_size) {
        return false;
    }
    if (this->waveformatex.wFormatTag != WAVE_FORMAT_PCM) {
        return false;
    }
    mmresult = ::mmioAscend(this->hmmio, &this->fmt_chunk, 0);
    if (mmresult != MMSYSERR_NOERROR) {
        return false;
    }

    this->data_chunk.ckid = mmioFOURCC('d', 'a', 't', 'a');
    mmresult = ::mmioDescend(this->hmmio, &this->data_chunk, &riff_chunk, MMIO_FINDCHUNK);
    if (mmresult != MMSYSERR_NOERROR) {
        return false;
    }

    this->buffer.resize(data_chunk.cksize);
    read_size = this->data_chunk.cksize;
    readed_size = ::mmioRead(this->hmmio, reinterpret_cast<HPSTR>(this->buffer.data()), read_size);
    if (readed_size != read_size) {
        return false;
    }

    return true;
}

std::vector<uint8_t> wav_reader::retrieve_data()
{
    return std::move(this->buffer);
}

void wav_reader::close()
{
    this->buffer.clear();
    if (this->hmmio != NULL) {
        ::mmioClose(this->hmmio, 0);
        this->hmmio = NULL;
    }
}

/*!
 * 指定ファイルを再生する
 *
 * @param path ファイルパス
 * @retval true 正常に処理された
 * @retval false 処理エラー
 */
static bool play_sound_impl(const std::filesystem::path &path, int volume)
{
    wav_reader reader;
    if (!reader.open(path)) {
        return false;
    }

    return add_sound_queue(reader.get_waveformat(), reader.retrieve_data(), volume);
}

/*!
 * @brief 効果音の設定を読み込む。
 * @details
 * "sound_debug.cfg"ファイルを優先して読み込む。無ければ"sound.cfg"ファイルを読み込む。
 */
void load_sound_prefs(void)
{
    sound_cfg_data = read_sound_cfg(ANGBAND_DIR_XTRA_SOUND);
}

/*!
 * @brief 効果音の終了処理
 */
void finalize_sound(void)
{
    while (!sound_queue.empty()) {
        sound_queue.pop();
    }
}

/*!
 * @brief 指定の効果音を鳴らす。
 * @param val see SoundKind
 * @retval 0 正常終了
 * @retval 1 設定なし
 * @retval -1 PlaySoundの戻り値が正常終了以外
 */
int play_sound(int val, int volume)
{
    const auto path = choose_sound_file(sound_cfg_data, ANGBAND_DIR_XTRA_SOUND, val);
    if (!path) {
        return 1;
    }

    if (play_sound_impl(*path, volume)) {
        return 0;
    }

    return -1;
}

/*!
 * @brief Initialize sound
 */
static void init_sound()
{
    // Flag set once "sound" has been initialized
    static bool can_use_sound = false;

    if (!can_use_sound) {
        load_sound_prefs();
        can_use_sound = true;
    }
}

/*!
 * @brief Change sound mode
 * @param new_mode bool
 */
void change_sound_mode(bool new_mode)
{
    use_sound = new_mode;
    if (use_sound) {
        init_sound();
    }
}
