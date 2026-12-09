#include <iostream>
#include <unordered_map>

#include "gtest/gtest.h"
#include "../Board.h"
#include "../BoardTopology.h"
#include <stdexcept>

using utility::Random;
using namespace Board;

TEST(CatanGraph, topologyDistinguishesSeaCoastAndLand) {
    BoardTopology topology({{{1, 6}, true}, {{1, 10}, false}, {{3, 4}, true},
                            {{1, 14}, false}});
    const auto& coast = topology.edges().at({1, 8});
    EXPECT_TRUE(coast.allowsRoad);
    EXPECT_TRUE(coast.allowsShip);
    EXPECT_EQ(coast.hexes.size(), 2u);
    const auto& inland = topology.edges().at({2, 5});
    EXPECT_TRUE(inland.allowsRoad);
    EXPECT_FALSE(inland.allowsShip);
    const auto& openSea = topology.edges().at({1, 12});
    EXPECT_FALSE(openSea.allowsRoad);
    EXPECT_TRUE(openSea.allowsShip);
    EXPECT_EQ(openSea.hexes.size(), 2u);
    EXPECT_EQ(topology.neighbors(0).size(), 2u);
    EXPECT_TRUE(topology.vertices().at({0, 8}).touchesLand);
    EXPECT_FALSE(topology.vertices().at({0, 12}).touchesLand);
}

TEST(CatanGraph, topologyRejectsInvalidCoordinates) {
    const std::vector<TerrainHex> duplicate = {{{1, 6}, true}, {{1, 6}, false}};
    const std::vector<TerrainHex> misaligned = {{{1, 6}, true}, {{1, 8}, true}};
    EXPECT_THROW(BoardTopology{duplicate}, std::invalid_argument);
    EXPECT_THROW(BoardTopology{misaligned}, std::invalid_argument);
}

TEST(CatanGraph, ShowGraph) {
    Random random(1589637194);
    Catan board(random, 4);
    for (int i = 0; i < FIELDHEIGHT; i ++) {
        for (int j = 0; j < FIELDWIDTH; j ++) {
            if (board.getFieldCell(i, j) != nullptr) {
                std::cout << "X";
            } else {
                std::cout << '.';
            }
        }
        std::cout << '\n';
    }
    std::cout << '\n';

    std::cout << "Vertexes Graph:\n";
    for (int i = 0; i < FIELDHEIGHT; i ++) {
        for (int j = 0; j < FIELDWIDTH; j ++) {
            if (board.getFieldCell(i, j) != nullptr) {
                std::cout << '(' << i << ", " << j << ") : ";
                int lenV = board.getFieldCell(i, j)->getVertexNum();
                for (int v = 0; v < lenV; v++) {
                    std::cout << '(' << board.getFieldCell(i, j)->getVertex(v).first << ", ";
                    std::cout << board.getFieldCell(i, j)->getVertex(v).second << ") ";
                }
            } else {
                continue;
            }
            std::cout << '\n';
        }
    }
    std::cout << '\n';
    std::cout << "Roads Graph:\n";
    for (int i = 0; i < FIELDHEIGHT; i ++) {
        for (int j = 0; j < FIELDWIDTH; j ++) {
            if (board.getFieldCell(i, j) != nullptr) {
                std::cout << '(' << i << ", " << j << ") : ";
                int lenR = board.getFieldCell(i, j)->getRoadsNum();
                for (int v = 0; v < lenR; v++) {
                    std::cout << '(' << board.getFieldCell(i, j)->getRoad(v).first << ", ";
                    std::cout << board.getFieldCell(i, j)->getRoad(v).second << ") ";
                }
            } else {
                continue;
            }
            std::cout << '\n';
        }
    }

    std::cout << "\nCheck Hexes Vertices\n";
    for (int i = 0; i < HEXESNUM; i++) {
        std::cout << i << ": ";
        int lenV = board.getHex(i)->getVertexNum();
        for (int v = 0; v < lenV; v++) {
            std::cout << '(' << board.getHex(i)->getVertex(v).first << ", ";
            std::cout << board.getHex(i)->getVertex(v).second << ") ";
        }
        std::cout << '\n';
    }

    std::vector<int> ind = {0, 2, 4, 6, 8, 10, 12, 14, 15, 16, 17, 18, 7, 9, 11, 13, 1, 3, 5};
    std::vector<int> step = {2, 6, 11, 15, 18};
    int cnt = 0;

    std::cout << '\n';
    std::cout << "Check Hexes Resources\n";
    for (int i = 0; i < HEXESNUM; i++) {
        if (board.getHex(ind[i])->robbersIsHere()) {
            std::cout << 0 << ' ';
            if (i == step[cnt]) {
                std::cout << '\n';
                cnt++;
            }
            continue;
        }
        std::cout << static_cast<int>(board.getHex(ind[i])->getResource()) << ' ';
        if (i == step[cnt]) {
            std::cout << '\n';
            cnt++;
        }
    }
    std::cout << '\n';
    std::cout << "Check Hexes Num\n";
    cnt = 0;
    for (int i = 0; i < HEXESNUM; i++) {
        std::cout << board.getHex(ind[i])->getNum() << ' ';
        if (i == step[cnt]) {
            std::cout << '\n';
            cnt++;
        }
    }
}
