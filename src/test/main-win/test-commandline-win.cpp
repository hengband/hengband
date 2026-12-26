/*!
 * @brief --headless の先読みのテスト
 * @details ウィンドウは使わない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/commandline-win.h"

#include <doctest/doctest.h>

#include <array>
#include <span>
#include <string_view>

TEST_CASE("Headless launch ignores the program name")
{
    constexpr auto program_name = std::to_array<std::wstring_view>({ L"C:\\Hengband.exe" });
    const HeadlessLaunchRequest program_only(program_name);
    CHECK_EQ(program_only.requested(), false);

    constexpr auto named_headless = std::to_array<std::wstring_view>({ L"--headless" });
    const HeadlessLaunchRequest name_is_the_option(named_headless);
    CHECK_EQ(name_is_the_option.requested(), false);
}

TEST_CASE("Headless launch matches an exact option after the program name")
{
    constexpr auto arguments = std::to_array<std::wstring_view>({ L"C:\\Hengband.exe", L"--headless" });
    const HeadlessLaunchRequest request(arguments);
    CHECK_EQ(request.requested(), true);
}

TEST_CASE("Headless launch rejects a different spelling")
{
    constexpr auto with_value = std::to_array<std::wstring_view>({ L"C:\\Hengband.exe", L"--headless=1" });
    const HeadlessLaunchRequest valued(with_value);
    CHECK_EQ(valued.requested(), false);

    constexpr auto term_count = std::to_array<std::wstring_view>({ L"C:\\Hengband.exe", L"--headless-term-count=2" });
    const HeadlessLaunchRequest counted(term_count);
    CHECK_EQ(counted.requested(), false);

    constexpr auto different_case = std::to_array<std::wstring_view>({ L"C:\\Hengband.exe", L"--Headless" });
    const HeadlessLaunchRequest capitalized(different_case);
    CHECK_EQ(capitalized.requested(), false);

    constexpr auto extra_space = std::to_array<std::wstring_view>({ L"C:\\Hengband.exe", L"--headless " });
    const HeadlessLaunchRequest spaced(extra_space);
    CHECK_EQ(spaced.requested(), false);
}

TEST_CASE("Headless launch finds the option among other arguments")
{
    constexpr auto arguments = std::to_array<std::wstring_view>({
        L"C:\\Hengband.exe",
        L"--control-port=9000",
        L"--headless",
        L"C:\\save\\PLAYER",
    });
    const HeadlessLaunchRequest request(arguments);
    CHECK_EQ(request.requested(), true);
}

TEST_CASE("Headless launch is absent when there are no arguments")
{
    const HeadlessLaunchRequest request(std::span<const std::wstring_view>{});
    CHECK_EQ(request.requested(), false);
}

#endif
