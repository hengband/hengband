/*!
 * @file main-win-terminal-operations.h
 * @brief Windows の描画と入力
 */

#pragma once

#include "term/terminal-frontend-operations-base.h"
#include <memory>

std::shared_ptr<TerminalFrontendOperationsBase> windows_terminal_operations();
