#include "terminal.hpp"

#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>

namespace {

volatile std::sig_atomic_t gResized = 0;
volatile std::sig_atomic_t gQuit = 0;

extern "C" void onResize(int) { gResized = 1; }
extern "C" void onQuit(int) { gQuit = 1; }

void install(int signal, void (*handler)(int)) {
    struct sigaction action {};
    action.sa_handler = handler;
    sigemptyset(&action.sa_mask);
    sigaction(signal, &action, nullptr);
}

void writeAll(const char* data, std::size_t size) {
    while (size > 0) {
        const ssize_t written = ::write(STDOUT_FILENO, data, size);
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            return;
        }
        data += written;
        size -= static_cast<std::size_t>(written);
    }
}

}  // namespace

Terminal::Terminal() {
    tcgetattr(STDIN_FILENO, &saved_);
    termios raw = saved_;
    // No line buffering, no echo, and Ctrl+C / Ctrl+Z arrive as keys instead of signals.
    raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO | ISIG | IEXTEN);
    raw.c_iflag &= ~static_cast<tcflag_t>(IXON | ICRNL);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);

    install(SIGWINCH, onResize);
    install(SIGHUP, onQuit);
    install(SIGTERM, onQuit);
    write("\x1b[?1049h\x1b[?25l\x1b[2J");  // separate screen, hidden cursor, cleared
}

Terminal::~Terminal() {
    write("\x1b[0m\x1b[?25h\x1b[?1049l");  // normal colours, cursor back, shell screen back
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved_);
}

bool Terminal::isInteractive() {
    return isatty(STDIN_FILENO) != 0 && isatty(STDOUT_FILENO) != 0;
}

bool Terminal::supportsTrueColor() {
    const char* colorterm = std::getenv("COLORTERM");
    return colorterm != nullptr &&
           (std::strcmp(colorterm, "truecolor") == 0 || std::strcmp(colorterm, "24bit") == 0);
}

TerminalSize Terminal::size() const {
    winsize window{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &window) != 0 || window.ws_col == 0) {
        return {80, 24};
    }
    return {window.ws_col, window.ws_row};
}

void Terminal::write(const std::string& text) const { writeAll(text.data(), text.size()); }

std::string Terminal::read(int timeoutMs) const {
    pollfd input{STDIN_FILENO, POLLIN, 0};
    if (poll(&input, 1, timeoutMs) <= 0) {
        return "";  // timeout, or interrupted by a signal such as a resize
    }
    char buffer[64];
    const ssize_t count = ::read(STDIN_FILENO, buffer, sizeof buffer);
    return count > 0 ? std::string(buffer, static_cast<std::size_t>(count)) : "";
}

bool Terminal::resized() {
    const bool changed = gResized != 0;
    gResized = 0;
    return changed;
}

bool Terminal::quitRequested() const { return gQuit != 0; }
