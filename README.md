# Console Snake

[![tests](https://github.com/baubek408/Console-Snake-game/actions/workflows/tests.yml/badge.svg)](https://github.com/baubek408/Console-Snake-game/actions/workflows/tests.yml)

The classic Snake game, played right in the terminal, in colour. Eat the food to grow;
don't hit the walls or yourself. The snake speeds up as you score.

```text
╔═ SNAKE ══════════════════════════════╗
║                                      ║  SCORE   0
║                                      ║  BEST    0
║                                      ║  LENGTH  4
║                                      ║  SPEED   ▰▱▱▱▱▱
║            ••██████                  ║
║                                      ║  ←↑↓→ WASD  move
║                                      ║  Space P    pause
║                                      ║  R          restart
║                              ▐▌      ║  Q          quit
║                                      ║
╚══════════════════════════════════════╝
```

In the terminal the board is a dark checkerboard, the snake fades from bright green at the
head to a deeper green at the tail, and the food blinks red.

The first version was written in C#; this is a rewrite in C++17.

## Play

Needs a C++17 compiler and `make` on Linux or macOS. No libraries.

```bash
make
./snake
```

| Keys | Action |
|---|---|
| Arrows, WASD or HJKL | Move (starts the game) |
| Space or P | Start, pause, continue |
| R | New game |
| Q or Ctrl+C | Quit |

- Each food gives a point and makes the snake one cell longer and a little faster.
- Fast turns are remembered: pressing ↑ then ← quickly makes both turns, one per step.
- Fill the whole board to win.
- The best score is kept in `~/.local/share/console-snake/best_score`.

The board fits the terminal window (up to 30×20 cells). If the window is too small, the
game pauses and says what size it needs; after a game ends, resizing gives a board that
fits. Colours are 24-bit where the terminal supports them (`COLORTERM=truecolor`, as in
VS Code), otherwise the nearest of 256 colours.

## How it works

| File | Responsibility |
|---|---|
| `src/game.*` | The rules: moving, turning, eating, collisions, speed |
| `src/input.*` | Turning terminal bytes into keys (arrows arrive as escape sequences) |
| `src/render.*` | Drawing a frame into a grid of coloured characters |
| `src/terminal.*` | Raw keyboard mode, the separate game screen, window size |
| `src/best_score.*` | Saving the best score |
| `src/main.cpp` | The game loop |

- Each board cell is two characters wide, so cells look square.
- Every frame is compared with the one already on screen and only the changed characters
  are sent, usually a few per step, so there is no flicker.
- The game uses the terminal's separate screen and restores the terminal when it exits,
  so your shell looks exactly as before.

## Tests

```bash
make test
```

The rules, the key parsing and the drawing are tested without a terminal. Tests are
built with AddressSanitizer and UndefinedBehaviorSanitizer.
