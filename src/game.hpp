#pragma once

#include <chrono>
#include <deque>
#include <random>

struct Point {
    int x;
    int y;

    bool operator==(const Point& other) const { return x == other.x && y == other.y; }
    bool operator!=(const Point& other) const { return !(*this == other); }
};

enum class Direction { Up, Down, Left, Right };

enum class State {
    Ready,    // waiting for the first key
    Playing,
    Paused,
    Over,     // hit a wall or itself
    Won,      // filled the whole board
};

// The rules of the game, with no screen or keyboard: easy to test.
class Game {
public:
    static constexpr int kStartLength = 4;
    static constexpr int kMaxQueuedTurns = 3;
    static constexpr int kMaxSpeedLevel = 6;

    Game(int width, int height, unsigned seed);
    // Start from a given snake (head first) moving in `direction`: for tests and puzzles.
    Game(int width, int height, std::deque<Point> snake, Direction direction, unsigned seed);

    // Remember a turn for the next steps. Turning back into the body is ignored,
    // so fast presses like Up, Left while going Right both count.
    void turn(Direction direction);
    void start();
    void togglePause();
    void step();  // move one cell; does nothing unless Playing

    int width() const { return width_; }
    int height() const { return height_; }
    const std::deque<Point>& snake() const { return snake_; }  // front() is the head
    Direction direction() const { return direction_; }
    Point food() const { return food_; }
    int score() const { return score_; }
    State state() const { return state_; }

    std::chrono::milliseconds tickInterval() const;  // shorter as the score grows
    int speedLevel() const;                          // 1 to kMaxSpeedLevel

    // For tests: put the food on a chosen free cell.
    void placeFoodAt(Point point) { food_ = point; }

private:
    bool insideBoard(Point point) const;
    bool placeFood();  // false if there is no free cell left

    int width_;
    int height_;
    std::mt19937 random_;
    std::deque<Point> snake_;
    std::deque<Direction> turns_;
    Direction direction_ = Direction::Right;
    Point food_{0, 0};
    int score_ = 0;
    State state_ = State::Ready;
};
