#include "minesweeper.hpp"
#include <iostream>
#include <sstream>

// Command handling (NEW / REVEAL / FLAG / HINT) and JSON output.
// The #ifdef __EMSCRIPTEN__ block is the WebAssembly entry point; it was written with help
// from Claude (Anthropic). Without Emscripten the file builds as a normal command-line program.

std::string quoted(const std::string& text) {
    std::string result = "\"";
    for (char ch : text) {
        if (ch == '"' || ch == '\\') result += '\\';
        if (ch == '\n') result += "\\n";
        else result += ch;
    }
    return result + '"';
}
void list(const std::vector<int>& values) {
    std::cout << '[';
    for (unsigned i = 0; i < values.size(); ++i) {
        if (i) std::cout << ',';
        std::cout << values[i];
    }
    std::cout << ']';
}
void printState(const Minesweeper& game) {
    std::cout << "{\"rows\":" << game.rows << ",\"cols\":" << game.cols
              << ",\"mines\":" << game.mineCount << ",\"flags\":" << game.flagCount
              << ",\"revealed\":" << game.revealedCount << ",\"status\":" << game.status
              << ",\"noGuess\":" << (game.noGuess ? "true" : "false")
              << ",\"attempts\":" << game.attempts
              << ",\"message\":" << quoted(game.message)
              << ",\"hintKind\":" << quoted(game.hintKind) << ",\"hintCells\":";
    list(game.hintCells); std::cout << ",\"hintClues\":"; list(game.hintClues);
    std::cout << ",\"cells\":[";

    for (int id = 0; id < game.rows * game.cols; ++id) {
        const Cell& cell = game.at(id);
        int value = -1; 
        if (cell.isFlagged) value = -2;
        if (cell.isRevealed) value = cell.adjacentMines;
        if (game.status == 3) {
            if (cell.isMine) value = id == game.exploded ? -4 : -3;
            else if (cell.isFlagged) value = -5; 
        }
        if (id) std::cout << ',';
        std::cout << value;
    }
    std::cout << "]}" << std::endl;
}
Minesweeper game;

void handle(const std::string& line) {
    std::istringstream input(line);
    std::string command; input >> command;
    if (command == "NEW") {
        int rows, cols, mines, mode; unsigned seed;
        if (input >> rows >> cols >> mines >> mode >> seed)
            game.newGame(rows, cols, mines, mode != 0, seed);
        else game.message = "Invalid NEW command.";
    } else if (command == "REVEAL" || command == "FLAG") {
        int r, c;
        if (input >> r >> c) {
            if (command == "REVEAL") game.reveal(r,c);
            else game.flag(r,c);
        }
    } else if (command == "HINT") game.hint();
    printState(game);
}

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
extern "C" EMSCRIPTEN_KEEPALIVE const char* run(const char* line) {
    static bool started = false;
    static std::string out;
    if (!started) { game.newGame(9, 9, 10, true, 1); started = true; }
    std::ostringstream buffer;
    std::streambuf* old = std::cout.rdbuf(buffer.rdbuf());
    handle(line);
    std::cout.rdbuf(old);
    out = buffer.str();
    return out.c_str();
}
#else
int main() {
    game.newGame(9, 9, 10, true, 1);
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.rfind("QUIT", 0) == 0) break;
        handle(line);
    }
}
#endif
