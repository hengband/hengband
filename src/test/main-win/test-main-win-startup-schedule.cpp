/*!
 * @brief 起動手続きの順のテスト
 * @details 手続きは呼ばない。Windows だけで実行する。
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
        CHECK_EQ(phases[index], expected[index]);
    }
}

#endif
