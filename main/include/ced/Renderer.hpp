#pragma once

#include "ced/Editor.hpp"
#include "ced/ITerminal.hpp"

#include <string>

namespace ced {

class Renderer {
public:
    static std::string render(const Editor& editor, TerminalSize size);
};

}
