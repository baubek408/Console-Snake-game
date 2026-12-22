#include <chrono>
#include <iostream>
#include <optional>
#include <random>
#include <string>

#include "best_score.hpp"
#include "game.hpp"
#include "input.hpp"
#include "render.hpp"
#include "terminal.hpp"

namespace {

using Clock = std::chrono::steady_clock;

constexpr int kIdleWaitMs = 250;  // how long to wait for a key when nothing moves
constexpr int kEscapeWaitMs = 30;  // time for the rest of an arrow key's bytes

unsigned newSeed() { return std::random_device{}(); }

class App {
public:
    explicit App(Terminal& terminal)
        : terminal_(terminal),
          trueColor_(Terminal::supportsTrueColor()),
          bestFile_(defaultBestScoreFile()),
          best_(loadBestScore(bestFile_)) {
        measure();
        newGame();
    }

    void run() {
        while (!quit_ && !terminal_.quitRequested()) {
            if (terminal_.resized()) {
                measure();
                if (game_ && layout_ && game_->state() != State::Playing &&
                    game_->state() != State::Paused) {
                    newGame();  // no game in progress: use the new size right away
                }
                terminal_.write("\x1b[2J");
                onScreen_.reset();  // the screen was cleared: draw everything again
                if (!fits() && game_) {
                    pauseIfPlaying();
                }
            }
            draw();
            handle(waitForKeys());
            advance();
        }
    }

private:
    void measure() {
        const TerminalSize size = terminal_.size();
        columns_ = size.columns;
        rows_ = size.rows;
        layout_ = fitLayout(columns_, rows_);
    }

    // The game can keep its board only while the window is big enough for it.
    bool fits() const {
        return layout_ && game_ && game_->width() <= layout_->boardWidth &&
               game_->height() <= layout_->boardHeight;
    }

    void newGame() {
        if (!layout_) {
            game_.reset();
            return;
        }
        game_.emplace(layout_->boardWidth, layout_->boardHeight, newSeed());
        newBest_ = false;
        frame_ = 0;
    }

    void pauseIfPlaying() {
        if (game_->state() == State::Playing) {
            game_->togglePause();
        }
    }

    void draw() {
        const int needColumns = game_ ? game_->width() * 2 + 2 : kMinBoardWidth * 2 + 2;
        const int needRows = game_ ? game_->height() + 2 : kMinBoardHeight + 2;
        Canvas canvas = drawTooSmall(columns_, rows_, needColumns, needRows,
                                     game_.has_value() && layout_.has_value());
        if (game_ && fits()) {
            Layout layout = *layout_;
            layout.boardWidth = game_->width();
            layout.boardHeight = game_->height();
            canvas = drawGame(Scene{*game_, layout, best_, newBest_, frame_});
        }
        terminal_.write(onScreen_ ? canvas.changesSince(*onScreen_, trueColor_)
                                  : canvas.toAnsi(trueColor_));
        onScreen_ = std::move(canvas);
    }

    std::vector<Key> waitForKeys() {
        int timeout = kIdleWaitMs;
        if (game_ && game_->state() == State::Playing) {
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
                nextStep_ - Clock::now());
            timeout = static_cast<int>(std::max<long long>(0, left.count()));
        }
        const std::string bytes = terminal_.read(timeout);
        std::vector<Key> keys = parser_.feed(bytes, bytes.empty());
        if (!bytes.empty() && bytes.back() == '\x1b') {
            // Maybe the start of an arrow key: wait briefly for the rest of it.
            const std::string rest = terminal_.read(kEscapeWaitMs);
            const std::vector<Key> more = parser_.feed(rest, true);
            keys.insert(keys.end(), more.begin(), more.end());
        }
        return keys;
    }

    void handle(const std::vector<Key>& keys) {
        for (const Key key : keys) {
            if (key == Key::Quit) {
                quit_ = true;
                return;
            }
            if (!game_ || !fits()) {
                if (key == Key::Restart && layout_) {
                    newGame();
                }
                continue;
            }
            switch (key) {
                case Key::Up:
                    play(Direction::Up);
                    break;
                case Key::Down:
                    play(Direction::Down);
                    break;
                case Key::Left:
                    play(Direction::Left);
                    break;
                case Key::Right:
                    play(Direction::Right);
                    break;
                case Key::Pause:
                case Key::Start:
                    if (game_->state() == State::Over || game_->state() == State::Won) {
                        newGame();
                    } else if (game_->state() == State::Playing) {
                        game_->togglePause();
                    } else {
                        begin();
                    }
                    break;
                case Key::Restart:
                    newGame();
                    break;
                case Key::Quit:
                    break;
            }
        }
    }

    void play(Direction direction) {
        game_->turn(direction);
        if (game_->state() == State::Ready || game_->state() == State::Paused) {
            begin();
        }
    }

    void begin() {
        game_->start();
        nextStep_ = Clock::now() + game_->tickInterval();
    }

    void advance() {
        if (!game_ || !fits() || game_->state() != State::Playing || Clock::now() < nextStep_) {
            return;
        }
        game_->step();
        ++frame_;
        nextStep_ += game_->tickInterval();
        if (nextStep_ < Clock::now()) {
            nextStep_ = Clock::now() + game_->tickInterval();  // fell behind: do not rush
        }
        const bool finished = game_->state() == State::Over || game_->state() == State::Won;
        if (finished && game_->score() > best_) {
            best_ = game_->score();
            newBest_ = true;
            saveBestScore(bestFile_, best_);
        }
    }

    Terminal& terminal_;
    bool trueColor_;
    std::filesystem::path bestFile_;
    int best_;
    bool newBest_ = false;
    int frame_ = 0;
    int columns_ = 0;
    int rows_ = 0;
    std::optional<Layout> layout_;
    std::optional<Game> game_;
    std::optional<Canvas> onScreen_;  // what the terminal shows now
    KeyParser parser_;
    Clock::time_point nextStep_ = Clock::now();
    bool quit_ = false;
};

}  // namespace

int main() {
    if (!Terminal::isInteractive()) {
        std::cerr << "Snake needs a terminal: run ./snake directly, not through a pipe.\n";
        return 1;
    }
    Terminal terminal;
    App app(terminal);
    app.run();
    return 0;
}
