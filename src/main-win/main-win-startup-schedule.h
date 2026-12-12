#pragma once
/*!
 * @file main-win-startup-schedule.h
 * @date 2026/12/10
 * @author Hourier
 * @brief ゲームを起動する手続きの順と、画面を用意する順
 * @details windows.h はここには置かない。各段階の API 呼び出しは役割ごとの型が行う。
 */

#include <array>

//! ゲームを起動する一段階
enum class StartupPhase {
    Locale,
    Instance,
    ProgramName,
    CodePage,
    AlreadyRunning,
    CommandLine,
    WindowClass,
    PreWindowHooks,
    Display,
    GameHooks,
    GameStartPrompt,
    Audio,
    BotServer,
    WaitForStart,
    Play,
    Quit,
};

//! 起動手続きの順。ロケールから始め、終了で終わる
class StartupSchedule {
public:
    /*!
     * @brief 起動手続きの順を返す
     * @return ロケール、インスタンス、プログラム名、コードページ、多重起動、コマンドライン、ウィンドウクラス、ウィンドウ前のフック、画面、ゲームのフック、開始の促し、音声、制御サーバ、開始待ち、プレイ、終了
     * @details ヘッダで定義する。std::array を別の翻訳単位から返すと C4686 になる
     */
    static constexpr std::array<StartupPhase, 16> phases()
    {
        return {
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
    }
};

//! 画面を用意する一段階
enum class DisplayStartupStep {
    Library,
    Colors,
    Windows,
    Graphics,
    Background,
};

//! 資料、色、ウィンドウ、タイル、壁紙の順
class DisplayStartupOrder {
public:
    /*!
     * @brief 画面を用意する順を返す
     * @return 資料、色、ウィンドウ、タイル、壁紙
     * @details ヘッダで定義する。std::array を別の翻訳単位から返すと C4686 になる
     */
    static constexpr std::array<DisplayStartupStep, 5> steps()
    {
        return {
            DisplayStartupStep::Library,
            DisplayStartupStep::Colors,
            DisplayStartupStep::Windows,
            DisplayStartupStep::Graphics,
            DisplayStartupStep::Background,
        };
    }
};
