#include "ced/Input.hpp"

namespace ced {

namespace {

constexpr int kEscTimeoutMs = 25;

KeyEvent mapCsiFinal(char finalChar, int firstParam) {
    switch (finalChar) {
    case 'A':
        return {KeyCode::ArrowUp, 0};
    case 'B':
        return {KeyCode::ArrowDown, 0};
    case 'C':
        return {KeyCode::ArrowRight, 0};
    case 'D':
        return {KeyCode::ArrowLeft, 0};
    case 'H':
        return {KeyCode::Home, 0};
    case 'F':
        return {KeyCode::End, 0};
    case '~':
        switch (firstParam) {
        case 1:
        case 7:
            return {KeyCode::Home, 0};
        case 3:
            return {KeyCode::Delete, 0};
        case 4:
        case 8:
            return {KeyCode::End, 0};
        case 5:
            return {KeyCode::PageUp, 0};
        case 6:
            return {KeyCode::PageDown, 0};
        default:
            return {KeyCode::None, 0};
        }
    default:
        return {KeyCode::None, 0};
    }
}

KeyEvent parseEscapeSequence(ITerminal& terminal) {
    auto next = terminal.readByte(kEscTimeoutMs);
    if (!next.has_value()) {
        return {KeyCode::Escape, 0};
    }

    const uint8_t b1 = *next;
    if (b1 == '[') {
        int param = 0;
        bool readingFirstParam = true;
        for (int i = 0; i < 16; ++i) {
            auto seqByte = terminal.readByte(kEscTimeoutMs);
            if (!seqByte.has_value()) {
                return {KeyCode::Escape, 0};
            }
            const char c = static_cast<char>(*seqByte);
            if (c >= '0' && c <= '9') {
                if (readingFirstParam) {
                    param = param * 10 + (c - '0');
                }
                continue;
            }
            if (c == ';') {
                readingFirstParam = false;
                continue;
            }
            return mapCsiFinal(c, param);
        }
        return {KeyCode::None, 0};
    }

    if (b1 == 'O') {
        auto seqByte = terminal.readByte(kEscTimeoutMs);
        if (!seqByte.has_value()) {
            return {KeyCode::Escape, 0};
        }
        return mapCsiFinal(static_cast<char>(*seqByte), 0);
    }

    return {KeyCode::Escape, 0};
}

} // namespace

KeyEvent InputDecoder::readKey(ITerminal& terminal) {
    auto first = terminal.readByte(-1);
    if (!first.has_value()) {
        return {KeyCode::None, 0};
    }

    const uint8_t b = *first;
    if (b == 0x1b) {
        return parseEscapeSequence(terminal);
    }
    if (b == '\r' || b == '\n') {
        return {KeyCode::Enter, 0};
    }
    if (b == '\t') {
        return {KeyCode::Tab, 0};
    }
    if (b == 127) {
        return {KeyCode::Backspace, 0};
    }
    if (b >= 1 && b <= 26) {
        return {KeyCode::Ctrl, static_cast<char>('a' + (b - 1))};
    }
    if (b >= 32 && b <= 126) {
        return {KeyCode::Char, static_cast<char>(b)};
    }
    return {KeyCode::None, 0};
}

} // namespace ced
