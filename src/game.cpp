#include "game.hpp"

#include <algorithm>
#include <iterator>
#include <vector>

namespace {

constexpr int kSlowestMs = 140;
constexpr int kFastestMs = 60;
constexpr int kFasterPerFoodMs = 4;

bool opposite(Direction a, Direction b) {
    return (a == Direction::Up && b == Direction::Down) ||
           (a == Direction::Down && b == Direction::Up) ||
           (a == Direction::Left && b == Direction::Right) ||
           (a == Direction::Right && b == Direction::Left);
}

Point moved(Point point, Direction direction) {
    switch (direction) {
        case Direction::Up:
            return {point.x, point.y - 1};
        case Direction::Down:
            return {point.x, point.y + 1};
        case Direction::Left:
            return {point.x - 1, point.y};
        case Direction::Right:
            return {point.x + 1, point.y};
    }
    return point;
}

}  // namespace

Game::Game(int width, int height, unsigned seed)
    : width_(std::max(width, kStartLength + 2)), height_(std::max(height, 3)), random_(seed) {
    const int y = height_ / 2;
    const int headX = width_ / 2;
    for (int i = 0; i < kStartLength; ++i) {
        snake_.push_back({headX - i, y});
    }
    placeFood();
}

Game::Game(int width, int height, std::deque<Point> snake, Direction direction, unsigned seed)
    : width_(width), height_(height), random_(seed), snake_(std::move(snake)), direction_(direction) {
    if (!placeFood()) {
        state_ = State::Won;
    }
}

void Game::turn(Direction direction) {
    if (state_ == State::Over || state_ == State::Won) {
        return;
    }
    const Direction last = turns_.empty() ? direction_ : turns_.back();
    if (direction == last || opposite(direction, last) ||
        static_cast<int>(turns_.size()) >= kMaxQueuedTurns) {
        return;
    }
    turns_.push_back(direction);
}

void Game::start() {
    if (state_ == State::Ready || state_ == State::Paused) {
        state_ = State::Playing;
    }
}

void Game::togglePause() {
    if (state_ == State::Playing) {
        state_ = State::Paused;
    } else if (state_ == State::Paused) {
        state_ = State::Playing;
    }
}

void Game::step() {
    if (state_ != State::Playing) {
        return;
    }
    if (!turns_.empty()) {
        direction_ = turns_.front();
        turns_.pop_front();
    }
    const Point next = moved(snake_.front(), direction_);
    const bool eating = next == food_;
    // The tail moves away in the same step, so the head may enter its cell, unless the snake grows.
    const auto bodyEnd = eating ? snake_.end() : std::prev(snake_.end());
    if (!insideBoard(next) || std::find(snake_.begin(), bodyEnd, next) != bodyEnd) {
        state_ = State::Over;
        return;
    }
    snake_.push_front(next);
    if (!eating) {
        snake_.pop_back();
        return;
    }
    ++score_;
    if (!placeFood()) {
        state_ = State::Won;
    }
}

std::chrono::milliseconds Game::tickInterval() const {
    return std::chrono::milliseconds(std::max(kFastestMs, kSlowestMs - kFasterPerFoodMs * score_));
}

int Game::speedLevel() const {
    const int faster = kSlowestMs - static_cast<int>(tickInterval().count());
    const int range = kSlowestMs - kFastestMs;
    return 1 + faster * (kMaxSpeedLevel - 1) / range;
}

bool Game::insideBoard(Point point) const {
    return point.x >= 0 && point.y >= 0 && point.x < width_ && point.y < height_;
}

bool Game::placeFood() {
    // Pick among the free cells, so this never loops forever on a crowded board.
    std::vector<Point> free;
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            const Point point{x, y};
            if (std::find(snake_.begin(), snake_.end(), point) == snake_.end()) {
                free.push_back(point);
            }
        }
    }
    if (free.empty()) {
        return false;
    }
    std::uniform_int_distribution<std::size_t> pick(0, free.size() - 1);
    food_ = free[pick(random_)];
    return true;
}
