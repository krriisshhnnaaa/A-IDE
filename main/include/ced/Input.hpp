#pragma once

#include "ced/ITerminal.hpp"

namespace ced {

enum class KeyCode {
    None,
    Char,
    Ctrl,
    Enter,
    Escape,
    Backspace,
    Delete,
    Tab,
    ArrowUp,
    ArrowDown,
    ArrowLeft,
    ArrowRight,
    Home,
    End,
    PageUp,
    PageDown
};

struct KeyEvent {
    KeyCode code = KeyCode::None;
    char ch = '\0';

    bool operator==(const KeyEvent&) const = default;
};

/**
 * Decodes raw byte streams (including multi-byte ANSI CSI/SS3 escape sequences)
 * into structured KeyEvent values.
 */
class InputDecoder {
public:
    static KeyEvent readKey(ITerminal& terminal);
};

} // namespace ced
