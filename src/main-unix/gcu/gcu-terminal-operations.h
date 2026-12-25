/*!
 * @file gcu-terminal-operations.h
 * @brief GCU の描画と入力
 */

#pragma once

#include "term/terminal-frontend-operations-base.h"
#include <memory>

std::shared_ptr<TerminalFrontendOperationsBase> gcu_terminal_operations();
