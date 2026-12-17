/*!
 * @file main-win-sound.cpp
 * @date 2026/12/11
 * @author Hourier
 * @brief Windows版の効果音
 */

#define NOMINMAX
#include <windows.h>

#include "game-option/special-options.h"
#include "main-win/main-win-sound.h"
#include "main/sound-config.h"
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <limits>
#include <mmsystem.h>
#include <span>
#include <vector>

/*!
 * @brief 再生中の PCM と、開いている波形装置
 */
struct AngbandSound::SoundResource {
    SoundResource(std::vector<uint8_t> &&samples)
        : buf(std::move(samples))
    {
        this->wh.lpData = reinterpret_cast<LPSTR>(this->buf.data());
        this->wh.dwBufferLength = this->buf.size();
        this->wh.dwFlags = 0;
    }
    SoundResource(const SoundResource &) = delete;
    SoundResource &operator=(const SoundResource &) = delete;

    ~SoundResource()
    {
        if (this->hwo == nullptr) {
            return;
        }

        ::waveOutReset(this->hwo);
        ::waveOutUnprepareHeader(this->hwo, &this->wh, sizeof(WAVEHDR));
        ::waveOutClose(this->hwo);
    }

    HWAVEOUT hwo = NULL;
    std::vector<uint8_t> buf; //!< PCMデータバッファ
    WAVEHDR wh{};

    /*!
     * @brief 再生が終わったかを返す
     * @return 装置が無い、または再生が終わっていれば true
     */
    bool is_done() const
    {
        return (this->hwo == NULL) || (this->wh.dwFlags & WHDR_DONE);
    }
};

/*!
 * @brief WAVファイルの読み込み
 */
class WavReader {
public:
    WavReader()
        : hmmio(NULL)
    {
    }
    WavReader(const WavReader &) = delete;
    WavReader &operator=(const WavReader &) = delete;

    ~WavReader()
    {
        close();
    }

    /*!
     * @brief WAVファイルを開く
     * @param path ファイルパス
     * @return 開けて PCM を読めれば true
     */
    bool open(const std::filesystem::path &path);

    /*!
     * @brief 読んだ PCM を返す
     * @return PCMデータ
     */
    std::vector<uint8_t> retrieve_data();

    const WAVEFORMATEX *get_waveformat() const
    {
        return &this->waveformatex;
    }
    void close();

private:
    HMMIO hmmio;
    MMCKINFO riff_chunk{};
    MMCKINFO fmt_chunk{};
    WAVEFORMATEX waveformatex{};
    MMCKINFO data_chunk{};
    std::vector<uint8_t> buffer;
};

namespace {

/*!
 * @brief PCMデータの振幅を変調する
 * @param bits_per_sample PCMデータのサンプリングビット数。8 か 16 以外は変えない
 * @param pcm_buf PCMデータ
 * @param mult 振幅変調倍率 mult/div の mult
 * @param div 振幅変調倍率 mult/div の div
 * @details 変調した値が表現できる範囲を外れたら、その範囲の端に収める。
 */
void modulate_amplitude(int bits_per_sample, std::span<uint8_t> pcm_buf, int mult, int div)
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
            pcm_buf[i + 1] = static_cast<uint8_t>(modulated_sample >> 8);
            pcm_buf[i] = static_cast<uint8_t>(modulated_sample & 0xff);
        }
        break;
    default:
        break;
    }
}

}

AngbandSound::~AngbandSound() = default;

AngbandSound AngbandSound::instance;

/*!
 * @brief 共有している効果音を返す
 * @return プロセスに 1 つある効果音
 */
AngbandSound &AngbandSound::get_instance()
{
    return instance;
}

/*!
 * @brief 効果音ファイルのディレクトリを覚える
 * @param directory xtra/sound のパス
 */
void AngbandSound::set_directory(const std::filesystem::path &directory)
{
    this->sound_directory = directory;
}

/*!
 * @brief 効果音ファイルのディレクトリを返す
 * @return xtra/sound のパス
 */
const std::filesystem::path &AngbandSound::get_directory() const
{
    return this->sound_directory;
}

/*!
 * @brief 効果音のディレクトリから、鳴らすファイルの一覧を読む
 */
void AngbandSound::load_prefs()
{
    this->cfg = read_sound_cfg(this->sound_directory);
}

/*!
 * @brief 効果音のオンオフを反映する
 * @param new_mode オンなら true
 * @details オンにしたときだけ、設定を一度読む。
 */
void AngbandSound::change_mode(bool new_mode)
{
    use_sound = new_mode;
    if (!use_sound || this->prefs_loaded) {
        return;
    }

    this->load_prefs();
    this->prefs_loaded = true;
}

/*!
 * @brief 再生中の効果音を止めて、装置を閉じる
 */
void AngbandSound::finalize()
{
    while (!this->sound_queue.empty()) {
        this->sound_queue.pop();
    }
}

/*!
 * @brief 指定の効果音を鳴らす
 * @param val 効果音の種類
 * @param volume SOUND_VOLUME_TABLE の値
 * @return 鳴らせたら 0。設定が無ければ 1。再生に失敗したら -1
 */
int AngbandSound::play(int val, int volume)
{
    const auto path = choose_sound_file(this->cfg, this->sound_directory, val);
    if (!path) {
        return 1;
    }

    if (this->play_file(*path, volume)) {
        return 0;
    }

    return -1;
}

bool WavReader::open(const std::filesystem::path &path)
{
    this->close();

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
    mmresult = ::mmioDescend(this->hmmio, &this->data_chunk, &this->riff_chunk, MMIO_FINDCHUNK);
    if (mmresult != MMSYSERR_NOERROR) {
        return false;
    }

    this->buffer.resize(this->data_chunk.cksize);
    read_size = this->data_chunk.cksize;
    readed_size = ::mmioRead(this->hmmio, reinterpret_cast<HPSTR>(this->buffer.data()), read_size);
    if (readed_size != read_size) {
        return false;
    }

    return true;
}

std::vector<uint8_t> WavReader::retrieve_data()
{
    return std::move(this->buffer);
}

void WavReader::close()
{
    this->buffer.clear();
    if (this->hmmio != NULL) {
        ::mmioClose(this->hmmio, 0);
        this->hmmio = NULL;
    }
}

/*!
 * @brief WAV を読んで再生キューへ加える
 * @param path 効果音ファイル
 * @param volume SOUND_VOLUME_TABLE の値
 * @return 再生を始められれば true
 */
bool AngbandSound::play_file(const std::filesystem::path &path, int volume)
{
    WavReader reader;
    if (!reader.open(path)) {
        return false;
    }

    auto buf = reader.retrieve_data();
    const auto *format = reader.get_waveformat();
    if (buf.empty()) {
        return false;
    }

    while (!this->sound_queue.empty()) {
        if (!this->sound_queue.front()->is_done()) {
            break;
        }
        this->sound_queue.pop();
    }

    modulate_amplitude(format->wBitsPerSample, buf, volume, SOUND_VOLUME_MAX);

    auto res = std::make_unique<SoundResource>(std::move(buf));
    if (const auto opened = ::waveOutOpen(&res->hwo, WAVE_MAPPER, format, NULL, NULL, CALLBACK_NULL); opened != MMSYSERR_NOERROR) {
        return false;
    }
    if (const auto prepared = ::waveOutPrepareHeader(res->hwo, &res->wh, sizeof(WAVEHDR)); prepared != MMSYSERR_NOERROR) {
        return false;
    }
    if (const auto wrote = ::waveOutWrite(res->hwo, &res->wh, sizeof(WAVEHDR)); wrote != MMSYSERR_NOERROR) {
        return false;
    }

    this->sound_queue.push(std::move(res));
    while (this->sound_queue.size() >= 16) {
        this->sound_queue.pop();
    }

    return true;
}
