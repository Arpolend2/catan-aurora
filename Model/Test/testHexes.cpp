#include "gtest/gtest.h"
#include "../Board.h"

#include <algorithm>

using utility::Random;
using namespace Board;

TEST(HexesTest, balancedLayoutSeparatesHighProbabilityNumbers) {
    for (unsigned int seed = 0; seed < 100; ++seed) {
        Random random(seed);
        Catan board(random, 2, true);
        int highNumbers = 0;
        for (int i = 0; i < HEXESNUM; ++i) {
            const auto& first = board.getHex(i);
            if (first->getNum() != 6 && first->getNum() != 8) continue;
            ++highNumbers;
            for (int j = 0; j < i; ++j) {
                const auto& second = board.getHex(j);
                if (second->getNum() != 6 && second->getNum() != 8) continue;
                int sharedVertices = 0;
                for (int a = 0; a < HEXVERTNUM; ++a) {
                    for (int b = 0; b < HEXVERTNUM; ++b) {
                        if (first->getVertex(a) == second->getVertex(b)) ++sharedVertices;
                    }
                }
                ASSERT_LT(sharedVertices, 2);
            }
        }
        ASSERT_EQ(highNumbers, 4);
    }
}

TEST(HexesTest, classicDesertUsesSeaRules) {
    Random random(time(nullptr));
    Catan board(random, 4);
    int seaCount = 0;
    for (int i = 0; i < HEXESNUM; i++) {
        EXPECT_NE(board.getHex(i)->getResource(), Resource::NONE);
        if (isWater(board.getHex(i)->getResource())) ++seaCount;
    }
    ASSERT_EQ(seaCount, 1);
}

TEST(HexesTest, giveResourcesTest) {
    Random random(3);
    Catan board(random, 2);
    board.settle(BuildingType::VILLAGE, 6, 0);
    board.settle(BuildingType::ROAD, 5, 0);
    board.settle(BuildingType::VILLAGE, 6, 18);
    board.settle(BuildingType::ROAD, 6, 19);

    board.changeCurPlayer(PlayerNum::GAMER2);
    board.settle(BuildingType::VILLAGE, 6, 4);
    board.settle(BuildingType::ROAD, 2, 9);
    board.settle(BuildingType::VILLAGE, 4, 16);
    board.settle(BuildingType::ROAD, 5, 16);

    std::vector<Resource> res = {
            Resource::NONE, Resource::WHEAT,
            Resource::WOOL, Resource::CLAY,
            Resource::TREE, Resource::ORE
    };

    for (auto re : res) {
        ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, re), 0);
        ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER2, re), 0);
    }

    int hexNum = 14;
    if (board.getHex(14)->robbersIsHere()) hexNum = 18;

    board.giveResources(board.getHex(hexNum)->getNum());
    //номер первого попавшегося ресурса может не совпадать с тем, что на гексе. Тест: 1589637194(seed)
    ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER2, board.getHex(hexNum)->getResource()), 1);
    ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, board.getHex(hexNum)->getResource()), 1);
}

TEST(HexesTest, setRobbersTest) {
    Random random(3);
    Catan board(random, 2);
    board.settle(BuildingType::VILLAGE, 2, 10);
    board.settle(BuildingType::ROAD, 2, 11);
    board.settle(BuildingType::VILLAGE, 8, 8);
    board.settle(BuildingType::ROAD, 8, 9);

    board.changeCurPlayer(PlayerNum::GAMER2);
    board.settle(BuildingType::VILLAGE, 6, 4);
    board.settle(BuildingType::ROAD, 6, 3);
    board.settle(BuildingType::VILLAGE, 4, 16);
    board.settle(BuildingType::ROAD, 5, 16);

    std::vector<Resource> res = {
            Resource::NONE, Resource::WHEAT,
            Resource::WOOL, Resource::CLAY,
            Resource::TREE, Resource::ORE
    };

    for (auto re : res) {
        ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, re), 0);
        ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER2, re), 0);
    }

    int hexNum = 8;
    if (board.getHex(hexNum)->robbersIsHere()) hexNum = 9;

    board.giveResources(board.getHex(hexNum)->getNum());
    Resource hexRe = board.getHex(hexNum)->getResource();

    ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, hexRe), 1);
    ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER2, hexRe), 0);


    board.changeCurPlayer(PlayerNum::GAMER2);
    Resource re = board.setRobbers(hexNum);
    ASSERT_EQ(board.getRobbersIndx(), hexNum);
    ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, re), 0);
    ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER2, re), 1);
}

TEST(HexesTest, startingResourcesMatchAdjacentHexes) {
    Random random(19);
    Catan board(random, 2);

    int vertexX = -1;
    int vertexY = -1;
    std::vector<int> expected(TERRITORIESNUM + 1, 0);

    for (int tile = 0; tile < HEXESNUM && vertexX < 0; ++tile) {
        const auto& hex = board.getHex(tile);
        for (int corner = 0; corner < HEXVERTNUM && vertexX < 0; ++corner) {
            const auto candidate = hex->getVertex(corner);
            std::vector<int> adjacent(TERRITORIESNUM + 1, 0);
            for (int other = 0; other < HEXESNUM; ++other) {
                const auto& adjacentHex = board.getHex(other);
                if (adjacentHex->robbersIsHere() || isWater(adjacentHex->getResource())) continue;
                for (int adjacentCorner = 0; adjacentCorner < HEXVERTNUM; ++adjacentCorner) {
                    if (adjacentHex->getVertex(adjacentCorner) == candidate) {
                        ++adjacent[static_cast<int>(adjacentHex->getResource())];
                        break;
                    }
                }
            }
            const int total = adjacent[1] + adjacent[2] + adjacent[3] + adjacent[4] + adjacent[5];
            if (total > 0) {
                vertexX = candidate.first;
                vertexY = candidate.second;
                expected = adjacent;
            }
        }
    }

    ASSERT_GE(vertexX, 0);
    std::vector<int> before(TERRITORIESNUM + 1, 0);
    for (int resource = 1; resource <= TERRITORIESNUM; ++resource) {
        before[resource] = board.getPlayerResNum(PlayerNum::GAMER1,
                                                  static_cast<Resource>(resource));
    }

    board.giveStartingResources(vertexX, vertexY);

    for (int resource = 1; resource <= TERRITORIESNUM; ++resource) {
        ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, static_cast<Resource>(resource)),
                  before[resource] + expected[resource]);
    }
}

TEST(HexesTest, upgradingSettlementAddsOneVictoryPoint) {
    Random random(23);
    Catan board(random, 2);
    board.settle(BuildingType::VILLAGE, 8, 6);
    ASSERT_EQ(board.getVictoryPoints()[0], 1);

    board.settle(BuildingType::CITY, 8, 6);
    ASSERT_EQ(board.getVictoryPoints()[0], 2);
}

TEST(HexesTest, harborsOccupyDistinctCoastalEdges) {
    Random random(42);
    Catan board(random, 2);
    const auto& harbors = board.getHarbors();
    ASSERT_EQ(harbors.size(), 9u);
    std::vector<int> types(TERRITORIESNUM + 1, 0);
    std::vector<std::pair<int, int>> usedVertices;
    for (const auto& harbor : harbors) {
        ++types[static_cast<int>(harbor.resource)];
        int adjacentHexes = 0;
        for (int i = 0; i < HEXESNUM; ++i) {
            const auto& hex = board.getHex(i);
            bool first = false;
            bool second = false;
            for (int corner = 0; corner < HEXVERTNUM; ++corner) {
                first |= hex->getVertex(corner) == harbor.first;
                second |= hex->getVertex(corner) == harbor.second;
            }
            if (first && second) ++adjacentHexes;
        }
        ASSERT_GE(adjacentHexes, 1);
        for (const auto& vertex : {harbor.first, harbor.second}) {
            ASSERT_EQ(std::count(usedVertices.begin(), usedVertices.end(), vertex), 0);
            ASSERT_TRUE(board.getFieldCell(vertex.first, vertex.second));
            usedVertices.push_back(vertex);
        }
    }
    ASSERT_EQ(types[0], 4);
    for (int resource = 1; resource <= TERRITORIESNUM; ++resource)
        ASSERT_EQ(types[resource], 1);
}

TEST(HexesTest, harborRatesDependOnOwnershipAndResource) {
    Random random(42);
    Catan board(random, 2);
    const Harbor* generic = nullptr;
    const Harbor* wool = nullptr;
    for (const auto& harbor : board.getHarbors()) {
        if (harbor.resource == Resource::NONE) generic = &harbor;
        if (harbor.resource == Resource::WOOL) wool = &harbor;
    }
    ASSERT_NE(generic, nullptr);
    ASSERT_NE(wool, nullptr);
    ASSERT_EQ(board.tradeRate(PlayerNum::GAMER1, Resource::WOOL), 4);
    board.getFieldCell(generic->first.first, generic->first.second)->setPlayer(PlayerNum::GAMER2);
    ASSERT_EQ(board.tradeRate(PlayerNum::GAMER1, Resource::WOOL), 4);
    ASSERT_EQ(board.tradeRate(PlayerNum::GAMER2, Resource::WOOL), 3);

    auto& vertex = board.getFieldCell(wool->second.first, wool->second.second);
    vertex->setPlayer(PlayerNum::GAMER2);
    vertex->setBuildingType(BuildingType::CITY);
    ASSERT_EQ(board.tradeRate(PlayerNum::GAMER2, Resource::WOOL), 2);
    ASSERT_EQ(board.tradeRate(PlayerNum::GAMER2, Resource::CLAY), 3);
    ASSERT_EQ(board.tradeRate(PlayerNum::GAMER1, Resource::WOOL), 4);
}

TEST(HexesTest, maritimeTradeUsesBestRateAndRejectsInsufficientCards) {
    Random random(42);
    Catan board(random, 2);
    ASSERT_FALSE(board.trade(Resource::WOOL, Resource::ORE));
    ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, Resource::WOOL), 2);
    ASSERT_TRUE(board.trade(Resource::CLAY, Resource::ORE));
    ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, Resource::CLAY), 0);
    ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, Resource::ORE), 1);
    ASSERT_FALSE(board.trade(Resource::TREE, Resource::TREE));

    for (const auto& harbor : board.getHarbors()) {
        if (harbor.resource == Resource::NONE)
            board.getFieldCell(harbor.first.first, harbor.first.second)->setPlayer(PlayerNum::GAMER2);
        if (harbor.resource == Resource::WOOL)
            board.getFieldCell(harbor.first.first, harbor.first.second)->setPlayer(PlayerNum::GAMER1);
    }
    board.changeCurPlayer(PlayerNum::GAMER2);
    ASSERT_TRUE(board.trade(Resource::CLAY, Resource::ORE));
    ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER2, Resource::CLAY), 1);
    board.changeCurPlayer(PlayerNum::GAMER1);
    ASSERT_TRUE(board.trade(Resource::WOOL, Resource::ORE));
    ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, Resource::WOOL), 0);
    ASSERT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, Resource::ORE), 2);
}