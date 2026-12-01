#pragma once
/*!
 * @file ini-file-fixture.h
 * @brief main-win-ini-file のテストで使う、一時ファイルとバイト列の補助
 */

#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
// Linux の clang-query はこのヘッダを単独で解析する。windows.h はそこには無い。
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace test {

//! write_utf16_ini_file() が書く BOM 付き UTF-16LE のバイト列
inline std::string utf16le_file_bytes(std::wstring_view wide)
{
    std::string bytes;
    bytes.push_back('\xff');
    bytes.push_back('\xfe');
    const auto *raw = reinterpret_cast<const char *>(wide.data());
    bytes.append(raw, wide.size() * sizeof(wchar_t));
    return bytes;
}

//! テストのたびに消す ini ファイル
class ScratchIni {
public:
    ScratchIni()
    {
        static auto serial = 0;
        ++serial;
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        this->path = std::filesystem::temp_directory_path() / ("hengband-ini-" + std::to_string(stamp) + "-" + std::to_string(serial) + ".ini");
    }

    ScratchIni(const ScratchIni &) = delete;
    ScratchIni &operator=(const ScratchIni &) = delete;

    ~ScratchIni()
    {
        std::error_code ec;
        std::filesystem::remove(this->path, ec);
        std::filesystem::path tmp = this->path;
        tmp += L".tmp";
        std::filesystem::remove(tmp, ec);
    }

    void write_bytes(std::string_view bytes) const
    {
        std::ofstream output(this->path, std::ios::binary | std::ios::trunc);
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        output.close();
        if (!output) {
            throw std::runtime_error("failed to write the ini fixture");
        }
    }

    std::filesystem::path path;
};

#ifdef _WIN32
//! ほかのプロセスが開いている ini の代わりに、共有を拒んで開いたファイル
class ExclusiveFile {
public:
    explicit ExclusiveFile(const std::filesystem::path &path)
    {
        this->handle = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    }

    ExclusiveFile(const ExclusiveFile &) = delete;
    ExclusiveFile &operator=(const ExclusiveFile &) = delete;

    ~ExclusiveFile()
    {
        if (this->handle != INVALID_HANDLE_VALUE) {
            CloseHandle(this->handle);
        }
    }

    bool opened() const
    {
        return this->handle != INVALID_HANDLE_VALUE;
    }

private:
    HANDLE handle = INVALID_HANDLE_VALUE;
};
#endif

inline std::filesystem::path temporary_sibling(const std::filesystem::path &path)
{
    std::filesystem::path tmp = path;
    tmp += L".tmp";
    return tmp;
}

}
