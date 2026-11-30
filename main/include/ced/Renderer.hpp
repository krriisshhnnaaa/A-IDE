#pragma once

#include "ced/Editor.hpp"
#include "ced/ITerminal.hpp"

#include <string>

namespace ced {

/**
 * Renders the current Editor state into a single ANSI escape-sequence frame
 * ready to be flushed to the terminal in one write.
 */
class Renderer {
public:
    static std::string render(const Editor& editor, TerminalSize size);
};

} // namespace ced
