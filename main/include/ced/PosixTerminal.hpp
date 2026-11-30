#pragma once

#include "ced/ITerminal.hpp"

#include <termios.h>

namespace ced {

class PosixTerminal final : public ITerminal {
public:
    PosixTerminal();
    ~PosixTerminal() override;

    PosixTerminal(const PosixTerminal&) = delete;
    PosixTerminal& operator=(const PosixTerminal&) = delete;

    TerminalSize size() const override;
    std::optional<uint8_t> readByte(int timeoutMs) override;
    void writeFrame(std::string_view frame) override;
    bool pollResize() override;

private:
    void enterRawMode();
    void restoreMode() noexcept;
    void querySize();

    struct termios origTermios_{};
    bool rawActive_ = false;
    TerminalSize cachedSize_{};
};

}
