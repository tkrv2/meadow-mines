#include "../src/minesweeper.hpp"
#include <cassert>
#include <iostream>

void validate(const Minesweeper& game, int first) {
    int mines = 0;
    for (int id = 0; id < game.rows * game.cols; ++id) {
        mines += game.at(id).isMine;
        int adjacent = 0;
        for (int next : game.neighbours(id)) adjacent += game.at(next).isMine;
        assert(adjacent == game.at(id).adjacentMines);
    }
    assert(mines == game.mineCount);
    assert(!game.at(first).isMine);
    assert(game.at(first).adjacentMines == 0);
    assert(game.canSolve(first));
}
int main() {
    Minesweeper game;
    assert(game.newGame(9,9,10,true,1));
    assert(!game.newGame(4,9,10,true,1));
    assert(!game.newGame(9,31,10,true,1));
    assert(!game.newGame(9,9,70,true,1));
    game.flag(0,0); assert(game.flagCount == 1);
    game.reveal(0,0); assert(game.status == 0);
    game.flag(0,0); assert(game.flagCount == 0);
    game.reveal(-1,0); assert(game.status == 0);
    game.reveal(4,4); assert(game.status == 1 || game.status == 2);
    assert(game.revealedCount >= 9);
    validate(game,40);
    auto knowledge = std::vector<int>(81,-1);
    for (int i=0;i<81;++i) if (game.at(i).isRevealed) knowledge[i]=0;
    for (int step=0;step<81 && game.status==1;++step) {
        auto deduction=game.deduce(knowledge);
        assert(!deduction.contradiction);
        assert(!deduction.safe.empty() || !deduction.mines.empty());
        for (int id:deduction.mines) {
            assert(game.at(id).isMine); knowledge[id]=1;
            game.flag(id/game.cols,id%game.cols);
        }
        for (int id:deduction.safe) {
            assert(!game.at(id).isMine); game.reveal(id/game.cols,id%game.cols);
        }
        for (int i=0;i<81;++i) if (game.at(i).isRevealed) knowledge[i]=0;
    }
    assert(game.status==2); assert(game.flagCount==10);
    assert(game.revealedCount==71);
    game.reveal(0,0); assert(game.status==2);
    std::cout << "PASS: dimensions, flags, safe opening, adjacency, recursion, hints and full logic-only win\n";
    game.newGame(9,9,10,true,2); game.reveal(0,0);
    int mine=-1;
    for (int id=0;id<81;++id) if(game.at(id).isMine){mine=id;break;}
    game.reveal(mine/9,mine%9); assert(game.status==3); assert(game.exploded==mine);
    int before=game.flagCount; game.flag(8,8); assert(game.flagCount==before);
    std::cout << "PASS: loss state and locked input after game over\n";
    for (auto dimensions : {std::vector<int>{9,9,10}, {16,16,40}, {16,30,99}, {5,5,8}, {12,12,24}}) {
        auto started=std::chrono::steady_clock::now();
        int total=0;
        for (unsigned seed=1;seed<=12;++seed) {
            game.newGame(dimensions[0],dimensions[1],dimensions[2],true,seed);
            int first = seed%3==0 ? 0 : seed%3==1 ? (game.rows/2)*game.cols+game.cols/2 : game.rows*game.cols-1;
            game.reveal(first/game.cols,first%game.cols);
            assert(game.status==1 || game.status==2);
            validate(game,first); total+=game.attempts;
        }
        auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-started).count();
        std::cout << "PASS: 12 seeds, " << dimensions[0] << 'x' << dimensions[1]
                  << ", " << dimensions[2] << " mines, " << total << " candidate boards, " << ms << " ms\n";
    }
    game.newGame(5,5,4,true,7);
    game.at(0).adjacentMines=1; game.at(1).adjacentMines=1;
    std::vector<int> overlap(25,-1); overlap[0]=overlap[1]=0;
    auto subset=game.deduce(overlap);
    assert((subset.safe==std::vector<int>{2,7}));
    game.at(1).adjacentMines=3;
    subset=game.deduce(overlap);
    assert((subset.mines==std::vector<int>{2,7}));
    overlap[5]=overlap[6]=1;
    assert(game.deduce(overlap).contradiction);
    std::cout << "PASS: subset-safe, subset-mine and contradictory-flag deductions\n";
    game.newGame(9,9,10,false,99); game.reveal(4,4);
    assert(game.attempts==1); assert(game.at(40).adjacentMines==0);
    std::cout << "PASS: classic mode uses a single random board\n";
}
