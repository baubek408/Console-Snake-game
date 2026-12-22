#pragma once

#include <string>
#include <vector>

enum class Key { Up, Down, Left, Right, Pause, Restart, Quit, Start };

// Turns raw terminal bytes into keys. Arrow keys arrive as escape sequences
// ("\x1b[A"), which can be split across reads, so unfinished ones are kept.
class KeyParser {
public:
    // idle: no more bytes came in for a moment, so a lone Esc is the Esc key itself.
    std::vector<Key> feed(const std::string& bytes, bool idle);

private:
    std::string pending_;
};
