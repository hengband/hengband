/*!
 * @file record-play-movie.cpp
 * @brief 録画・再生機能
 */

#include "io/record-play-movie.h"
#include "cmd-io/cmd-dump.h"
#include "cmd-visual/cmd-draw.h"
#include "core/asking-player.h"
#include "io/files-util.h"
#include "io/signal-handlers.h"
#include "locale/character-encoding.h"
#include "locale/multibyte-char.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "util/angband-files.h"
#include "util/enum-converter.h"
#include "view/display-messages.h"
#include <algorithm>
#include <cstdint>
#include <fmt/format.h>
#include <sstream>
#include <string_view>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
constexpr DWORD WAIT = 100;
#define FD_SYS_READ(fd, buf, n) _read((fd), (buf), (n))
#else
#include "system/h-basic.h"
#ifdef HAVE_SYS_TIME_H
#include <sys/time.h>
#endif
#define FD_SYS_READ(fd, buf, n) read((fd), (buf), (n))
constexpr auto WAIT = 100 * 1000; /* ブラウズ側のウエイト(us単位) */
#endif

constexpr auto RINGBUF_SIZE = 1024 * 1024;
constexpr auto FRESH_QUEUE_SIZE = 4096;
constexpr auto RECVBUF_SIZE = 1024;

/* 「n」、「t」、および「w」コマンドでは、長さが「signed char」に配置されるときに負の値を回避するために、これよりも長い長さを使用しないでください。 */
constexpr auto SPLIT_MAX = 127;
constexpr auto SPLIT_SIZE = SPLIT_MAX + 1;

static int64_t epoch_time; //!< バッファ開始時刻 (100ms 単位)。Unix の秒に 10 を掛けた値は 32bit に収まらない
static int browse_delay; /* 表示するまでの時間(100ms単位)(この間にラグを吸収する) */
static int movie_fd;
static int movie_mode;

/* 描画する時刻を覚えておくキュー構造体 */
static struct {
    int time[FRESH_QUEUE_SIZE];
    int next;
    int tail;
} fresh_queue;

/* リングバッファ構造体 */
static struct {
    std::vector<char> buf{};
    int wptr = 0;
    int rptr = 0;
    int inlen = 0;
} ring;

namespace {
std::pair<int, int> playback_xy_offset = { 0, 0 };
std::shared_ptr<TerminalFrontendOperationsBase> saved_operations;
}

static void disable_chuukei_server(void)
{
    angband_terms[0]->frontend = saved_operations;
}

/* ANSI Cによればstatic変数は0で初期化されるが一応初期化する */
static void init_buffer(void)
{
    fresh_queue.next = fresh_queue.tail = 0;
    ring.wptr = ring.rptr = ring.inlen = 0;
    fresh_queue.time[0] = 0;
    ring.buf.resize(RINGBUF_SIZE);
    playback_xy_offset = { 0, 0 };
}

/* 現在の時間を100ms単位で取得する */
static int64_t get_current_time(void)
{
#ifdef _WIN32
    return timeGetTime() / 100;
#else
    struct timeval tv;
    gettimeofday(&tv, nullptr);

    return tv.tv_sec * 10 + tv.tv_usec / 100000;
#endif
}

static void ring_append(std::string_view src)
{
    if (src.empty()) {
        return;
    }

    const auto room = static_cast<size_t>(RINGBUF_SIZE - ring.wptr);
    const auto first = std::min(src.size(), room);
    std::copy_n(src.begin(), first, ring.buf.begin() + ring.wptr);

    if (first == src.size()) {
        ring.wptr += static_cast<int>(first);
        if (ring.wptr == RINGBUF_SIZE) {
            ring.wptr = 0;
        }
        return;
    }

    const auto rest = src.size() - first;
    std::copy_n(src.begin() + first, rest, ring.buf.begin());
    ring.wptr = static_cast<int>(rest);
}

static void ring_append_nul()
{
    ring.buf[ring.wptr] = '\0';
    ring.wptr = (ring.wptr + 1) % RINGBUF_SIZE;
}

/*!
 * @brief リングバッファにヘッダとペイロードを追加する
 * @param header ヘッダ
 * @param payload ペイロード (オプション)
 * @return ペイロード追加の成否
 */
static bool insert_ringbuf(std::string_view header, std::string_view payload = {})
{
    if (movie_mode) {
        if (fd_write(movie_fd, header.data(), header.length()) != 0) {
            return false;
        }

        if (!payload.empty() && (fd_write(movie_fd, payload.data(), payload.length()) != 0)) {
            return false;
        }

        return fd_write(movie_fd, "", 1) == 0;
    }

    const auto all_length = header.size() + payload.size();
    if (ring.inlen + static_cast<int>(all_length) + 1 >= RINGBUF_SIZE) {
        return false;
    }

    ring_append(header);
    ring_append(payload);
    ring_append_nul();
    ring.inlen += static_cast<int>(all_length) + 1;
    return true;
}

/*!
 * @brief 送る文字列が同じ ASCII の文字の繰り返しかどうか調べる
 * @param str 送る文字列 (通信上の文字コード)
 * @param len バイト数
 * @details 通信上の文字コードは EUC-JP で、ASCII でないバイトは全角文字の一部なので、繰り返しとみなさない
 */
static bool string_is_repeat(std::string_view str, int len)
{
    if ((len < 2) || (str.size() < static_cast<size_t>(len)) || (static_cast<unsigned char>(str.front()) >= 0x80)) {
        return false;
    }

    const auto first = str.front();
    for (auto i = 1; i < len; ++i) {
        if (str[static_cast<size_t>(i)] != first) {
            return false;
        }
    }

    return true;
}

#ifdef JP
/* マルチバイト文字を分割せずに str を分割する長さを len 以下で返す */
static int find_split(std::string_view str, int len)
{
    // 内部の文字コードは UTF-8 だが、str は常に通信上の文字コード (EUC-JP) としてエンコードされる
    if (len <= 0) {
        return 0;
    }

    const auto limit = std::min(static_cast<size_t>(len), str.size());
    size_t index = 0;
    while (index < limit) {
        const auto char_length = legacy_lead_byte_length(str[index], CharacterEncoding::EUC_JP);
        if (index + char_length > limit) {
            break;
        }

        index += char_length;
    }

    return static_cast<int>(index);
}
#endif

/*!
 * @brief レコードに書き込もうとしている座標情報から、桁と行のオフセット値を更新するレコードを送信する
 * @param column 判定する桁
 * @param row 判定する行
 * @force_update trueなら算出されたオフセットが前回呼び出し時と同値でも書き込む
 */
static void send_offset_update(int column, int row, bool force_update = false)
{
    static std::pair<int, int> last_xy_offset = { 0, 0 };

    std::pair<int, int> recording_xy_offset = { column / SPLIT_SIZE, row / SPLIT_SIZE };
    if (recording_xy_offset != last_xy_offset || force_update) {
        insert_ringbuf(fmt::format("o{:c}{:c}", recording_xy_offset.first + 1, recording_xy_offset.second + 1));
        last_xy_offset = recording_xy_offset;
    }
}

static void send_text_to_chuukei_server(int column, int row, int cell_count, TERM_COLOR col, std::string_view str)
{
    // 通信上の文字コードは EUC-JP で、全角文字を 2 バイトとして扱う。送る文字列のバイト数はマス数 cell_count と等しくなる
#ifdef JP
    // 日本語の表示は最初の NUL までなので、記録もそこまでにする
    // UTF-8 として正しくないバイトを含む文字列では、マスへの分け方と変換した後のバイト数がずれることがあるので、cell_count バイトにそろえる
    // 右端の桁の全角文字のように、末尾で途中から切れる全角文字は空白にする
    const auto terminated = str.find('\0');
    const auto source = (terminated == std::string_view::npos) ? str : str.substr(0, terminated);
    auto buffer = utf8_to_euc_keeping_width(source);
    buffer.resize(static_cast<size_t>(cell_count), ' ');
    std::fill(buffer.begin() + find_split(buffer, cell_count), buffer.end(), ' ');
    auto payload = std::string_view(buffer);
    // 描画も記録と同じく、最初の NUL までにする
    const auto display = source;
#else
    auto payload = str;
    const auto display = str;
#endif

    if (cell_count == 1) {
        send_offset_update(column, row);
        const auto head = payload.empty() ? '\0' : payload.front();
        insert_ringbuf(fmt::format("s{:c}{:c}{:c}{:c}", (column % SPLIT_SIZE) + 1, (row % SPLIT_SIZE) + 1, col, head));
        saved_operations->draw_text(column, row, cell_count, col, display);
        return;
    }

    if (string_is_repeat(payload, cell_count)) {
        auto record_column = column;
        auto rb_len = cell_count;
        while (rb_len > SPLIT_MAX) {
            send_offset_update(record_column, row);
            insert_ringbuf(fmt::format("n{:c}{:c}{:c}{:c}{:c}", (record_column % SPLIT_SIZE) + 1, (row % SPLIT_SIZE) + 1, SPLIT_MAX, col, payload.front()));
            record_column += SPLIT_MAX;
            rb_len -= SPLIT_MAX;
        }

        std::string formatted_text;
        if (rb_len > 1) {
            formatted_text = fmt::format("n{:c}{:c}{:c}{:c}{:c}", (record_column % SPLIT_SIZE) + 1, (row % SPLIT_SIZE) + 1, rb_len, col, payload.front());
        } else {
            formatted_text = fmt::format("s{:c}{:c}{:c}{:c}", (record_column % SPLIT_SIZE) + 1, (row % SPLIT_SIZE) + 1, col, payload.front());
        }

        send_offset_update(record_column, row);
        insert_ringbuf(formatted_text);
        saved_operations->draw_text(column, row, cell_count, col, display);
        return;
    }

    auto record_column = column;
    auto rb_len = cell_count;
    while (rb_len > SPLIT_MAX) {
        const auto split_len = _(find_split(payload, SPLIT_MAX), SPLIT_MAX);
        send_offset_update(record_column, row);
        insert_ringbuf(fmt::format("t{:c}{:c}{:c}{:c}", (record_column % SPLIT_SIZE) + 1, (row % SPLIT_SIZE) + 1, split_len, col), payload.substr(0, static_cast<size_t>(split_len)));
        record_column += split_len;
        rb_len -= split_len;
        payload.remove_prefix(static_cast<size_t>(split_len));
    }

    send_offset_update(record_column, row);
    insert_ringbuf(fmt::format("t{:c}{:c}{:c}{:c}", (record_column % SPLIT_SIZE) + 1, (row % SPLIT_SIZE) + 1, rb_len, col), payload.substr(0, static_cast<size_t>(rb_len)));
    saved_operations->draw_text(column, row, cell_count, col, display);
}

static void send_wipe_to_chuukei_server(int column, int row, int len)
{
    auto record_column = column;
    auto rb_len = len;
    while (rb_len > SPLIT_MAX) {
        send_offset_update(record_column, row);
        insert_ringbuf(fmt::format("w{:c}{:c}{:c}", (record_column % SPLIT_SIZE) + 1, (row % SPLIT_SIZE) + 1, SPLIT_MAX));
        record_column += SPLIT_MAX;
        rb_len -= SPLIT_MAX;
    }
    send_offset_update(record_column, row);
    insert_ringbuf(fmt::format("w{:c}{:c}{:c}", (record_column % SPLIT_SIZE) + 1, (row % SPLIT_SIZE) + 1, rb_len));

    saved_operations->wipe(column, row, len);
}

static int send_request_to_chuukei_server(TerminalRequest tr, int value)
{
    if (tr == TerminalRequest::CLEAR || tr == TerminalRequest::FRESH || tr == TerminalRequest::SHAPE) {
        insert_ringbuf(fmt::format("x{:c}", enum2i(tr) + 1));

        if (tr == TerminalRequest::FRESH) {
            insert_ringbuf("d", std::to_string(get_current_time() - epoch_time));
        }
    }

    if (!saved_operations) {
        return -1;
    }

    return saved_operations->request(tr, value);
}

static void send_curs_to_chuukei_server(int column, int row)
{
    send_offset_update(column, row);
    insert_ringbuf(fmt::format("c{:c}{:c}", (column % SPLIT_SIZE) + 1, (row % SPLIT_SIZE) + 1));

    saved_operations->draw_cursor(column, row);
}

static void send_bigcurs_to_chuukei_server(int column, int row)
{
    send_offset_update(column, row);
    insert_ringbuf(fmt::format("C{:c}{:c}", (column % SPLIT_SIZE) + 1, (row % SPLIT_SIZE) + 1));

    saved_operations->draw_big_cursor(column, row);
}

namespace {

/*!
 * @brief 主ターミナルの描画と依頼を記録してから内側へ渡す
 */
class ChuukeiOperations : public TerminalFrontendOperationsBase {
public:
    int request(TerminalRequest tr, int value) override
    {
        return send_request_to_chuukei_server(tr, value);
    }

    void draw_cursor(int column, int row) override
    {
        send_curs_to_chuukei_server(column, row);
    }

    void draw_big_cursor(int column, int row) override
    {
        send_bigcurs_to_chuukei_server(column, row);
    }

    void wipe(int column, int row, int cell_count) override
    {
        send_wipe_to_chuukei_server(column, row, cell_count);
    }

    void draw_text(int column, int row, int cell_count, TERM_COLOR color, std::string_view text) override
    {
        send_text_to_chuukei_server(column, row, cell_count, color, text);
    }

    void initialize(term_type &term) override
    {
        saved_operations->initialize(term);
    }

    void shutdown(term_type &term) override
    {
        saved_operations->shutdown(term);
    }

    void perform_user_action(int code) override
    {
        saved_operations->perform_user_action(code);
    }

    void resize() override
    {
        saved_operations->resize();
    }

    void draw_tile(int column, int row, const std::vector<uint8_t> &foreground_attributes, std::string_view foreground_characters,
        const std::vector<uint8_t> &background_attributes, std::string_view background_characters) override
    {
        saved_operations->draw_tile(column, row, foreground_attributes, foreground_characters, background_attributes, background_characters);
    }

    std::shared_ptr<TerminalFrontendOperationsBase> next_operations() const override
    {
        return saved_operations;
    }
};

const auto chuukei_operations = std::make_shared<ChuukeiOperations>();

}

void prepare_chuukei_hooks(void)
{
    term_type *t0 = angband_terms[0];
    saved_operations = t0->frontend;
    t0->frontend = chuukei_operations;
}

/*!
 * @brief ムービーの録画を始める。すでに録画中なら終える
 * @param player_ptr 操作しているプレイヤー
 */
void prepare_movie_hooks(PlayerType *player_ptr)
{
    TermCenteredOffsetSetter tcos(tl::nullopt, tl::nullopt);

    if (movie_mode) {
        movie_mode = 0;
        disable_chuukei_server();
        fd_close(movie_fd);
        msg_print(_("録画を終了しました。", "Stopped recording."));
        return;
    }

    std::stringstream ss;
    ss << player_ptr->base_name << ".amv";
    auto initial_movie_filename = ss.str();
    constexpr auto prompt = _("ムービー記録ファイル: ", "Movie file name: ");
    const auto movie_filename = input_string(prompt, 80, initial_movie_filename.data());
    if (!movie_filename) {
        return;
    }

    const auto path = path_build(ANGBAND_DIR_USER, *movie_filename);
    auto fd = fd_open(path, O_RDONLY);
    if (fd >= 0) {
        const auto &filename = path.string();
        (void)fd_close(fd);
        std::string query = _("現存するファイルに上書きしますか? (", "Replace existing file ");
        query.append(filename);
        query.append(_(")", "? "));
        if (!input_check(query)) {
            return;
        }

        movie_fd = fd_open(path, O_WRONLY | O_TRUNC);
    } else {
        movie_fd = fd_make(path);
    }

    if (!movie_fd) {
        msg_print(_("ファイルを開けません！", "Can not open file."));
        return;
    }

    movie_mode = 1;
    prepare_chuukei_hooks();
    send_offset_update(0, 0, true);
    do_cmd_redraw(player_ptr);
}

static int handle_movie_timestamp_data(int timestamp)
{
    static int initialized = false;

    /* 描画キューは空かどうか？ */
    if (!initialized) {
        /* バッファリングし始めの時間を保存しておく */
        epoch_time = get_current_time();
        epoch_time += browse_delay;
        epoch_time -= timestamp;
        // time_diff = current_time - timestamp;
        initialized = true;
    }

    /* 描画キューに保存し、保存位置を進める */
    fresh_queue.time[fresh_queue.tail] = timestamp;
    fresh_queue.tail++;

    /* キューの最後尾に到達したら先頭に戻す */
    fresh_queue.tail %= FRESH_QUEUE_SIZE;

    /* Success */
    return 0;
}

static bool read_movie_file()
{
    static char recv_buf[RECVBUF_SIZE];
    static int remain_bytes = 0;
    int recv_bytes;
    int i, start;

    recv_bytes = FD_SYS_READ(movie_fd, recv_buf + remain_bytes, RECVBUF_SIZE - remain_bytes);

    if (recv_bytes <= 0) {
        return false;
    }

    /* 前回残ったデータ量に今回読んだデータ量を追加 */
    remain_bytes += recv_bytes;

    for (i = 0, start = 0; i < remain_bytes; i++) {
        /* データのくぎり('\0')を探す */
        if (recv_buf[i] == '\0') {
            /* 'd'で始まるデータ(タイムスタンプ)の場合は
               描画キューに保存する処理を呼ぶ */
            if ((recv_buf[start] == 'd') && (handle_movie_timestamp_data(atoi(recv_buf + start + 1)) < 0)) {
                return false;
            }

            /* 受信データを保存 */
            if (!insert_ringbuf(std::string_view(recv_buf + start, i - start))) {
                return false;
            }

            start = i + 1;
        }
    }
    if (start > 0) {
        if (remain_bytes >= start) {
            memmove(recv_buf, recv_buf + start, remain_bytes - start);
            remain_bytes -= start;
        } else {
            remain_bytes = 0;
        }
    }

    return true;
}

#ifndef _WIN32
/* Win版の床の中点と壁の豆腐をピリオドとシャープにする。*/
static void win2unix(int col, char *buf)
{
    char wall;
    if (col == 9) {
        wall = '%';
    } else {
        wall = '#';
    }

    while (*buf) {
        if (is_multibyte_char_at(buf)) {
            buf += 2;
            continue;
        }
        if (*buf == 127) {
            *buf = wall;
        } else if (*buf == 31) {
            *buf = '.';
        }
        buf++;
    }
}
#endif

static bool get_nextbuf(char *buf)
{
    char *ptr = buf;

    while (true) {
        *ptr = ring.buf[ring.rptr++];
        ring.inlen--;
        if (ring.rptr == RINGBUF_SIZE) {
            ring.rptr = 0;
        }
        if (*ptr++ == '\0') {
            break;
        }
    }

    if (buf[0] == 'd') {
        return false;
    }

    return true;
}

/* プレイホストのマップが大きいときクライアントのマップもリサイズする */
static void update_term_size(int column, int row, int len)
{
    const auto &[ox, oy] = term_get_size();
    auto nx = ox;
    auto ny = oy;

    /* 横方向のチェック */
    if (column + len > ox) {
        nx = column + len;
    }
    /* 縦方向のチェック */
    if (row + 1 > oy) {
        ny = row + 1;
    }

    if (nx != ox || ny != oy) {
        term_resize(nx, ny);
    }
}

/*!
 * @brief 受け取った文字列を画面のマスに書き込む (描画はしない)
 * @param column 書き込み始めるマスの桁
 * @param row 書き込むマスの行
 * @param len 書き込むマス数
 * @param col 文字の色
 * @param mesg 内部の文字コードの文字列 ('t' は通信上の文字コードから変換したもの、'n'・'s' は ASCII の文字)
 */
static void store_text_to_screen(int column, int row, int len, uint8_t col, std::string_view mesg)
{
    auto &scr_aa = game_term->scr->a[row];
    auto &scr_cc = game_term->scr->c[row];
    const auto end = std::min<int>(column + len, std::ssize(scr_cc));

    // 全角文字の右のマスから書き始めるなら、左のマスを空白にする
    if ((column > 0) && (column < end) && scr_cc[column].is_wide_trail()) {
        scr_cc[column - 1] = TermChar::from_byte(' ');
    }

    auto i = column;
    while ((i < end) && !mesg.empty()) {
        const auto ch = mb_first_char(mesg);
        mesg.remove_prefix(ch.length());
        // 途中に NUL がある文字は全角文字として置かない
        if (is_multibyte_char_at(ch) && (ch.find('\0') == std::string_view::npos) && (i + 1 < end)) {
            scr_cc[i] = TermChar::wide(ch);
            scr_cc[i + 1] = TermChar::wide_trail();
            i += 2;
            continue;
        }

        // 収まらない全角文字は、前半のバイトだけを残さずに空白にする
        scr_cc[i] = TermChar::from_byte(is_mb_char_lead(ch.front()) ? ' ' : ch.front());
        i++;
    }

    // 全角文字の左のマスで書き終えるなら、残った右のマスを空白にする
    if ((i > column) && (i < std::ssize(scr_cc)) && scr_cc[i].is_wide_trail()) {
        scr_cc[i] = TermChar::from_byte(' ');
    }

    for (auto col_x = column; col_x < end; col_x++) {
        scr_aa[col_x] = col;
    }
}

static bool flush_ringbuf_client()
{
    /* 書くデータなし */
    if (fresh_queue.next == fresh_queue.tail) {
        return false;
    }

    /* まだ書くべき時でない */
    if (fresh_queue.time[fresh_queue.next] > get_current_time() - epoch_time) {
        return false;
    }

    /* 時間情報(区切り)が得られるまで書く */
    char buf[1024]{};
    while (get_nextbuf(buf)) {
        auto id = buf[0];
        const auto raw_column = static_cast<uint8_t>(buf[1]) - 1;
        const auto raw_row = static_cast<uint8_t>(buf[2]) - 1;
        auto column = raw_column;
        auto row = raw_row;
        switch (id) {
        case 't':
        case 'n':
        case 's':
        case 'w':
        case 'c':
        case 'C':
            column += playback_xy_offset.first * SPLIT_SIZE;
            row += playback_xy_offset.second * SPLIT_SIZE;
        }
        int len = static_cast<uint8_t>(buf[3]);
        uint8_t col = buf[4];
        char *mesg;
        if (id == 's') {
            col = buf[3];
            mesg = &buf[4];
        } else {
            mesg = &buf[5];
        }
#ifndef _WIN32
        win2unix(col, mesg);
#endif
#ifdef JP
        // 1 文字と繰り返しで送るのは 1 マスの文字 (ASCII) だが、前の版の Shift_JIS の版は半角カナの繰り返しを Shift_JIS のまま送っていた。
        // UTF-8 として正しくないバイトを画面に書かないよう、ASCII でなければ '?' にする
        if (((id == 'n') || (id == 's')) && (static_cast<unsigned char>(mesg[0]) >= 0x80)) {
            mesg[0] = '?';
        }
#endif

        switch (id) {
        case 't': { /* 通常 */
#ifdef JP
            // 通信上の文字コード (EUC-JP) から内部の文字コードに変換する。全角文字は 2 マスのままなので、マス数は変わらない
            const auto text = legacy_to_sys_replacing_invalid(std::string_view(mesg, len), CharacterEncoding::EUC_JP);
#else
            const std::string_view text(mesg, len);
#endif
            update_term_size(column, row, len);
            (void)(angband_terms[0]->frontend->draw_text(column, row, len, (byte)col, text));
            store_text_to_screen(column, row, len, col, text);

            break;
        }
        case 'n': /* 繰り返し */
            for (auto i = 1; i < len + 1; i++) {
                if (i == len) {
                    mesg[i] = '\0';
                    break;
                }

                mesg[i] = mesg[0];
            }

            update_term_size(column, row, len);
            (void)(angband_terms[0]->frontend->draw_text(column, row, len, (byte)col, std::string_view(mesg, static_cast<size_t>(len))));
            store_text_to_screen(column, row, len, col, { mesg, static_cast<size_t>(len) });

            break;
        case 'o':
            playback_xy_offset = { column, row };
            break;
        case 's': /* 一文字 */
            update_term_size(column, row, 1);
            (void)(angband_terms[0]->frontend->draw_text(column, row, 1, (byte)col, std::string_view(mesg, 1)));
            store_text_to_screen(column, row, 1, col, { mesg, 1 });
            break;
        case 'w':
            update_term_size(column, row, len);
            (void)(angband_terms[0]->frontend->wipe(column, row, len));
            break;
        case 'x': {
            const auto request_number = raw_column;
            if (i2enum<TerminalRequest>(request_number) == TerminalRequest::CLEAR) {
                term_clear();
            }

            (void)(angband_terms[0]->frontend->request(i2enum<TerminalRequest>(request_number), 0));
            break;
        }
        case 'c':
            update_term_size(column, row, 1);
            (void)(angband_terms[0]->frontend->draw_cursor(column, row));
            break;
        case 'C':
            update_term_size(column, row, 1);
            (void)(angband_terms[0]->frontend->draw_big_cursor(column, row));
            break;
        }
    }

    fresh_queue.next++;
    if (fresh_queue.next == FRESH_QUEUE_SIZE) {
        fresh_queue.next = 0;
    }
    return true;
}

void prepare_browse_movie_without_path_build(const std::filesystem::path &path)
{
    movie_fd = fd_open(path, O_RDONLY);
    init_buffer();
}

void browse_movie(void)
{
    term_clear();
    term_fresh();
    term_request(TerminalRequest::REACT, 0);

    while (read_movie_file()) {
        while (fresh_queue.next != fresh_queue.tail) {
            if (!flush_ringbuf_client()) {
                term_request(TerminalRequest::FLUSH, 0);

                /* ソケットにデータが来ているかどうか調べる */
#ifdef _WIN32
                Sleep(WAIT);
#else
                usleep(WAIT);
#endif
            }
        }
    }
}

#ifndef _WIN32
void prepare_browse_movie_with_path_build(std::string_view filename)
{
    const auto &path = path_build(ANGBAND_DIR_USER, filename);
    movie_fd = fd_open(path, O_RDONLY);
    init_buffer();
}
#endif
