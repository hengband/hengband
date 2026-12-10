/*!
 * @file test-main-win-startup-schedule.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief 起動手続きの順と、画面を用意する順のテスト
 * @details 手続きは呼ばない。ウィンドウは作らない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-startup-schedule.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>

TEST_CASE("Startup schedule runs from locale through quit")
{
    const auto phases = StartupSchedule::phases();
    const std::array expected = {
        StartupPhase::Locale,
        StartupPhase::Instance,
        StartupPhase::ProgramName,
        StartupPhase::CodePage,
        StartupPhase::AlreadyRunning,
        StartupPhase::CommandLine,
        StartupPhase::WindowClass,
        StartupPhase::PreWindowHooks,
        StartupPhase::Display,
        StartupPhase::GameHooks,
        StartupPhase::GameStartPrompt,
        StartupPhase::Audio,
        StartupPhase::BotServer,
        StartupPhase::WaitForStart,
        StartupPhase::Play,
        StartupPhase::Quit,
    };
    CHECK_EQ(phases.size(), expected.size());
    if (phases.size() != expected.size()) {
        return;
    }

    for (size_t index = 0; index < expected.size(); ++index) {
        CAPTURE(index);
        CHECK_EQ(phases[index], expected[index]);
    }
}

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
        CAPTURE(index);
        CHECK_EQ(steps[index], expected[index]);
    }
}

#endif
