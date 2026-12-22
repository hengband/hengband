/*!
 * @file angband-files.h
 * @brief ファイルパスの解決と、ファイルの読み書き
 */

#pragma once

#include "system/angband.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <tl/optional.hpp>
#include <vector>

/* Force definitions -- see fd_seek() */
#ifndef SEEK_SET
#define SEEK_SET 0
#endif
#ifndef SEEK_CUR
#define SEEK_CUR 1
#endif
#ifndef SEEK_END
#define SEEK_END 2
#endif

/* Force definitions -- see fd_lock() */
#ifndef F_UNLCK
#define F_UNLCK 0
#endif
#ifndef F_RDLCK
#define F_RDLCK 1
#endif
#ifndef F_WRLCK
#define F_WRLCK 2
#endif

#ifdef SET_UID
extern void user_name(char *buf, int id);
#ifndef HAVE_USLEEP
extern int usleep(uint32_t usecs);
#endif
#endif

constexpr auto FILE_READ_BUFF_SIZE = 65535;

std::filesystem::path path_parse(const std::filesystem::path &path);
std::filesystem::path path_build(const std::filesystem::path &path, std::string_view file);
std::filesystem::path path_build_inheriting_legacy_name(const std::filesystem::path &path, std::string_view file);
std::ofstream open_ofstream(const std::filesystem::path &path, std::ios::openmode mode = std::ios::out);
std::ifstream open_ifstream(const std::filesystem::path &path, std::ios::openmode mode = std::ios::in);
std::ofstream open_ofstream_to_append_lines(const std::filesystem::path &path);

/*!
 * @brief 追記する前のファイルの大きさを覚えておき、追記に失敗したときに元に戻す
 * @details 書きかけの行が残ると、次に読むときに見出しや目印と一致しなくなるので、失敗した追記は丸ごと取り消す。
 * 追記する前に作り、書き込めなかったときに閉じてから rollback() を呼ぶ。
 */
class AppendRollback {
public:
    explicit AppendRollback(const std::filesystem::path &path_to_append);
    void rollback() const;

private:
    std::filesystem::path path; //!< 追記するファイル (path_parse() を通したもの)
    bool existed = false; //!< 追記する前にファイルがあったか
    tl::optional<std::uintmax_t> size_before; //!< 追記する前の大きさ。あったのに調べられなければ nullopt
};

std::string convert_read_line(std::string line_buf);
tl::optional<std::string> angband_fgets(std::istream &is, size_t n = std::string::npos);
std::vector<std::string> read_converted_lines(std::istream &is);

//! write_back_lines() の結果
enum class WriteBackResult {
    SUCCESS, //!< 書き戻した
    CANNOT_OPEN, //!< ファイルか一時ファイルを書き込みで開けなかった (元のファイルは変わらない)
    CANNOT_WRITE, //!< 書き込めなかった (一時ファイルに書けなければ元のファイルは変わらない。直接書き戻したときは途中まで書かれていることがある)
};

WriteBackResult write_back_lines(const std::filesystem::path &path, const std::vector<std::string> &lines);
void fd_kill(const std::filesystem::path &path);
void fd_move(const std::filesystem::path &path_from, const std::filesystem::path &path_to);
int fd_make(const std::filesystem::path &path, bool can_write_group = false);
int fd_open(const std::filesystem::path &path, int mode);
errr fd_lock(int fd, int what);
errr fd_seek(int fd, uint32_t n);
tl::optional<uint32_t> fd_size(int fd);
errr fd_read(int fd, char *buf, uint32_t n);
errr fd_write(int fd, concptr buf, uint32_t n);
errr fd_close(int fd);
// Windows のファイル名は UTF-16 で、旧版 (Shift_JIS) と同じ名前になるので、旧名のファイルを付け替えない
#if defined(JP) && !defined(_WIN32)
tl::optional<std::filesystem::path> rename_legacy_named_file(const std::filesystem::path &path);
#endif
