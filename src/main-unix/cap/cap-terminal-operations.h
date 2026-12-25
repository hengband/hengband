/*!
 * @file cap-terminal-operations.h
 * @brief termcap の描画と入力
 */

#pragma once

#include "term/terminal-frontend-operations-base.h"
#include <memory>

std::shared_ptr<TerminalFrontendOperationsBase> cap_terminal_operations();
