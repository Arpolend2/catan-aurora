#include "gtest/gtest.h"

#include <algorithm>
#include <sstream>
#include "../Board.h"

using namespace Board;

namespace {

BoardTopology topologyFor(const Catan& board) {
    std::vector<TerrainHex> hexes;
    for (int i = 0; i < board.getHexCount(); ++i) {
        const auto& hex = board.getHex(i);
        const auto corner = hex->getVertex(0);
        hexes.push_back({{corner.first - 1, corner.second - 2},
                         !isWater(hex->getResource())});
    }
    return BoardTopology(hexes);
}

bool pirateTouches(const TopologyEdge& edge, int pirate) {
    for (int hex : edge.hexes)
        if (hex == pirate) return true;
    return false;
}

} // namespace

TEST(Maritime, mapsHaveSeaIslandsAndGold) {
    for (auto layout : {MapLayout::ISLANDS, MapLayout::ARCHIPELAGO}) {
        utility::Random random(42);
        Catan board(random, 3, true, layout);
        EXPECT_EQ(board.getFieldHeight(), 19);
        EXPECT_EQ(board.getFieldWidth(), 37);
        EXPECT_EQ(board.getHexCount(), 61);
        EXPECT_EQ(board.getPirateIndex(), -1);
        int gold = 0;
        int land = 0;
        for (int i = 0; i < board.getHexCount(); ++i) {
            const auto resource = board.getHex(i)->getResource();
            if (!isWater(resource)) ++land;
            if (resource == Resource::GOLD) ++gold;
        }
        EXPECT_EQ(gold, 1);
        EXPECT_GT(land, HEXESNUM);
        EXPECT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, Resource::TREE), 0);
    }
}

TEST(Maritime, archipelagoHasFourSeparateIslands) {
    for (unsigned int seed = 0; seed < 100; ++seed) {
        for (bool balanced : {false, true}) {
            utility::Random random(seed);
            Catan board(random, 4, balanced, MapLayout::ARCHIPELAGO);
            const auto topology = topologyFor(board);
            std::vector<bool> visited(board.getHexCount(), false);
            std::vector<int> sizes;
            for (int i = 0; i < board.getHexCount(); ++i) {
                if (visited[i] || isWater(board.getHex(i)->getResource())) continue;
                std::vector<int> pending = {i};
                visited[i] = true;
                int size = 0;
                while (!pending.empty()) {
                    const int current = pending.back();
                    pending.pop_back();
                    ++size;
                    for (int neighbor : topology.neighbors(current)) {
                        if (!visited[neighbor] && !isWater(board.getHex(neighbor)->getResource())) {
                            visited[neighbor] = true;
                            pending.push_back(neighbor);
                        }
                    }
                }
                sizes.push_back(size);
            }
            std::sort(sizes.begin(), sizes.end());
            EXPECT_EQ(sizes, (std::vector<int>{4, 4, 6, 6}));
        }
    }
}

TEST(Maritime, themedMapsPlaceResourcesAndHiddenGold) {
    for (unsigned int seed = 0; seed < 30; ++seed) {
        for (auto layout : {MapLayout::SAHARA, MapLayout::LOST_OASES,
                            MapLayout::PROMISED_LAND, MapLayout::SANNIKOV,
                            MapLayout::HOPE_ISLAND}) {
            for (bool balanced : {false, true}) {
                utility::Random random(seed);
                Catan board(random, 4, balanced, layout);
                int hiddenGold = 0, hiddenLand = 0;
                for (int i = 0; i < board.getHexCount(); ++i) {
                    const auto& hex = board.getHex(i);
                    const auto vertex = hex->getVertex(0);
                    const int r = (vertex.first - 1 - 9) / 2;
                    const int q = (vertex.second - 2 - 18 - 2 * r) / 4;
                    const auto resource = hex->getResource();
                    if (board.isFog(i) && !isWater(resource)) ++hiddenLand;
                    if (board.isFog(i) && resource == Resource::GOLD) {
                        ++hiddenGold;
                        if (layout == MapLayout::PROMISED_LAND) EXPECT_EQ(hex->getNum(), 6);
                        if (layout == MapLayout::SANNIKOV) EXPECT_EQ(r, -4);
                    }
                    if (layout == MapLayout::SAHARA) {
                        if (r >= -2 && r <= 1) EXPECT_EQ(resource, Resource::DESERT);
                        else if (r <= -3)
                            EXPECT_TRUE(resource == Resource::ORE || resource == Resource::CLAY ||
                                        resource == Resource::WHEAT);
                        else EXPECT_TRUE(resource == Resource::TREE || resource == Resource::WOOL);
                    }
                    if (layout == MapLayout::PROMISED_LAND && 2 * q + r <= -5)
                        EXPECT_EQ(resource, Resource::SEA);
                    if (layout == MapLayout::PROMISED_LAND && board.isFog(i))
                        EXPECT_GE(2 * q + r, 4);
                    if (layout == MapLayout::HOPE_ISLAND &&
                        std::max({std::abs(r), std::abs(q), std::abs(r + q)}) == 4)
                        EXPECT_EQ(resource, Resource::SEA);
                }
                if (layout == MapLayout::PROMISED_LAND || layout == MapLayout::SANNIKOV)
                    EXPECT_EQ(hiddenGold, 1);
                if (layout == MapLayout::SANNIKOV) EXPECT_EQ(hiddenLand, 5);
                if (layout == MapLayout::HOPE_ISLAND) {
                    ASSERT_FALSE(board.getHarbors().empty());
                    for (const auto& harbor : board.getHarbors()) {
                        EXPECT_GE(harbor.hexCenter.first, 13);
                        EXPECT_FALSE(board.isHarborVisible(harbor));
                    }
                    const auto harbor = board.getHarbors().front();
                    const auto topology = [&board]() {
                        std::vector<TerrainHex> terrain;
                        for (int i = 0; i < board.getHexCount(); ++i) {
                            const auto& hex = board.getHex(i);
                            const auto vertex = hex->getVertex(0);
                            terrain.push_back({{vertex.first - 1, vertex.second - 2},
                                               !isWater(hex->getResource()), board.isFog(i)});
                        }
                        return BoardTopology(terrain);
                    }();
                    bool foundRoute = false;
                    for (const auto& entry : topology.edges()) {
                        if (!entry.second.allowsShip) continue;
                        for (int index : entry.second.hexes) {
                            const auto vertex = board.getHex(index)->getVertex(0);
                            if (Coordinate{vertex.first - 1, vertex.second - 2} != harbor.hexCenter) continue;
                            board.settle(BuildingType::SHIP, entry.first.first, entry.first.second);
                            foundRoute = true;
                            break;
                        }
                        if (foundRoute) break;
                    }
                    EXPECT_TRUE(foundRoute);
                    EXPECT_TRUE(board.isHarborVisible(harbor));
                }
                std::stringstream save;
                board.save(save);
                utility::Random restoredRandom(seed);
                Catan restored(restoredRandom, 4, balanced, layout);
                EXPECT_TRUE(restored.load(save));
            }
        }
    }
}

TEST(Maritime, legacyPromisedLandCanStillBeRestored) {
    utility::Random oldRandom(123), restoredRandom(123);
    Catan oldBoard(oldRandom, 4, false, MapLayout::PROMISED_LAND, nullptr, true);
    Catan restored(restoredRandom, 4, false, MapLayout::PROMISED_LAND, nullptr, true);
    std::stringstream save;
    oldBoard.save(save);
    ASSERT_TRUE(restored.load(save));
    for (int i = 0; i < oldBoard.getHexCount(); ++i) {
        EXPECT_EQ(oldBoard.getHex(i)->getResource(), restored.getHex(i)->getResource());
        EXPECT_EQ(oldBoard.isFog(i), restored.isFog(i));
    }
}

TEST(Maritime, hopeIslandHasTwoFivesAndTwoNines) {
    for (unsigned int seed = 0; seed < 30; ++seed) {
        for (bool balanced : {false, true}) {
            utility::Random random(seed);
            Catan board(random, 4, balanced, MapLayout::HOPE_ISLAND);
            int fives = 0, nines = 0, tundra = 0;
            for (int i = 0; i < board.getHexCount(); ++i) {
                const auto& hex = board.getHex(i);
                if (hex->getNum() == 5) ++fives;
                if (hex->getNum() == 9) ++nines;
                if (hex->getResource() == Resource::TUNDRA) ++tundra;
                EXPECT_NE(hex->getNum(), 6);
                EXPECT_NE(hex->getNum(), 8);
            }
            EXPECT_EQ(fives, 2);
            EXPECT_EQ(nines, 2);
            EXPECT_EQ(tundra, 20);
        }
    }
}

TEST(Maritime, hopeIslandRestoresPreviousTundraLayout) {
    utility::Random random(42), restoredRandom(42), secondRandom(42);
    Catan board(random, 4, false, MapLayout::HOPE_ISLAND);
    std::stringstream save;
    board.save(save);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(save, line)) lines.push_back(line);
    int replaced = 0;
    for (int i = 0; i < board.getHexCount(); ++i) {
        const auto corner = board.getHex(i)->getVertex(0);
        const Coordinate center{corner.first - 1, corner.second - 2};
        if (center != Coordinate{5, 18} && center != Coordinate{9, 14}) continue;
        std::istringstream hexLine(lines.at(static_cast<size_t>(3 + i)));
        int resource, number, robber;
        ASSERT_TRUE(static_cast<bool>(hexLine >> resource >> number >> robber));
        ASSERT_EQ(robber, 0);
        lines[static_cast<size_t>(3 + i)] = std::to_string(static_cast<int>(Resource::TUNDRA)) + " 0 0";
        ++replaced;
    }
    ASSERT_EQ(replaced, 2);
    std::stringstream oldSave;
    for (const auto& item : lines) oldSave << item << '\n';
    Catan restored(restoredRandom, 4, false, MapLayout::HOPE_ISLAND);
    ASSERT_TRUE(restored.load(oldSave));
    int tundra = 0;
    for (int i = 0; i < restored.getHexCount(); ++i)
        if (restored.getHex(i)->getResource() == Resource::TUNDRA) ++tundra;
    EXPECT_EQ(tundra, 22);
    std::stringstream savedAgain;
    restored.save(savedAgain);
    Catan restoredAgain(secondRandom, 4, false, MapLayout::HOPE_ISLAND);
    ASSERT_TRUE(restoredAgain.load(savedAgain));
    for (int i = 0; i < restored.getHexCount(); ++i)
        EXPECT_EQ(restoredAgain.getHex(i)->getResource(), restored.getHex(i)->getResource());
}

TEST(Maritime, saharaHasTwoSixesAndTwoEights) {
    for (unsigned int seed = 0; seed < 30; ++seed) {
        for (bool balanced : {false, true}) {
            utility::Random random(seed);
            Catan board(random, 4, balanced, MapLayout::SAHARA);
            const auto topology = topologyFor(board);
            int sixes = 0, eights = 0;
            for (int i = 0; i < board.getHexCount(); ++i) {
                const int number = board.getHex(i)->getNum();
                if (number == 6) ++sixes;
                else if (number == 8) ++eights;
                else continue;
                for (int neighbor : topology.neighbors(i)) {
                    EXPECT_NE(board.getHex(neighbor)->getNum(), 6);
                    EXPECT_NE(board.getHex(neighbor)->getNum(), 8);
                }
            }
            EXPECT_EQ(sixes, 2);
            EXPECT_EQ(eights, 2);
        }
    }
}

TEST(Maritime, sannikovHasRedNumbersOnOpenLandAndHiddenIsland) {
    for (unsigned int seed = 0; seed < 30; ++seed) {
        for (bool balanced : {false, true}) {
            utility::Random random(seed);
            Catan board(random, 4, balanced, MapLayout::SANNIKOV);
            const auto topology = topologyFor(board);
            int openSixes = 0, openEights = 0, hiddenEights = 0;
            for (int i = 0; i < board.getHexCount(); ++i) {
                const auto& hex = board.getHex(i);
                const int number = hex->getNum();
                if (number != 6 && number != 8) continue;
                EXPECT_FALSE(isWater(hex->getResource()));
                EXPECT_NE(hex->getResource(), Resource::GOLD);
                if (board.isFog(i)) {
                    EXPECT_EQ(number, 8);
                    ++hiddenEights;
                } else if (number == 6) {
                    ++openSixes;
                } else {
                    ++openEights;
                }
                for (int neighbor : topology.neighbors(i)) {
                    EXPECT_NE(board.getHex(neighbor)->getNum(), 6);
                    EXPECT_NE(board.getHex(neighbor)->getNum(), 8);
                }
            }
            EXPECT_EQ(openSixes, 2);
            EXPECT_EQ(openEights, 1);
            EXPECT_EQ(hiddenEights, 1);
        }
    }
}

TEST(Maritime, promisedLandHasThreeSeparatedRedCoastalNumbers) {
    for (unsigned int seed = 0; seed < 30; ++seed) {
        for (bool balanced : {false, true}) {
            utility::Random random(seed);
            Catan board(random, 4, balanced, MapLayout::PROMISED_LAND);
            const auto topology = topologyFor(board);
            int coastalSixes = 0, coastalEights = 0, goldSixes = 0;
            ASSERT_EQ(board.getHarbors().size(), 6u);
            std::set<int> harborTypes;
            std::set<Coordinate> harborVertices;
            for (const auto& harbor : board.getHarbors()) {
                harborTypes.insert(static_cast<int>(harbor.resource));
                EXPECT_TRUE(harborVertices.insert(harbor.first).second);
                EXPECT_TRUE(harborVertices.insert(harbor.second).second);
                const Coordinate edge{(harbor.first.first + harbor.second.first) / 2,
                                      (harbor.first.second + harbor.second.second) / 2};
                ASSERT_EQ(topology.edges().count(edge), 1u);
                const auto& adjacentHexes = topology.edges().at(edge).hexes;
                EXPECT_TRUE(std::any_of(adjacentHexes.begin(), adjacentHexes.end(), [&](int i) {
                    return board.getHex(i)->getResource() == Resource::SEA && !board.isFog(i);
                }));
            }
            EXPECT_EQ(harborTypes, (std::set<int>{0, 1, 2, 3, 4, 5}));
            for (int i = 0; i < board.getHexCount(); ++i) {
                const auto& hex = board.getHex(i);
                const int number = hex->getNum();
                if (number != 6 && number != 8) continue;
                for (int neighbor : topology.neighbors(i)) {
                    const int other = board.getHex(neighbor)->getNum();
                    EXPECT_NE(other, 6);
                    EXPECT_NE(other, 8);
                }
                if (hex->getResource() == Resource::GOLD) {
                    EXPECT_EQ(number, 6);
                    EXPECT_TRUE(board.isFog(i));
                    ++goldSixes;
                    continue;
                }
                EXPECT_FALSE(board.isFog(i));
                const auto& neighbors = topology.neighbors(i);
                EXPECT_TRUE(std::any_of(neighbors.begin(), neighbors.end(), [&](int neighbor) {
                    return board.getHex(neighbor)->getResource() == Resource::SEA;
                }));
                if (number == 6) ++coastalSixes;
                else ++coastalEights;
            }
            EXPECT_EQ(coastalSixes, 1);
            EXPECT_EQ(coastalEights, 2);
            EXPECT_EQ(goldSixes, 1);
        }
    }
}

TEST(Maritime, promisedLandRestoresFiveHarborSaves) {
    utility::Random random(42), restoredRandom(42), secondRandom(42);
    Catan board(random, 4, false, MapLayout::PROMISED_LAND);
    std::stringstream save;
    board.save(save);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(save, line)) lines.push_back(line);
    const size_t countLine = 3 + board.getHexCount() + 1 + board.getFieldHeight();
    ASSERT_LT(countLine + 1, lines.size());
    ASSERT_EQ(lines[countLine], "6");
    lines[countLine] = "5";
    std::istringstream resources(lines[countLine + 1]);
    std::ostringstream oldResources;
    for (int i = 0, resource; i < 5; ++i) {
        ASSERT_TRUE(static_cast<bool>(resources >> resource));
        oldResources << resource << ' ';
    }
    lines[countLine + 1] = oldResources.str();
    std::stringstream oldSave;
    for (const auto& item : lines) oldSave << item << '\n';
    Catan restored(restoredRandom, 4, false, MapLayout::PROMISED_LAND);
    ASSERT_TRUE(restored.load(oldSave));
    ASSERT_EQ(restored.getHarbors().size(), 5u);
    for (size_t i = 0; i < 5; ++i) {
        EXPECT_EQ(restored.getHarbors()[i].first, board.getHarbors()[i].first);
        EXPECT_EQ(restored.getHarbors()[i].second, board.getHarbors()[i].second);
        EXPECT_EQ(restored.getHarbors()[i].resource, board.getHarbors()[i].resource);
    }
    std::stringstream savedAgain;
    restored.save(savedAgain);
    Catan restoredAgain(secondRandom, 4, false, MapLayout::PROMISED_LAND);
    ASSERT_TRUE(restoredAgain.load(savedAgain));
    EXPECT_EQ(restoredAgain.getHarbors().size(), 5u);
}

TEST(Maritime, startingSettlementsStayOnMainIsland) {
    for (auto layout : {MapLayout::ISLANDS, MapLayout::LARGE_ISLANDS}) {
        utility::Random random(42);
        Catan board(random, 4, false, layout);
        const auto topology = topologyFor(board);
        int mainTargets = 0, remoteTargets = 0;
        for (const auto& entry : topology.vertices()) {
            bool mainLand = false, remoteLand = false;
            for (int i = 0; i < board.getHexCount(); ++i) {
                const auto& hex = board.getHex(i);
                if (isWater(hex->getResource())) continue;
                bool touches = false;
                for (int n = 0; n < HEXVERTNUM; ++n)
                    touches |= hex->getVertex(n) == entry.first;
                if (!touches) continue;
                const auto center = hex->getVertex(0);
                const int r = (center.first - 1 - 9) / 2;
                const int q = (center.second - 2 - 18 - 2 * r) / 4;
                if (std::max({std::abs(r), std::abs(q), std::abs(r + q)}) <= 2) mainLand = true;
                else remoteLand = true;
            }
            if (mainLand) {
                EXPECT_TRUE(board.canBuild(BuildingType::VILLAGE, entry.first.first, entry.first.second));
                ++mainTargets;
            } else if (remoteLand) {
                EXPECT_FALSE(board.canBuild(BuildingType::VILLAGE, entry.first.first, entry.first.second));
                ++remoteTargets;
            }
        }
        EXPECT_GE(mainTargets, 8);
        EXPECT_GT(remoteTargets, 0);
        bool checkedExpansion = false;
        for (const auto& entry : topology.vertices()) {
            if (!entry.second.touchesLand ||
                board.canBuild(BuildingType::VILLAGE, entry.first.first, entry.first.second)) continue;
            for (const auto& edge : entry.second.edges) {
                if (!topology.edges().at(edge).allowsShip) continue;
                board.settle(BuildingType::SHIP, edge.first, edge.second);
                board.gotoNextGamePhase();
                EXPECT_TRUE(board.canBuild(BuildingType::VILLAGE, entry.first.first, entry.first.second));
                checkedExpansion = true;
                break;
            }
            if (checkedExpansion) break;
        }
        EXPECT_TRUE(checkedExpansion);
    }
}

TEST(Maritime, newMapsStartWithRobberOffBoardAndHavePlayableLand) {
    for (unsigned int seed = 0; seed < 30; ++seed) {
        for (auto layout : {MapLayout::LARGE_ISLANDS, MapLayout::DESERTS, MapLayout::GENERATED}) {
            utility::Random random(seed);
            Catan board(random, 4, true, layout);
            int land = 0;
            int robbers = 0;
            for (int i = 0; i < board.getHexCount(); ++i) {
                const auto& hex = board.getHex(i);
                land += !isWater(hex->getResource());
                EXPECT_NE(hex->getResource(), Resource::NONE);
                robbers += hex->robbersIsHere();
            }
            EXPECT_GT(land, HEXESNUM);
            EXPECT_EQ(robbers, 0);
            EXPECT_EQ(board.getRobbersIndx(), -1);
        }
    }
}

TEST(Maritime, saveRestoresBoardAndRandomState) {
    for (auto layout : {MapLayout::CLASSIC, MapLayout::ISLANDS, MapLayout::ARCHIPELAGO,
                        MapLayout::LARGE_ISLANDS, MapLayout::DESERTS, MapLayout::GENERATED}) {
        utility::Random originalRandom(42);
        Catan original(originalRandom, 3, true, layout);
        std::stringstream data;
        original.save(data);
        originalRandom.save(data);

        utility::Random restoredRandom(42);
        Catan restored(restoredRandom, 3, true, layout);
        ASSERT_TRUE(restored.load(data));
        ASSERT_TRUE(restoredRandom.load(data));
        std::stringstream expected;
        std::stringstream actual;
        original.save(expected);
        restored.save(actual);
        originalRandom.save(expected);
        restoredRandom.save(actual);
        EXPECT_EQ(expected.str(), actual.str());
    }
}

TEST(Maritime, robberCanEnterBoardAndKeepItsPositionOnLoad) {
    utility::Random random(42);
    Catan board(random, 2);
    EXPECT_TRUE(board.raiderVictims(false).empty());
    auto land = 0;
    while (land < board.getHexCount() && isWater(board.getHex(land)->getResource()))
        ++land;
    ASSERT_LT(land, board.getHexCount());
    ASSERT_TRUE(board.moveRobbers(land));
    EXPECT_FALSE(board.moveRobbers(land));

    std::stringstream save;
    board.save(save);
    utility::Random otherRandom(42);
    Catan restored(otherRandom, 2);
    ASSERT_TRUE(restored.load(save));
    EXPECT_EQ(restored.getRobbersIndx(), land);
    EXPECT_TRUE(restored.getHex(land)->robbersIsHere());
}

TEST(Maritime, allMapsReplaceDesertWithPlayableSea) {
    for (unsigned int seed = 0; seed < 100; ++seed) {
        for (auto layout : {MapLayout::CLASSIC, MapLayout::ISLANDS, MapLayout::ARCHIPELAGO,
                            MapLayout::LARGE_ISLANDS, MapLayout::DESERTS,
                            MapLayout::GENERATED, MapLayout::FOG}) {
            utility::Random random(seed);
            Catan board(random, 4, true, layout);
            const auto topology = topologyFor(board);
            int sea = -1;
            for (int i = 0; i < board.getHexCount(); ++i) {
                EXPECT_NE(board.getHex(i)->getResource(), Resource::NONE);
                if (!board.isFog(i) && isWater(board.getHex(i)->getResource()))
                    sea = i;
            }
            ASSERT_GE(sea, 0);
            EXPECT_TRUE(board.hasSea());
            EXPECT_FALSE(board.moveRobbers(sea));
            EXPECT_TRUE(board.movePirate(sea));
            for (const auto& harbor : board.getHarbors()) {
                const Coordinate pos{(harbor.first.first + harbor.second.first) / 2,
                                     (harbor.first.second + harbor.second.second) / 2};
                const auto edge = topology.edges().find(pos);
                ASSERT_NE(edge, topology.edges().end());
                EXPECT_TRUE(edge->second.allowsRoad);
                bool hiddenCoast = false;
                for (int index : edge->second.hexes) hiddenCoast |= board.isFog(index);
                EXPECT_TRUE(edge->second.allowsShip || hiddenCoast);
                bool land = false;
                for (int index : edge->second.hexes) {
                    const auto vertex = board.getHex(index)->getVertex(0);
                    if (Coordinate{vertex.first - 1, vertex.second - 2} == harbor.hexCenter &&
                        !isWater(board.getHex(index)->getResource()) && !board.isFog(index))
                        land = true;
                }
                EXPECT_TRUE(land);
            }
        }
    }
}

TEST(Maritime, allGeneratedMapsSeparateRedNumbers) {
    for (unsigned int seed = 0; seed < 30; ++seed) {
        for (auto layout : {MapLayout::CLASSIC, MapLayout::ISLANDS, MapLayout::ARCHIPELAGO,
                            MapLayout::LARGE_ISLANDS, MapLayout::DESERTS, MapLayout::GENERATED,
                            MapLayout::FOG, MapLayout::SAHARA, MapLayout::LOST_OASES,
                            MapLayout::PROMISED_LAND, MapLayout::SANNIKOV, MapLayout::HOPE_ISLAND}) {
          for (bool balanced : {false, true}) {
            utility::Random random(seed);
            Catan board(random, 2, balanced, layout);
            const auto topology = topologyFor(board);
            for (int i = 0; i < board.getHexCount(); ++i) {
                const int number = board.getHex(i)->getNum();
                if (number != 6 && number != 8) continue;
                for (int neighbor : topology.neighbors(i)) {
                    const int other = board.getHex(neighbor)->getNum();
                    EXPECT_TRUE(other != 6 && other != 8);
                }
              }
            }
        }
    }
}

TEST(Maritime, roadAndShipOnlyConnectAtOwnBuilding) {
    utility::Random random(17);
    Catan board(random, 2, false, MapLayout::ISLANDS);
    const auto topology = topologyFor(board);
    board.gotoNextGamePhase();
    for (const auto& entry : topology.vertices()) {
        for (const auto& a : entry.second.edges) {
            const auto& road = topology.edges().at(a);
            if (!road.allowsRoad || road.allowsShip) continue;
            for (const auto& b : entry.second.edges) {
                const auto& ship = topology.edges().at(b);
                if (!ship.allowsShip || pirateTouches(ship, board.getPirateIndex())) continue;
                board.settle(BuildingType::ROAD, a.first, a.second);
                EXPECT_FALSE(board.canBuild(BuildingType::SHIP, b.first, b.second));
                board.settle(BuildingType::VILLAGE, entry.first.first, entry.first.second);
                EXPECT_TRUE(board.canBuild(BuildingType::SHIP, b.first, b.second));
                return;
            }
        }
    }
    FAIL() << "No coast adjacent to inland road";
}

TEST(Maritime, openShipMayMoveOnceAndNewShipCannotMove) {
    utility::Random random(23);
    Catan board(random, 2, false, MapLayout::ARCHIPELAGO);
    const auto topology = topologyFor(board);
    for (const auto& entry : topology.vertices()) {
        if (!entry.second.touchesLand) continue;
        std::vector<Coordinate> seaEdges;
        for (const auto& coordinate : entry.second.edges) {
            const auto& edge = topology.edges().at(coordinate);
            if (edge.allowsShip && !pirateTouches(edge, board.getPirateIndex()))
                seaEdges.push_back(coordinate);
        }
        if (seaEdges.size() < 2) continue;
        board.settle(BuildingType::VILLAGE, entry.first.first, entry.first.second);
        ASSERT_TRUE(board.canBuild(BuildingType::SHIP, seaEdges[0].first, seaEdges[0].second));
        board.settle(BuildingType::SHIP, seaEdges[0].first, seaEdges[0].second);
        board.gotoNextGamePhase();
        EXPECT_FALSE(board.canMoveShip(seaEdges[0].first, seaEdges[0].second));
        board.startTurn();
        ASSERT_TRUE(board.canMoveShip(seaEdges[0].first, seaEdges[0].second));
        ASSERT_TRUE(board.moveShip(seaEdges[0].first, seaEdges[0].second,
                                   seaEdges[1].first, seaEdges[1].second));
        EXPECT_FALSE(board.canMoveShip(seaEdges[1].first, seaEdges[1].second));
        return;
    }
    FAIL() << "No coastal vertex with two sea edges";
}

TEST(Maritime, goldRequiresEachPlayerToChooseResources) {
    utility::Random random(9);
    Catan board(random, 2, false, MapLayout::ISLANDS);
    int gold = -1;
    for (int i = 0; i < board.getHexCount(); ++i)
        if (board.getHex(i)->getResource() == Resource::GOLD) gold = i;
    ASSERT_GE(gold, 0);
    const auto a = board.getHex(gold)->getVertex(0);
    const auto b = board.getHex(gold)->getVertex(3);
    board.settle(BuildingType::VILLAGE, a.first, a.second);
    board.changeCurPlayer(PlayerNum::GAMER2);
    board.settle(BuildingType::VILLAGE, b.first, b.second);
    board.giveStartingResources(b.first, b.second);
    EXPECT_EQ(board.getPendingGold(PlayerNum::GAMER2), 1);
    ASSERT_TRUE(board.chooseGoldResource(PlayerNum::GAMER2, Resource::WHEAT));
    board.settle(BuildingType::CITY, b.first, b.second);
    board.giveResources(board.getHex(gold)->getNum());
    EXPECT_EQ(board.getPendingGold(PlayerNum::GAMER1), 1);
    EXPECT_EQ(board.getPendingGold(PlayerNum::GAMER2), 2);
    EXPECT_FALSE(board.chooseGoldResource(PlayerNum::GAMER1, Resource::SEA));
    ASSERT_TRUE(board.chooseGoldResource(PlayerNum::GAMER1, Resource::ORE));
    EXPECT_EQ(board.getPendingGold(PlayerNum::GAMER1), 0);
    EXPECT_GE(board.getPlayerResNum(PlayerNum::GAMER1, Resource::ORE), 1);
    EXPECT_EQ(board.getPendingGold(PlayerNum::GAMER2), 2);
}

TEST(Maritime, pirateBlocksNearbyShips) {
    utility::Random random(31);
    Catan board(random, 2, false, MapLayout::ISLANDS);
    const auto topology = topologyFor(board);
    for (const auto& entry : topology.edges()) {
        const auto& edge = entry.second;
        if (!edge.allowsShip || !edge.allowsRoad) continue;
        for (int hex : edge.hexes) {
            if (!isWater(board.getHex(hex)->getResource()) || hex == board.getPirateIndex())
                continue;
            const auto v = edge.vertices[0];
            board.settle(BuildingType::VILLAGE, v.first, v.second);
            ASSERT_TRUE(board.canBuild(BuildingType::SHIP, entry.first.first, entry.first.second));
            ASSERT_TRUE(board.movePirate(hex));
            EXPECT_FALSE(board.canBuild(BuildingType::SHIP, entry.first.first, entry.first.second));
            EXPECT_FALSE(board.movePirate(hex));
            ASSERT_TRUE(board.movePirate(-1));
            EXPECT_TRUE(board.canBuild(BuildingType::SHIP, entry.first.first, entry.first.second));
            return;
        }
    }
    FAIL() << "No coastal sea edge";
}

TEST(Maritime, longestRouteIsRecalculatedWhenBlocked) {
    utility::Random random(91);
    Catan board(random, 2, false, MapLayout::ARCHIPELAGO);
    const auto topology = topologyFor(board);
    std::vector<Coordinate> path;
    std::vector<Coordinate> vertices;
    std::set<Coordinate> used;
    const auto find = [&](const auto& self, Coordinate vertex) -> bool {
        if (path.size() == 5) return topology.vertices().at(vertices[2]).touchesLand;
        for (const auto& coordinate : topology.vertices().at(vertex).edges) {
            const auto& edge = topology.edges().at(coordinate);
            if (!edge.allowsShip || pirateTouches(edge, board.getPirateIndex()) || used.count(coordinate))
                continue;
            const auto next = edge.vertices[0] == vertex ? edge.vertices[1] : edge.vertices[0];
            if (std::find(vertices.begin(), vertices.end(), next) != vertices.end()) continue;
            used.insert(coordinate);
            path.push_back(coordinate);
            vertices.push_back(next);
            if (self(self, next)) return true;
            vertices.pop_back();
            path.pop_back();
            used.erase(coordinate);
        }
        return false;
    };
    bool found = false;
    for (const auto& entry : topology.vertices()) {
        vertices = {entry.first};
        if (find(find, entry.first)) { found = true; break; }
    }
    ASSERT_TRUE(found);
    for (const auto& edge : path) board.settle(BuildingType::SHIP, edge.first, edge.second);
    EXPECT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER1);
    EXPECT_EQ(board.getRoadsRecord(), 5);
    board.changeCurPlayer(PlayerNum::GAMER2);
    board.settle(BuildingType::VILLAGE, vertices[2].first, vertices[2].second);
    EXPECT_EQ(board.getRoadsRecordHolder(), PlayerNum::NONE);
}

TEST(Maritime, roadBuildingCardAllowsFreeShips) {
    utility::Random random(13);
    Catan board(random, 2, false, MapLayout::ISLANDS);
    bool resources[6] = {};
    for (int i = 0; i < board.getHexCount(); ++i) {
        const auto& hex = board.getHex(i);
        const int resource = static_cast<int>(hex->getResource());
        if (resource < 1 || resource > TERRITORIESNUM || resources[resource]) continue;
        const auto vertex = hex->getVertex(0);
        board.settle(BuildingType::VILLAGE, vertex.first, vertex.second);
        resources[resource] = true;
    }
    board.gotoNextGamePhase();
    for (int n = 0; n < 100; ++n)
        for (int roll = 2; roll <= 12; ++roll) board.giveResources(roll);
    for (int n = 0; n < 100 &&
         board.getPlayerDevCards(PlayerNum::GAMER1).at(DevelopmentCard::ROAD_BUILDING) == 0; ++n)
        board.buildDevCard();
    ASSERT_GT(board.getPlayerDevCards(PlayerNum::GAMER1).at(DevelopmentCard::ROAD_BUILDING), 0);
    board.playDevCard(DevelopmentCard::ROAD_BUILDING, 0);
    ASSERT_EQ(board.freeRoutesRemaining(), 2);
    const int wood = board.getPlayerResNum(PlayerNum::GAMER1, Resource::TREE);
    const int wool = board.getPlayerResNum(PlayerNum::GAMER1, Resource::WOOL);
    const auto topology = topologyFor(board);
    for (const auto& entry : topology.edges()) {
        if (!board.canBuild(BuildingType::SHIP, entry.first.first, entry.first.second)) continue;
        board.settle(BuildingType::SHIP, entry.first.first, entry.first.second);
        EXPECT_EQ(board.freeRoutesRemaining(), 1);
        EXPECT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, Resource::TREE), wood);
        EXPECT_EQ(board.getPlayerResNum(PlayerNum::GAMER1, Resource::WOOL), wool);
        return;
    }
    FAIL() << "No ship route available";
}

TEST(Maritime, pirateLetsPlayerChooseEligibleVictim) {
    utility::Random random(73);
    Catan board(random, 3, false, MapLayout::ISLANDS);
    const auto topology = topologyFor(board);
    int land = -1;
    for (int i = 0; i < board.getHexCount(); ++i) {
        const auto resource = board.getHex(i)->getResource();
        if (resource >= Resource::WOOL && resource <= Resource::WHEAT) { land = i; break; }
    }
    ASSERT_GE(land, 0);
    const auto resourceVertex = board.getHex(land)->getVertex(0);
    for (auto player : {PlayerNum::GAMER2, PlayerNum::GAMER3}) {
        board.changeCurPlayer(player);
        board.giveStartingResources(resourceVertex.first, resourceVertex.second);
    }
    for (int sea = 0; sea < board.getHexCount(); ++sea) {
        if (!isWater(board.getHex(sea)->getResource()) || sea == board.getPirateIndex()) continue;
        std::vector<Coordinate> edges;
        for (const auto& entry : topology.edges())
            if (std::find(entry.second.hexes.begin(), entry.second.hexes.end(), sea) != entry.second.hexes.end())
                edges.push_back(entry.first);
        if (edges.size() < 2) continue;
        board.changeCurPlayer(PlayerNum::GAMER2);
        board.settle(BuildingType::SHIP, edges[0].first, edges[0].second);
        board.changeCurPlayer(PlayerNum::GAMER3);
        board.settle(BuildingType::SHIP, edges[1].first, edges[1].second);
        board.changeCurPlayer(PlayerNum::GAMER1);
        ASSERT_TRUE(board.movePirate(sea));
        const auto victims = board.raiderVictims(true);
        ASSERT_EQ(victims.size(), 2u);
        EXPECT_EQ(victims[0], PlayerNum::GAMER2);
        EXPECT_EQ(victims[1], PlayerNum::GAMER3);
        EXPECT_EQ(board.stealFrom(PlayerNum::GAMER1, true), Resource::NONE);
        const auto stolen = board.stealFrom(PlayerNum::GAMER3, true);
        EXPECT_TRUE(stolen != Resource::NONE);
        EXPECT_GE(board.getPlayerResNum(PlayerNum::GAMER1, stolen), 1);
        return;
    }
    FAIL() << "No sea hex";
}
