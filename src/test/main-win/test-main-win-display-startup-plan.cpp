/*!
 * @brief 画面を用意する順のテスト
 * @details ウィンドウは作らない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-display-startup-plan.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>

TEST_CASE("Startup display prepares the library, colors, windows, graphics, and background in order")
{
    const auto steps = DisplayStartupOrder::steps();
    const std::array expected = {
        DisplayStartupStep::Library,
        DisplayStartupStep::Colors,
        DisplayStartupStep::Windows,
        DisplayStartupStep::Graphics,
        DisplayStartupStep::Background,
    };
    CHECK_EQ(steps.size(), expected.size());
    if (steps.size() != expected.size()) {
        return;
    }

    for (size_t index = 0; index < expected.size(); ++index) {
        CHECK_EQ(steps[index], expected[index]);
    }
}

#endif
