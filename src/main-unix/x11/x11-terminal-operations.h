/*!
 * @file x11-terminal-operations.h
 * @brief X11 の描画と入力
 */

#pragma once

#include "main-unix/x11-settings.h"
#include "term/terminal-frontend-operations-base.h"
#include <memory>

std::shared_ptr<TerminalFrontendOperationsBase> x11_terminal_operations(int index);
void x11_terminal_set_graphics(int index, X11Graphics graphics);
