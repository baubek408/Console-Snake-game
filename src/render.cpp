#include "render.hpp"

#include <algorithm>
#include <cmath>

namespace {

namespace color {
constexpr Rgb kBorder{76, 175, 120};
constexpr Rgb kTitle{255, 214, 90};
constexpr Rgb kBoardDark{18, 30, 22};
constexpr Rgb kBoardLight{22, 37, 27};
constexpr Rgb kHead{182, 243, 107};
constexpr Rgb kTail{38, 128, 84};
constexpr Rgb kDeadHead{200, 200, 200};
constexpr Rgb kDeadTail{70, 70, 70};
constexpr Rgb kEyes{12, 26, 15};
constexpr Rgb kFood{255, 77, 77};
constexpr Rgb kFoodBright{255, 140, 120};
constexpr Rgb kLabel{138, 143, 152};
constexpr Rgb kValue{240, 240, 240};
constexpr Rgb kDim{90, 96, 104};
constexpr Rgb kBox{14, 18, 22};
constexpr Rgb kWarning{255, 120, 90};
}  // namespace color

Rgb mix(Rgb from, Rgb to, double t) {
    const auto channel = [t](std::uint8_t a, std::uint8_t b) {
        return static_cast<std::uint8_t>(std::lround(a + (b - a) * t));
    };
    return {channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b)};
}

// For terminals without 24-bit colour: the nearest of the 256 standard colours.
int to256(Rgb c) {
    const auto level = [](std::uint8_t v) { return static_cast<int>(std::lround(v / 255.0 * 5)); };
    return 16 + 36 * level(c.r) + 6 * level(c.g) + level(c.b);
}

std::string colorCode(bool foreground, const std::optional<Rgb>& c, bool trueColor) {
    if (!c) {
        return foreground ? "39" : "49";
    }
    const std::string base = foreground ? "38;" : "48;";
    if (trueColor) {
        return base + "2;" + std::to_string(c->r) + ";" + std::to_string(c->g) + ";" +
               std::to_string(c->b);
    }
    return base + "5;" + std::to_string(to256(*c));
}

void drawBox(Canvas& canvas, int x, int y, int width, int height, Rgb line) {
    canvas.set(x, y, "╔", line, std::nullopt);
    canvas.set(x + width - 1, y, "╗", line, std::nullopt);
    canvas.set(x, y + height - 1, "╚", line, std::nullopt);
    canvas.set(x + width - 1, y + height - 1, "╝", line, std::nullopt);
    for (int i = x + 1; i < x + width - 1; ++i) {
        canvas.set(i, y, "═", line, std::nullopt);
        canvas.set(i, y + height - 1, "═", line, std::nullopt);
    }
    for (int j = y + 1; j < y + height - 1; ++j) {
        canvas.set(x, j, "║", line, std::nullopt);
        canvas.set(x + width - 1, j, "║", line, std::nullopt);
    }
}

int textWidth(const std::string& text) { return static_cast<int>(splitCharacters(text).size()); }

struct Line {
    std::string text;
    Rgb color;
    bool bold;
};

// A dark box in the middle of the board with a few lines of text.
void drawMessage(Canvas& canvas, const Layout& layout, const std::vector<Line>& lines) {
    int inner = 0;
    for (const Line& line : lines) {
        inner = std::max(inner, textWidth(line.text));
    }
    const int boardColumns = layout.boardWidth * 2;
    const int width = std::min(inner + 4, boardColumns);
    const int height = static_cast<int>(lines.size()) + 2;
    const int left = 1 + (boardColumns - width) / 2;
    const int top = 1 + (layout.boardHeight - height) / 2;
    for (int y = top; y < top + height; ++y) {
        for (int x = left; x < left + width; ++x) {
            canvas.set(x, y, " ", std::nullopt, color::kBox);
        }
    }
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const Line& line = lines[i];
        const int x = left + (width - textWidth(line.text)) / 2;
        canvas.print(x, top + 1 + static_cast<int>(i), line.text, line.color, color::kBox, line.bold);
    }
}

std::vector<Line> messageFor(const Scene& scene) {
    const Game& game = scene.game;
    const Line gap{"", color::kValue, false};
    switch (game.state()) {
        case State::Ready:
            return {{"S N A K E", color::kTitle, true},
                    gap,
                    {"Arrows/WASD: move", color::kValue, false},
                    {"Space: start", color::kValue, false}};
        case State::Paused:
            return {{"PAUSED", color::kTitle, true},
                    gap,
                    {"Space: continue", color::kValue, false},
                    {"Q: quit", color::kLabel, false}};
        case State::Over:
        case State::Won: {
            std::vector<Line> lines = {
                {game.state() == State::Won ? "YOU WIN!" : "GAME OVER",
                 game.state() == State::Won ? color::kTitle : color::kWarning, true},
                {"Score " + std::to_string(game.score()), color::kValue, false}};
            if (scene.newBest) {
                lines.push_back({"New best score!", color::kTitle, true});
            }
            lines.push_back(gap);
            lines.push_back({"R/Space: play again", color::kValue, false});
            lines.push_back({"Q: quit", color::kLabel, false});
            return lines;
        }
        case State::Playing:
            break;
    }
    return {};
}

void drawPanel(Canvas& canvas, const Scene& scene) {
    const Game& game = scene.game;
    const int x = scene.layout.boardWidth * 2 + 4;
    const int limit = scene.layout.boardHeight;  // panel rows 1..boardHeight
    int row = 1;
    const auto stat = [&](const std::string& label, const std::string& value, Rgb valueColor) {
        if (row <= limit) {
            canvas.print(x, row, label, color::kLabel, std::nullopt);
            canvas.print(x + 8, row, value, valueColor, std::nullopt, true);
        }
        ++row;
    };
    stat("SCORE", std::to_string(game.score()), color::kTitle);
    stat("BEST", std::to_string(std::max(scene.best, game.score())), color::kValue);
    stat("LENGTH", std::to_string(game.snake().size()), color::kValue);
    std::string bar;
    for (int level = 1; level <= Game::kMaxSpeedLevel; ++level) {
        bar += level <= game.speedLevel() ? "▰" : "▱";
    }
    stat("SPEED", bar, color::kBorder);
    if (limit > 8) {
        ++row;  // a gap before the keys, when there is room for it
    }
    const std::pair<const char*, const char*> help[] = {
        {"←↑↓→ WASD", "move"}, {"Space P", "pause"}, {"R", "restart"}, {"Q", "quit"}};
    for (const auto& [keys, action] : help) {
        if (row <= limit) {
            canvas.print(x, row, keys, color::kValue, std::nullopt);
            canvas.print(x + 11, row, action, color::kDim, std::nullopt);
        }
        ++row;
    }
}

}  // namespace

std::vector<std::string> splitCharacters(const std::string& utf8) {
    std::vector<std::string> characters;
    for (std::size_t i = 0; i < utf8.size();) {
        const auto lead = static_cast<unsigned char>(utf8[i]);
        const std::size_t length = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        characters.push_back(utf8.substr(i, length));
        i += length;
    }
    return characters;
}

Canvas::Canvas(int width, int height)
    : width_(width), height_(height), glyphs_(static_cast<std::size_t>(width * height)) {}

void Canvas::set(int x, int y, const std::string& text, std::optional<Rgb> fg,
                 std::optional<Rgb> bg, bool bold) {
    if (x < 0 || y < 0 || x >= width_ || y >= height_) {
        return;
    }
    glyphs_[static_cast<std::size_t>(y * width_ + x)] = {text, fg, bg, bold};
}

void Canvas::print(int x, int y, const std::string& text, std::optional<Rgb> fg,
                   std::optional<Rgb> bg, bool bold) {
    for (const std::string& character : splitCharacters(text)) {
        set(x++, y, character, fg, bg, bold);
    }
}

const Glyph& Canvas::at(int x, int y) const {
    return glyphs_[static_cast<std::size_t>(y * width_ + x)];
}

namespace {

std::string styleOf(const Glyph& glyph, bool trueColor) {
    return std::string("\x1b[0;") + (glyph.bold ? "1;" : "") + colorCode(true, glyph.fg, trueColor) +
           ";" + colorCode(false, glyph.bg, trueColor) + "m";
}

std::string moveTo(int x, int y) {
    return "\x1b[" + std::to_string(y + 1) + ";" + std::to_string(x + 1) + "H";
}

}  // namespace

std::string Canvas::toAnsi(bool trueColor) const {
    std::string out;
    for (int y = 0; y < height_; ++y) {
        out += moveTo(0, y);
        std::string current;
        for (int x = 0; x < width_; ++x) {
            const std::string style = styleOf(at(x, y), trueColor);
            if (style != current) {
                out += style;
                current = style;
            }
            out += at(x, y).text;
        }
        out += "\x1b[0m\x1b[K";
    }
    return out + "\x1b[0m\x1b[J";
}

std::string Canvas::changesSince(const Canvas& previous, bool trueColor) const {
    if (previous.width_ != width_ || previous.height_ != height_) {
        return toAnsi(trueColor);
    }
    std::string out;
    std::string current;
    int cursorX = -1;
    int cursorY = -1;
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            if (at(x, y) == previous.at(x, y)) {
                continue;
            }
            if (x != cursorX || y != cursorY) {
                out += moveTo(x, y);
            }
            const std::string style = styleOf(at(x, y), trueColor);
            if (style != current) {
                out += style;
                current = style;
            }
            out += at(x, y).text;
            cursorX = x + 1;
            cursorY = y;
        }
    }
    return out.empty() ? out : out + "\x1b[0m";
}

std::optional<Layout> fitLayout(int columns, int rows) {
    const int height = std::min(kMaxBoardHeight, rows - 2);
    if (height < kMinBoardHeight) {
        return std::nullopt;
    }
    int width = std::min(kMaxBoardWidth, (columns - 2 - kPanelWidth) / 2);
    if (width >= kMinBoardWidth) {
        return Layout{width, height, true};
    }
    width = std::min(kMaxBoardWidth, (columns - 2) / 2);
    if (width >= kMinBoardWidth) {
        return Layout{width, height, false};
    }
    return std::nullopt;
}

int canvasWidth(const Layout& layout) {
    return layout.boardWidth * 2 + 2 + (layout.panel ? kPanelWidth : 0);
}

int canvasHeight(const Layout& layout) { return layout.boardHeight + 2; }

Canvas drawGame(const Scene& scene) {
    const Game& game = scene.game;
    const Layout& layout = scene.layout;
    Canvas canvas(canvasWidth(layout), canvasHeight(layout));
    drawBox(canvas, 0, 0, layout.boardWidth * 2 + 2, layout.boardHeight + 2, color::kBorder);
    canvas.print(2, 0, " SNAKE ", color::kTitle, std::nullopt, true);
    if (!layout.panel) {
        const std::string score = " " + std::to_string(game.score()) + " ";
        canvas.print(layout.boardWidth * 2 - textWidth(score), 0, score, color::kValue,
                     std::nullopt, true);
    }

    // Only the visible part of the board: it can be smaller than the game after a resize.
    const int columns = std::min(game.width(), layout.boardWidth);
    const int rows = std::min(game.height(), layout.boardHeight);
    const auto cell = [&](int x, int y, const std::string& left, const std::string& right,
                          std::optional<Rgb> fg, Rgb bg) {
        if (x < columns && y < rows) {
            canvas.set(1 + x * 2, 1 + y, left, fg, bg);
            canvas.set(2 + x * 2, 1 + y, right, fg, bg);
        }
    };
    const auto boardColor = [](int x, int y) {
        return (x + y) % 2 == 0 ? color::kBoardDark : color::kBoardLight;
    };
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            cell(x, y, " ", " ", std::nullopt, boardColor(x, y));
        }
    }

    if (game.state() != State::Won) {
        const Point food = game.food();
        const Rgb foodColor = scene.frame % 4 < 2 ? color::kFood : color::kFoodBright;
        cell(food.x, food.y, "▐", "▌", foodColor, boardColor(food.x, food.y));
    }

    const bool dead = game.state() == State::Over;
    const Rgb head = dead ? color::kDeadHead : color::kHead;
    const Rgb tail = dead ? color::kDeadTail : color::kTail;
    const auto& snake = game.snake();
    for (std::size_t i = snake.size(); i-- > 0;) {
        const double t = snake.size() > 1 ? static_cast<double>(i) / (snake.size() - 1) : 0;
        const Rgb body = mix(head, tail, t);
        if (i == 0) {
            const char* eyes = dead ? "×" : "•";
            cell(snake[i].x, snake[i].y, eyes, eyes, color::kEyes, body);
        } else {
            cell(snake[i].x, snake[i].y, " ", " ", std::nullopt, body);
        }
    }

    if (layout.panel) {
        drawPanel(canvas, scene);
    }
    const std::vector<Line> message = messageFor(scene);
    if (!message.empty()) {
        drawMessage(canvas, layout, message);
    }
    return canvas;
}

Canvas drawTooSmall(int columns, int rows, int needColumns, int needRows, bool canRestart) {
    std::vector<std::string> lines = {
        "Window too small",
        "Now " + std::to_string(columns) + "×" + std::to_string(rows) + ", need " +
            std::to_string(needColumns) + "×" + std::to_string(needRows),
        "Make it bigger, or zoom",
        "out with Ctrl and -"};
    if (canRestart) {
        lines.push_back("R: new smaller game");
    }
    lines.push_back("Q: quit");
    int width = 0;
    for (const std::string& line : lines) {
        width = std::max(width, textWidth(line));
    }
    Canvas canvas(std::min(width, std::max(columns, 1)), static_cast<int>(lines.size()));
    for (std::size_t i = 0; i < lines.size(); ++i) {
        canvas.print(0, static_cast<int>(i), lines[i], i == 0 ? color::kWarning : color::kValue,
                     std::nullopt, i == 0);
    }
    return canvas;
}
