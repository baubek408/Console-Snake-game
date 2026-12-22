#include "input.hpp"

#include <optional>

namespace {

constexpr char kEscape = '\x1b';
constexpr char kCtrlC = '\x03';

std::optional<Key> letterKey(char c) {
    switch (c) {
        case 'w': case 'W': case 'k': case 'K':
            return Key::Up;
        case 's': case 'S': case 'j': case 'J':
            return Key::Down;
        case 'a': case 'A': case 'h': case 'H':
            return Key::Left;
        case 'd': case 'D': case 'l': case 'L':
            return Key::Right;
        case 'p': case 'P': case ' ':
            return Key::Pause;
        case 'r': case 'R':
            return Key::Restart;
        case 'q': case 'Q': case kCtrlC:
            return Key::Quit;
        case '\r': case '\n':
            return Key::Start;
        default:
            return std::nullopt;
    }
}

std::optional<Key> arrowKey(char final) {
    switch (final) {
        case 'A':
            return Key::Up;
        case 'B':
            return Key::Down;
        case 'C':
            return Key::Right;
        case 'D':
            return Key::Left;
        default:
            return std::nullopt;
    }
}

}  // namespace

std::vector<Key> KeyParser::feed(const std::string& bytes, bool idle) {
    pending_ += bytes;
    std::vector<Key> keys;
    std::size_t i = 0;
    while (i < pending_.size()) {
        if (pending_[i] != kEscape) {
            if (const std::optional<Key> key = letterKey(pending_[i])) {
                keys.push_back(*key);
            }
            ++i;
            continue;
        }
        // "\x1b[1;5C" (CSI, with optional numbers) or "\x1bOC" (application cursor mode).
        if (i + 1 >= pending_.size()) {
            break;  // wait for the rest
        }
        const char kind = pending_[i + 1];
        if (kind != '[' && kind != 'O') {
            keys.push_back(Key::Pause);  // Esc followed by another key
            ++i;
            continue;
        }
        std::size_t end = i + 2;
        while (end < pending_.size() && (pending_[end] < 0x40 || pending_[end] > 0x7e)) {
            ++end;
        }
        if (end >= pending_.size()) {
            break;  // wait for the final letter
        }
        if (const std::optional<Key> key = arrowKey(pending_[end])) {
            keys.push_back(*key);
        }
        i = end + 1;
    }
    pending_.erase(0, i);
    if (idle && !pending_.empty()) {
        if (pending_ == std::string(1, kEscape)) {
            keys.push_back(Key::Pause);
        }
        pending_.clear();
    }
    return keys;
}
