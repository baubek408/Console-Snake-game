#pragma once

#include <string>
#include <termios.h>

struct TerminalSize {
    int columns;
    int rows;
};

// Puts the terminal into game mode for as long as it exists: keys arrive at once and
// are not printed, the cursor is hidden, and the game uses a separate screen, so the
// shell's text is back untouched afterwards. Everything is restored in the destructor.
class Terminal {
public:
    Terminal();
    ~Terminal();
    Terminal(const Terminal&) = delete;
    Terminal& operator=(const Terminal&) = delete;

    static bool isInteractive();       // stdin and stdout are a real terminal
    static bool supportsTrueColor();   // 24-bit colours (COLORTERM=truecolor)

    TerminalSize size() const;
    void write(const std::string& text) const;
    std::string read(int timeoutMs) const;  // "" if nothing arrived in time

    bool resized();           // the window changed size since the last call
    bool quitRequested() const;  // closed or killed (SIGHUP, SIGTERM)

private:
    termios saved_{};
};
