#pragma once
#include <algorithm>
#include <chrono>
#include <iterator>
#include <random>
#include <string>
#include <vector>

// Meadow Mines engine: board, rules, recursive reveal, mine placement, logic solver and hints.
// AI assistance: parts of the solver (deduce/canSolve) and the board-generation retry loop
// were written with help from Claude (Anthropic).

struct Cell {
    bool isMine = false;
    bool isRevealed = false;
    bool isFlagged = false;
    int adjacentMines = 0;
};

struct Constraint {
    std::vector<int> cells; 
    int mines = 0;   
    int clue = -1;
};

struct Deduction {
    std::vector<int> safe;
    std::vector<int> mines;
    std::vector<int> clues;
    std::string reason;
    bool contradiction = false;
};

class Minesweeper {
public:
    int rows = 9, cols = 9, mineCount = 10;
    
    int status = 0, revealedCount = 0, flagCount = 0, attempts = 0;
    int exploded = -1;
    bool noGuess = true;
    std::vector<std::vector<Cell>> grid;
    std::mt19937 rng{1};
    std::string message = "Choose any square. Your first reveal is safe.";
    std::vector<int> hintCells, hintClues;
    std::string hintKind;

    bool newGame(int r, int c, int m, bool logicOnly, unsigned seed) {
        
        if (r < 5 || r > 24 || c < 5 || c > 30 || m < 1 ||
            m > r * c / 3 || m > r * c - 9) {
            message = "Use 5–24 rows, 5–30 columns, and a valid number of mines.";
            return false;
        }
        rows = r; cols = c; mineCount = m; noGuess = logicOnly;
        rng.seed(seed); status = 0; revealedCount = flagCount = attempts = 0;
        exploded = -1;
        grid.assign(rows, std::vector<Cell>(cols));
        clearHint(); message = "Choose any square. Your first reveal is safe.";
        return true;
    }

    bool inside(int r, int c) const {
        return r >= 0 && r < rows && c >= 0 && c < cols;
    }
    std::vector<int> neighbours(int id) const {
        std::vector<int> result;
        int r = id / cols, c = id % cols;
        for (int dr = -1; dr <= 1; ++dr)
            for (int dc = -1; dc <= 1; ++dc)
                if ((dr || dc) && inside(r + dr, c + dc))
                    result.push_back((r + dr) * cols + c + dc);
        std::sort(result.begin(), result.end());
        return result;
    }
    Cell& at(int id) { return grid[id / cols][id % cols]; }
    const Cell& at(int id) const { return grid[id / cols][id % cols]; }

    void revealCell(int r, int c) {
        if (!inside(r, c)) return;
        Cell& cell = grid[r][c];
        if (cell.isRevealed || cell.isFlagged || cell.isMine) return;
        cell.isRevealed = true;
        ++revealedCount;
        if (cell.adjacentMines != 0) return;
        for (int dr = -1; dr <= 1; ++dr)
            for (int dc = -1; dc <= 1; ++dc)
                if (dr || dc) revealCell(r + dr, c + dc);
    }

    void placeMines(int first) {
        grid.assign(rows, std::vector<Cell>(cols));
        std::vector<int> choices;
        for (int id = 0; id < rows * cols; ++id) {
            int dr = id / cols - first / cols;
            int dc = id % cols - first % cols;
            if (dr < -1 || dr > 1 || dc < -1 || dc > 1)
                choices.push_back(id);
        }
        std::shuffle(choices.begin(), choices.end(), rng);
        for (int i = 0; i < mineCount; ++i) at(choices[i]).isMine = true;
        for (int id = 0; id < rows * cols; ++id)
            for (int neighbour : neighbours(id))
                if (at(neighbour).isMine) ++at(id).adjacentMines;
    }

    Deduction deduce(const std::vector<int>& knowledge) const {
        std::vector<Constraint> constraints;
        for (int id = 0; id < rows * cols; ++id) {
            if (knowledge[id] != 0) continue;
            Constraint rule;
            rule.mines = at(id).adjacentMines; rule.clue = id;
            for (int next : neighbours(id)) {
                if (knowledge[next] == 1) --rule.mines;
                else if (knowledge[next] == -1) rule.cells.push_back(next);
            }
            if (rule.mines < 0 || rule.mines > int(rule.cells.size())) {
                Deduction bad; bad.contradiction = true; return bad;
            }
            if (!rule.cells.empty()) constraints.push_back(rule);
        }
        Constraint global; global.mines = mineCount;
        for (int id = 0; id < rows * cols; ++id) {
            if (knowledge[id] == 1) --global.mines;
            else if (knowledge[id] == -1) global.cells.push_back(id);
        }
        if (global.mines < 0 || global.mines > int(global.cells.size())) {
            Deduction bad; bad.contradiction = true; return bad;
        }
        if (!global.cells.empty()) constraints.push_back(global);
        for (const Constraint& rule : constraints) {
            Deduction result;
            if (rule.mines == 0) {
                result.safe = rule.cells;
                result.reason = rule.clue < 0 ?
                    "All mines are accounted for. The remaining squares are safe." :
                    "This number already has all its mines flagged. Its other neighbours are safe.";
            } else if (rule.mines == int(rule.cells.size())) {
                result.mines = rule.cells;
                result.reason = rule.clue < 0 ?
                    "The remaining mine count equals the covered squares. They are all mines." :
                    "This number needs as many mines as it has covered neighbours. Those neighbours are mines.";
            } else continue;
            if (rule.clue >= 0) result.clues.push_back(rule.clue);
            return result;
        }
        for (const Constraint& a : constraints) {
            if (a.clue < 0) continue;
            for (const Constraint& b : constraints) {
                if (b.clue < 0 || a.cells.size() >= b.cells.size()) continue;
                if (!std::includes(b.cells.begin(), b.cells.end(),
                                   a.cells.begin(), a.cells.end())) continue;
                std::vector<int> difference;
                std::set_difference(b.cells.begin(), b.cells.end(),
                                    a.cells.begin(), a.cells.end(),
                                    std::back_inserter(difference));
                int remaining = b.mines - a.mines;
                if (remaining < 0 || remaining > int(difference.size())) {
                    Deduction bad; bad.contradiction = true; return bad;
                }
                Deduction result;
                if (remaining == 0) result.safe = difference;
                else if (remaining == int(difference.size())) result.mines = difference;
                else continue;
                result.clues = {a.clue, b.clue};
                result.reason = "Compare the two outlined numbers: subtract their shared squares and mine counts. The highlighted extra squares are ";
                result.reason += result.safe.empty() ? "mines." : "safe.";
                return result;
            }
        }
        return {};
    }

    void solverReveal(int id, std::vector<int>& knowledge) const {
        if (knowledge[id] != -1) return;
        knowledge[id] = 0;
        if (at(id).adjacentMines != 0) return;
        for (int next : neighbours(id)) solverReveal(next, knowledge);
    }

    bool canSolve(int first) const {
        std::vector<int> knowledge(rows * cols, -1);
        solverReveal(first, knowledge);
        for (int step = 0; step < rows * cols; ++step) {
            int revealed = int(std::count(knowledge.begin(), knowledge.end(), 0));
            if (revealed == rows * cols - mineCount) return true;
            Deduction move = deduce(knowledge);
            if (move.contradiction || (move.safe.empty() && move.mines.empty())) return false;
            for (int id : move.mines) knowledge[id] = 1;
            for (int id : move.safe) {
                if (at(id).isMine) return false;
                solverReveal(id, knowledge);
            }
        }
        return false;
    }

    bool generate(int first) {
        std::vector<bool> flags(rows * cols);
        for (int id = 0; id < rows * cols; ++id) flags[id] = at(id).isFlagged;
        auto start = std::chrono::steady_clock::now();
        for (attempts = 1; attempts <= 4000; ++attempts) {
            placeMines(first);
            if (!noGuess || canSolve(first)) {
                for (int id = 0; id < rows * cols; ++id) at(id).isFlagged = flags[id];
                status = 1;
                return true;
            }
            if (std::chrono::steady_clock::now() - start > std::chrono::seconds(8)) break;
        }
        grid.assign(rows, std::vector<Cell>(cols));
        for (int id = 0; id < rows * cols; ++id) at(id).isFlagged = flags[id];
        message = "Couldn't generate a logic-only board in time. Try again or lower the mine count.";
        return false;
    }

    void clearHint() { hintCells.clear(); hintClues.clear(); hintKind.clear(); }
    void checkWin() {
        if (revealedCount != rows * cols - mineCount) return;
        status = 2; message = "You win! All safe squares are open.";
        for (int id = 0; id < rows * cols; ++id) if (at(id).isMine) at(id).isFlagged = true;
        flagCount = mineCount;
    }
    void reveal(int r, int c) {
        clearHint();
        if (!inside(r,c) || status >= 2 || grid[r][c].isFlagged) return;
        int id = r * cols + c;
        if (status == 0 && !generate(id)) return;
        if (at(id).isRevealed) return;
        if (at(id).isMine) {
            status = 3; exploded = id;
            message = "Game over. You hit a mine."; return;
        }
        revealCell(r, c);
        message = noGuess ? "This board can be solved without guessing." :
                            "Classic mode: your first reveal is safe, but you may need to guess later.";
        checkWin();
    }
    void flag(int r, int c) {
        clearHint();
        if (!inside(r,c) || status >= 2 || grid[r][c].isRevealed) return;
        Cell& cell = grid[r][c];
        cell.isFlagged = !cell.isFlagged;
        flagCount += cell.isFlagged ? 1 : -1;
    }
    void hint() {
        clearHint();
        if (status == 0) { message = "Choose any square first. The opening is always safe."; return; }
        if (status >= 2) return;
        std::vector<int> knowledge(rows * cols, -1);
        for (int id = 0; id < rows * cols; ++id) {
            if (at(id).isRevealed) knowledge[id] = 0;
            else if (at(id).isFlagged) knowledge[id] = 1;
        }
        Deduction move = deduce(knowledge);
        if (move.contradiction) {
            message = "Your flags conflict with the visible numbers. Recheck them before using a hint."; return;
        }
        if (move.safe.empty() && move.mines.empty()) {
            message = "No move follows from these simple rules right now. Recheck your flags; in classic mode, a guess may be needed.";
            return;
        }
        hintKind = move.safe.empty() ? "mine" : "safe";
        hintCells = move.safe.empty() ? move.mines : move.safe;
        hintClues = move.clues;
        message = move.reason + " Hints assume your existing flags are correct.";
    }
};
