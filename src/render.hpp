#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "game.hpp"

struct Rgb {
    std::uint8_t r;
    std::uint8_t g;
    std::uint8_t b;

    bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
    bool operator!=(const Rgb& o) const { return !(*this == o); }
};

// One terminal column: a single character and its colours.
struct Glyph {
    std::string text = " ";
    std::optional<Rgb> fg;
    std::optional<Rgb> bg;  // empty: the terminal's own background
    bool bold = false;

    bool operator==(const Glyph& o) const {
        return text == o.text && fg == o.fg && bg == o.bg && bold == o.bold;
    }
    bool operator!=(const Glyph& o) const { return !(*this == o); }
};

// A rectangle of glyphs that is turned into one string of terminal codes,
// so a whole frame is drawn in a single write and never flickers.
class Canvas {
public:
    Canvas(int width, int height);

    int width() const { return width_; }
    int height() const { return height_; }

    void set(int x, int y, const std::string& text, std::optional<Rgb> fg, std::optional<Rgb> bg,
             bool bold = false);
    // Write UTF-8 text from (x, y), one character per column, cut off at the edge.
    void print(int x, int y, const std::string& text, std::optional<Rgb> fg,
               std::optional<Rgb> bg, bool bold = false);
    const Glyph& at(int x, int y) const;

    // Rows are placed at the top-left of the screen; the rest of the screen is cleared.
    std::string toAnsi(bool trueColor) const;
    // Only the glyphs that differ from `previous` (a canvas of the same size already on
    // screen): usually a few cells per step instead of the whole board.
    std::string changesSince(const Canvas& previous, bool trueColor) const;

private:
    int width_;
    int height_;
    std::vector<Glyph> glyphs_;
};

std::vector<std::string> splitCharacters(const std::string& utf8);

struct Layout {
    int boardWidth;   // in cells; each cell is two columns wide, so it looks square
    int boardHeight;
    bool panel;       // room for the side panel
};

constexpr int kMinBoardWidth = 12;
constexpr int kMinBoardHeight = 8;
constexpr int kMaxBoardWidth = 30;
constexpr int kMaxBoardHeight = 20;
constexpr int kPanelWidth = 24;

// The biggest board (up to the maximum) that fits the terminal, or nothing if it is too small.
std::optional<Layout> fitLayout(int columns, int rows);
int canvasWidth(const Layout& layout);
int canvasHeight(const Layout& layout);

struct Scene {
    const Game& game;
    Layout layout;
    int best;
    bool newBest;
    int frame;  // counts steps, for the blinking food
};

Canvas drawGame(const Scene& scene);
// needColumns/needRows: what the current game needs. canRestart: R starts a game that fits.
Canvas drawTooSmall(int columns, int rows, int needColumns, int needRows, bool canRestart);
