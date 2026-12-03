# Meadow Mines

**Play it here: https://meadow-mines.netlify.app**

![Meadow Mines screenshot](docs/screenshot.png)

A Minesweeper game whose rules are written in C++17 and compiled to WebAssembly. Every board can be solved without guessing, and there is a hint button.

## Build and run

The repository already contains the built engine (`web/engine.js` and `web/engine.wasm`), so you can skip the build and just serve the `web` folder. To rebuild the engine you need [Emscripten](https://emscripten.org/docs/getting_started/downloads.html). In a new terminal, activate it first (`source ~/emsdk/emsdk_env.sh`), then from the project folder:

```sh
./build_wasm.sh
cd web
python3 -m http.server 8000
```

Then open http://localhost:8000. The page must be served over HTTP; opening `web/index.html` directly won't load the WASM file. Any plain file server works (Python is only used here as one).

`build_wasm.sh` runs this command:

```sh
em++ -std=c++17 -O2 src/main.cpp -o web/engine.js -sMODULARIZE -sEXPORT_NAME=createEngine -sEXPORTED_FUNCTIONS=_run -sEXPORTED_RUNTIME_METHODS=cwrap -sALLOW_MEMORY_GROWTH -sENVIRONMENT=web
```

## How to play

- Click a square to reveal it. Your first reveal and the squares around it are always safe.
- A number shows how many mines touch that square, diagonals included.
- Click a number whose flags already match it to open the rest of its neighbours.
- Right-click to flag a square. On a touch screen, switch to **Flag** and tap.
- Reveal every safe square to win. Flags alone don't win the game.
- **Hint** highlights one move that follows from the numbers on the board. It doesn't play the move for you.
- Keyboard: arrow keys move, **F** flags, **Enter** or **Space** reveals.

| Difficulty | Size | Mines |
|---|---|---|
| Easy | 9 × 9 | 10 |
| Medium | 16 × 16 | 40 |
| Hard | 16 × 30 | 99 |
| Custom | 5–24 rows, 5–30 columns | up to 20% of the squares (logic-only) or 33% (classic) |

When a game ends, a card under the board shows your time and your best time for that size, with a **Play again** button. Games played, wins, squares cleared and best times (Easy, Medium, Hard and your current custom size) are saved in your browser. The **Reset** link in the settings panel clears them.

## Screenshots

| Hint | Win | Game over |
|---|---|---|
| ![Hint](docs/hint.png) | ![Win](docs/win.png) | ![Game over](docs/game-over.png) |

## Logic-only boards

With this on (the default), every board can be finished using only the numbers on screen, with no guessing. After your first click the engine builds a board, runs a solver on it, and keeps the board only if the solver can clear every safe square. If it can't find such a board in time, it tells you to try again or lower the mine count. Turn the option off for ordinary random boards.

The solver uses three rules:

1. If a number already has all its mines flagged or known, its other neighbours are safe.
2. If a number's missing mines equal its unknown neighbours, they are all mines.
3. If one number's unknown neighbours are a subset of another's, subtract them to find safe squares or mines.

## Sample input and output

The engine reads one command per line and answers with one line of JSON. The same commands work in the browser and in the command-line build:

```text
NEW 5 5 3 1 42    new 5x5 board, 3 mines, logic-only on (1), seed 42
REVEAL 2 2        open row 2, column 2
FLAG 0 0          place or remove a flag
HINT              ask for a move that follows from the numbers
```

Reply to `REVEAL 2 2` (shortened):

```json
{"rows": 5, "cols": 5, "mines": 3, "flags": 0, "revealed": 17, "status": 1,
 "message": "This board can be solved without guessing.",
 "cells": [-1, -1, -1, -1, -1, -1, 2, 1, 1, -1, ...]}
```

In `cells`, `-1` is covered, `-2` is flagged and `0` to `8` is a revealed number. `status` is 0 (not started), 1 (playing), 2 (won) or 3 (lost).

Invalid input is rejected with a message. For example, `NEW 4 9 10 1 1` replies with "Use 5–24 rows, 5–30 columns, and a valid number of mines."

## Files

```text
src/minesweeper.hpp    Cell, board, rules, solver and board generation
src/main.cpp           Command handling and board output (WASM entry point, plus a command-line mode)
web/index.html         Page
web/style.css          Styles
web/app.js             Drawing, input, timer and saved stats
web/engine.js/.wasm    Built from src/main.cpp (included so the site can be hosted as-is)
build_wasm.sh          Builds the engine with Emscripten
docs/                  Screenshots used in this README
tests/test_engine.cpp  C++ tests
tests/test_protocol.py Plays full games through the same commands the page sends
```

The page sends commands such as `REVEAL 4 4` or `FLAG 2 7` straight to the WASM engine and gets a JSON reply. All mine placement, counting and reveal logic is in C++.

## Tests

```sh
mkdir -p build
c++ -std=c++17 -O2 -Wall -Wextra tests/test_engine.cpp -o build/test_engine
./build/test_engine
python3 tests/test_protocol.py
```

The tests use the native C++ build. `run.py` is kept only so `test_protocol.py` can compile that build; it is no longer how you play the game.

## AI assistance

Parts of the solver and board generation, the WebAssembly integration and the CSS design were written with help from Claude (Anthropic). These parts are marked in comments at the top of the source files.