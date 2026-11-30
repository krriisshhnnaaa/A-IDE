#include "ced/PosixTerminal.hpp"

#include <cerrno>
#include <csignal>
#include <poll.h>
#include <stdexcept>
#include <sys/ioctl.h>
#include <unistd.h>

namespace ced {

namespace {

volatile sig_atomic_t g_resizePending = 0;

void handleSigwinch(int /*sig*/) {
    g_resizePending = 1;
}

void writeAll(int fd, std::string_view data) {
    size_t offset = 0;
    while (offset < data.size()) {
        ssize_t written = ::write(fd, data.data() + offset, data.size() - offset);
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        offset += static_cast<size_t>(written);
    }
}

} // namespace

PosixTerminal::PosixTerminal() {
    enterRawMode();
    querySize();

    struct sigaction sa{};
    sa.sa_handler = handleSigwinch;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    ::sigaction(SIGWINCH, &sa, nullptr);
}

PosixTerminal::~PosixTerminal() {
    restoreMode();
}

void PosixTerminal::enterRawMode() {
    if (::tcgetattr(STDIN_FILENO, &origTermios_) == -1) {
        throw std::runtime_error("Failed to read terminal attributes (stdin is not a TTY?)");
    }

    struct termios raw = origTermios_;
    raw.c_iflag &= ~static_cast<tcflag_t>(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    raw.c_oflag &= ~static_cast<tcflag_t>(OPOST);
    raw.c_cflag |= static_cast<tcflag_t>(CS8);
    raw.c_lflag &= ~static_cast<tcflag_t>(ECHO | ICANON | IEXTEN | ISIG);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;

    if (::tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) {
        throw std::runtime_error("Failed to enable raw terminal mode");
    }

    rawActive_ = true;
    // Switch to alternate screen buffer.
    writeAll(STDOUT_FILENO, "\x1b[?1049h");
}

void PosixTerminal::restoreMode() noexcept {
    if (!rawActive_) {
        return;
    }
    // Reset cursor style to default, show cursor, leave alternate screen.
    writeAll(STDOUT_FILENO, "\x1b[0 q\x1b[?25h\x1b[?1049l");
    ::tcsetattr(STDIN_FILENO, TCSAFLUSH, &origTermios_);
    rawActive_ = false;
}

void PosixTerminal::querySize() {
    struct winsize ws{};
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 0) {
        cachedSize_.rows = static_cast<int>(ws.ws_row);
        cachedSize_.cols = static_cast<int>(ws.ws_col);
    }
}

TerminalSize PosixTerminal::size() const {
    return cachedSize_;
}

std::optional<uint8_t> PosixTerminal::readByte(int timeoutMs) {
    struct pollfd pfd{};
    pfd.fd = STDIN_FILENO;
    pfd.events = POLLIN;

    int ready = ::poll(&pfd, 1, timeoutMs);
    if (ready <= 0) {
        return std::nullopt;
    }

    uint8_t byte = 0;
    ssize_t n = ::read(STDIN_FILENO, &byte, 1);
    if (n == 1) {
        return byte;
    }
    return std::nullopt;
}

void PosixTerminal::writeFrame(std::string_view frame) {
    writeAll(STDOUT_FILENO, frame);
}

bool PosixTerminal::pollResize() {
    if (g_resizePending != 0) {
        g_resizePending = 0;
        querySize();
        return true;
    }
    return false;
}

} // namespace ced
