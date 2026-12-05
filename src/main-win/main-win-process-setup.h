#pragma once
/*!
 * @file main-win-process-setup.h
 * @brief 起動時のロケール、インスタンス、プログラム名
 * @details インスタンスハンドルを保持するため windows.h を含む。
 */

#define NOMINMAX
#include <windows.h>

//! プロセスとしての起動準備。ロケール、インスタンス、診断用の名前
class ProcessSetup {
public:
    explicit ProcessSetup(const HINSTANCE startup_instance);

    void prepare_locale() const;
    void publish_instance() const;
    void note_program_name() const;

private:
    HINSTANCE instance;
};
