#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace ced {

struct TerminalSize {
    int rows = 24;
    int cols = 80;
};

/**
 * Abstract terminal interface so InputDecoder and the main loop can be
 * decoupled from POSIX file descriptors and tested deterministically.
 */
class ITerminal {
public:
    virtual ~ITerminal() = default;

    virtual TerminalSize size() const = 0;
    virtual std::optional<uint8_t> readByte(int timeoutMs) = 0;
    virtual void writeFrame(std::string_view frame) = 0;
    virtual bool pollResize() = 0;
};

} // namespace ced
