// Small self-contained tests: run with `make test`.
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <string>

#include "../src/best_score.hpp"
#include "../src/game.hpp"
#include "../src/input.hpp"
#include "../src/render.hpp"

namespace fs = std::filesystem;

static int checks = 0;
static int failures = 0;

#define CHECK(condition)                                                              \
    do {                                                                              \
        ++checks;                                                                     \
        if (!(condition)) {                                                           \
            ++failures;                                                               \
            std::cerr << __FILE__ << ":" << __LINE__ << ": failed: " #condition "\n"; \
        }                                                                             \
    } while (0)

static Point head(const Game& game) { return game.snake().front(); }

static bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

// The canvas as plain text, one string per row.
static std::vector<std::string> rows(const Canvas& canvas) {
    std::vector<std::string> lines;
    for (int y = 0; y < canvas.height(); ++y) {
        std::string line;
        for (int x = 0; x < canvas.width(); ++x) {
            line += canvas.at(x, y).text;
        }
        lines.push_back(line);
    }
    return lines;
}

static std::string allText(const Canvas& canvas) {
    std::string text;
    for (const std::string& line : rows(canvas)) {
        text += line + "\n";
    }
    return text;
}

// --- Rules ------------------------------------------------------------------------------

static void testStartAndMove() {
    Game game(20, 10, 1);
    CHECK(game.state() == State::Ready);
    CHECK(game.snake().size() == 4);
    CHECK(head(game) == Point({10, 5}));
    CHECK(game.direction() == Direction::Right);
    CHECK(std::find(game.snake().begin(), game.snake().end(), game.food()) == game.snake().end());

    game.step();
    CHECK(head(game) == Point({10, 5}));  // does not move before the start

    game.placeFoodAt({0, 0});
    game.start();
    game.step();
    CHECK(head(game) == Point({11, 5}));
    CHECK(game.snake().back() == Point({8, 5}));
    CHECK(game.snake().size() == 4);

    game.togglePause();
    game.step();
    CHECK(head(game) == Point({11, 5}));
    game.togglePause();
    game.step();
    CHECK(head(game) == Point({12, 5}));
}

static void testTurns() {
    Game game(20, 10, 1);
    game.placeFoodAt({0, 0});
    game.start();

    game.turn(Direction::Left);  // straight back into the body: ignored
    game.step();
    CHECK(head(game) == Point({11, 5}));

    // Two quick presses before the next step both count: up, then left.
    game.turn(Direction::Up);
    game.turn(Direction::Left);
    game.step();
    CHECK(head(game) == Point({11, 4}));
    game.step();
    CHECK(head(game) == Point({10, 4}));
    CHECK(game.direction() == Direction::Left);

    // At most three turns wait in line; repeating the same direction is not queued.
    game.turn(Direction::Down);
    game.turn(Direction::Down);
    game.turn(Direction::Right);
    game.turn(Direction::Up);
    game.turn(Direction::Left);  // fourth: dropped
    game.step();
    game.step();
    game.step();
    game.step();
    CHECK(head(game) == Point({11, 3}));  // down, right, up, then up again
    CHECK(game.direction() == Direction::Up);
}

static void testEatingGrowsAndSpeedsUp() {
    Game game(20, 10, 7);
    game.start();
    CHECK(game.tickInterval().count() == 140);
    CHECK(game.speedLevel() == 1);

    game.placeFoodAt({11, 5});
    game.step();
    CHECK(game.score() == 1);
    CHECK(game.snake().size() == 5);
    CHECK(game.snake().back() == Point({7, 5}));  // the tail stayed: the snake grew
    CHECK(game.food() != Point({11, 5}));
    CHECK(std::find(game.snake().begin(), game.snake().end(), game.food()) == game.snake().end());
    CHECK(game.tickInterval().count() == 136);

    for (int i = 0; i < 40; ++i) {
        game.placeFoodAt({head(game).x + 1, 5});
        if (head(game).x + 1 >= game.width()) {
            break;
        }
        game.step();
    }
    CHECK(game.tickInterval().count() >= 60);
    CHECK(game.speedLevel() >= 2 && game.speedLevel() <= Game::kMaxSpeedLevel);
}

static void testWallsEndTheGame() {
    Game game(8, 4, 1);  // head at (4, 2), going right
    game.placeFoodAt({0, 0});
    game.start();
    game.step();
    game.step();
    game.step();
    CHECK(head(game) == Point({7, 2}));
    CHECK(game.state() == State::Playing);
    game.step();
    CHECK(game.state() == State::Over);
    CHECK(head(game) == Point({7, 2}));  // stays where it hit

    game.turn(Direction::Up);
    game.step();
    CHECK(game.state() == State::Over);
}

static void testBitingItself() {
    // A loop: the head at (2, 1) going down runs into (2, 2), which is body.
    Game game(6, 4, {{2, 1}, {3, 1}, {3, 2}, {2, 2}, {1, 2}}, Direction::Down, 1);
    game.placeFoodAt({0, 0});
    game.start();
    game.step();
    CHECK(game.state() == State::Over);
}

static void testChasingTheTailIsAllowed() {
    // A 2x2 square: the head moves into the cell the tail leaves in the same step.
    Game game(6, 4, {{1, 1}, {2, 1}, {2, 2}, {1, 2}}, Direction::Down, 1);
    game.placeFoodAt({5, 3});
    game.start();
    game.step();
    CHECK(game.state() == State::Playing);
    CHECK(head(game) == Point({1, 2}));

    // But not when the snake grows in that step, because then the tail stays.
    Game growing(6, 4, {{1, 1}, {2, 1}, {2, 2}, {1, 2}, {0, 2}}, Direction::Down, 1);
    growing.placeFoodAt({1, 2});  // pretend food is on the tail cell
    growing.start();
    growing.step();
    CHECK(growing.state() == State::Over);
}

static void testFillingTheBoardWins() {
    // 6x3 board with every cell but (5, 2) taken; the head at (4, 2) going right.
    std::deque<Point> snake = {{4, 2}, {3, 2}, {2, 2}, {1, 2}, {0, 2}, {0, 1}, {1, 1}, {2, 1}, {3, 1},
                               {4, 1}, {5, 1}, {5, 0}, {4, 0}, {3, 0}, {2, 0}, {1, 0}, {0, 0}};
    Game game(6, 3, snake, Direction::Right, 1);
    CHECK(game.food() == Point({5, 2}));  // the only free cell
    game.start();
    game.step();
    CHECK(game.state() == State::Won);
    CHECK(game.score() == 1);
    CHECK(game.snake().size() == 18);
}

// --- Keys -------------------------------------------------------------------------------

static void testKeys() {
    KeyParser parser;
    CHECK(parser.feed("\x1b[A\x1b[B\x1b[C\x1b[D", false) ==
          std::vector<Key>({Key::Up, Key::Down, Key::Right, Key::Left}));
    CHECK(parser.feed("wasdWhjkl", false) ==
          std::vector<Key>({Key::Up, Key::Left, Key::Down, Key::Right, Key::Up, Key::Left,
                            Key::Down, Key::Up, Key::Right}));
    CHECK(parser.feed(" pPrq\x03\r", false) ==
          std::vector<Key>({Key::Pause, Key::Pause, Key::Pause, Key::Restart, Key::Quit, Key::Quit,
                            Key::Start}));
    CHECK(parser.feed("x9!", false).empty());

    // An arrow split across two reads.
    CHECK(parser.feed("\x1b", false).empty());
    CHECK(parser.feed("[", false).empty());
    CHECK(parser.feed("C", false) == std::vector<Key>({Key::Right}));

    CHECK(parser.feed("\x1bOA", false) == std::vector<Key>({Key::Up}));         // application mode
    CHECK(parser.feed("\x1b[1;5D", false) == std::vector<Key>({Key::Left}));    // Ctrl+Left
    CHECK(parser.feed("\x1b[3~", false).empty());                               // Delete: ignored
    CHECK(parser.feed("\x1b", true) == std::vector<Key>({Key::Pause}));         // Esc on its own
    CHECK(parser.feed("\x1b[", true).empty());                                  // broken: dropped
    CHECK(parser.feed("d", false) == std::vector<Key>({Key::Right}));
}

// --- Drawing ----------------------------------------------------------------------------

static void testLayout() {
    CHECK(!fitLayout(25, 30));  // too narrow
    CHECK(!fitLayout(80, 9));   // too short
    const auto big = fitLayout(200, 60);
    CHECK(big && big->boardWidth == kMaxBoardWidth && big->boardHeight == kMaxBoardHeight &&
          big->panel);
    const auto medium = fitLayout(80, 22);
    CHECK(medium && medium->boardWidth == 27 && medium->boardHeight == 20 && medium->panel);
    CHECK(canvasWidth(*medium) <= 80 && canvasHeight(*medium) <= 22);
    const auto narrow = fitLayout(40, 12);
    CHECK(narrow && narrow->boardWidth == 19 && narrow->boardHeight == 10 && !narrow->panel);
    CHECK(canvasWidth(*narrow) <= 40);
}

static void testDrawingTheBoard() {
    Game game(12, 8, {{5, 4}, {4, 4}, {3, 4}}, Direction::Right, 3);
    game.placeFoodAt({9, 2});
    game.start();
    const Layout layout{12, 8, true};
    const Canvas canvas = drawGame({game, layout, 31, false, 0});
    const std::vector<std::string> lines = rows(canvas);
    CHECK(canvas.width() == 12 * 2 + 2 + kPanelWidth);
    CHECK(canvas.height() == 10);
    CHECK(lines[0].rfind("╔═ SNAKE ═", 0) == 0);
    CHECK(lines[9].rfind("╚══", 0) == 0);

    // Each cell is two columns: the head (5, 4) is at columns 11-12 of row 5.
    CHECK(canvas.at(11, 5).text == "•" && canvas.at(12, 5).text == "•");
    CHECK(canvas.at(9, 5).bg.has_value() && canvas.at(9, 5).bg != canvas.at(1, 1).bg);
    CHECK(canvas.at(19, 3).text == "▐" && canvas.at(20, 3).text == "▌");  // food at (9, 2)

    const std::string text = allText(canvas);
    CHECK(contains(text, "SCORE   0"));
    CHECK(contains(text, "BEST    31"));
    CHECK(contains(text, "LENGTH  3"));
    CHECK(contains(text, "SPEED   ▰▱▱▱▱▱"));
    CHECK(contains(text, "Q          quit"));
    CHECK(!contains(text, "PAUSED"));

    // The shown best score follows a new record during the game.
    for (int i = 0; i < 2; ++i) {
        game.placeFoodAt({head(game).x + 1, 4});
        game.step();
    }
    CHECK(contains(allText(drawGame({game, layout, 1, false, 0})), "BEST    2"));
}

static void testMessages() {
    const Layout layout{12, 8, false};
    Game game(12, 8, 1);
    CHECK(contains(allText(drawGame({game, layout, 0, false, 0})), "Space: start"));
    game.start();
    CHECK(!contains(allText(drawGame({game, layout, 0, false, 0})), "Space"));
    game.togglePause();
    CHECK(contains(allText(drawGame({game, layout, 0, false, 0})), "PAUSED"));
    game.togglePause();
    game.placeFoodAt({0, 0});
    for (int i = 0; i < 10; ++i) {
        game.step();
    }
    const std::string over = allText(drawGame({game, layout, 0, true, 0}));
    CHECK(contains(over, "GAME OVER"));
    CHECK(contains(over, "New best score!"));
    CHECK(contains(over, "R/Space: play again"));
    CHECK(contains(over, "×"));  // the head by the wall; the message box hides one eye
    CHECK(contains(over, " 0 "));  // no panel: the score is in the top border

    // Every message fits inside the smallest board.
    for (const std::string& line : rows(drawGame({game, layout, 0, true, 0}))) {
        CHECK(static_cast<int>(splitCharacters(line).size()) == 12 * 2 + 2);
    }
    const std::string small = allText(drawTooSmall(40, 9, 56, 22, true));
    CHECK(contains(small, "Now 40×9, need 56×22"));
    CHECK(contains(small, "R: new smaller game"));
    CHECK(!contains(allText(drawTooSmall(20, 5, 26, 10, false)), "R: new"));
}

static void testTerminalOutput() {
    Canvas canvas(4, 2);
    canvas.print(0, 0, "ab", Rgb{255, 0, 0}, std::nullopt);
    canvas.set(1, 1, "▐", std::nullopt, Rgb{0, 0, 255});

    const std::string full = canvas.toAnsi(true);
    CHECK(contains(full, "\x1b[1;1H"));
    CHECK(contains(full, "38;2;255;0;0"));
    CHECK(contains(full, "48;2;0;0;255"));
    const std::string plain = std::regex_replace(full, std::regex("\x1b\\[[0-9;]*[A-Za-z]"), "");
    CHECK(plain == "ab  " " ▐  ");
    CHECK(contains(canvas.toAnsi(false), "38;5;196"));  // 256-colour fallback for pure red

    CHECK(canvas.changesSince(canvas, true).empty());
    Canvas next = canvas;
    next.set(3, 1, "x", std::nullopt, std::nullopt);
    const std::string diff = next.changesSince(canvas, true);
    CHECK(contains(diff, "\x1b[2;4H"));
    CHECK(std::regex_replace(diff, std::regex("\x1b\\[[0-9;]*[A-Za-z]"), "") == "x");
    CHECK(Canvas(5, 2).changesSince(canvas, true) == Canvas(5, 2).toAnsi(true));
}

// --- Best score -------------------------------------------------------------------------

static void testBestScore(const fs::path& dir) {
    const fs::path file = dir / "nested" / "best_score";
    CHECK(loadBestScore(file) == 0);
    CHECK(saveBestScore(file, 42));
    CHECK(loadBestScore(file) == 42);
    std::ofstream(file) << "not a number";
    CHECK(loadBestScore(file) == 0);

    setenv("XDG_DATA_HOME", "/tmp/xdg", 1);
    CHECK(defaultBestScoreFile() == fs::path("/tmp/xdg/console-snake/best_score"));
    unsetenv("XDG_DATA_HOME");
    setenv("HOME", "/home/someone", 1);
    CHECK(defaultBestScoreFile() == fs::path("/home/someone/.local/share/console-snake/best_score"));
}

int main() {
    const fs::path dir = fs::temp_directory_path() / "console-snake-tests";
    fs::remove_all(dir);
    fs::create_directories(dir);

    testStartAndMove();
    testTurns();
    testEatingGrowsAndSpeedsUp();
    testWallsEndTheGame();
    testBitingItself();
    testChasingTheTailIsAllowed();
    testFillingTheBoardWins();
    testKeys();
    testLayout();
    testDrawingTheBoard();
    testMessages();
    testTerminalOutput();
    testBestScore(dir);

    fs::remove_all(dir);
    std::cout << checks - failures << " of " << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
