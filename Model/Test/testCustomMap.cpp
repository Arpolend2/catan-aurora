#include "gtest/gtest.h"

#include "../Board.h"
#include <algorithm>
#include <sstream>
#include <stdexcept>

namespace {

Board::CustomMap generatedMap() {
    utility::Random random(42);
    Board::Catan board(random, 4, false, Board::MapLayout::GENERATED);
    Board::CustomMap map;
    for (int i = 0; i < board.getHexCount(); ++i)
        map.tiles.push_back({static_cast<int>(board.getHex(i)->getResource()), board.getHex(i)->getNum()});
    return map;
}

Board::Harbor coastalHarbor(const Board::CustomMap& map) {
    const auto centers = Board::customMapCenters();
    std::vector<Board::TerrainHex> terrain;
    for (size_t i = 0; i < centers.size(); ++i)
        terrain.push_back({centers[i], !Board::isWater(map.tiles[i].resource)});
    Board::BoardTopology topology(terrain);
    for (const auto& entry : topology.edges()) {
        const auto& edge = entry.second;
        if (!edge.allowsRoad || !edge.allowsShip) continue;
        for (const int index : edge.hexes)
            if (terrain[index].land)
                return {edge.vertices[0], edge.vertices[1], centers[index], Board::Resource::TREE};
    }
    throw std::logic_error("No coastal edge");
}

} // namespace

TEST(CustomMap, validatesTerrainAndCoastalHarbors) {
    auto map = generatedMap();
    map.harbors.push_back(coastalHarbor(map));
    ASSERT_TRUE(Board::validateCustomMap(map));

    auto invalid = map;
    invalid.tiles[0] = {static_cast<int>(Board::Resource::NONE), 0};
    EXPECT_FALSE(Board::validateCustomMap(invalid));
    invalid = map;
    invalid.tiles[0].number = 7;
    EXPECT_FALSE(Board::validateCustomMap(invalid));
    invalid = map;
    invalid.harbors.push_back(invalid.harbors.front());
    EXPECT_FALSE(Board::validateCustomMap(invalid));
    invalid = map;
    for (auto& tile : invalid.tiles) tile = {static_cast<int>(Board::Resource::SEA), 0};
    EXPECT_FALSE(Board::validateCustomMap(invalid));
}

TEST(CustomMap, boardUsesEditedTerrainAndPreservesItInSave) {
    auto map = generatedMap();
    map.harbors.push_back(coastalHarbor(map));
    utility::Random random(20);
    Board::Catan board(random, 4, false, Board::MapLayout::CUSTOM, &map);
    for (int i = 0; i < board.getHexCount(); ++i) {
        EXPECT_EQ(static_cast<int>(board.getHex(i)->getResource()), map.tiles[i].resource);
        EXPECT_EQ(board.getHex(i)->getNum(), map.tiles[i].number);
    }
    ASSERT_EQ(board.getHarbors().size(), 1u);
    EXPECT_EQ(board.getHarbors()[0].first, map.harbors[0].first);
    EXPECT_EQ(board.getHarbors()[0].resource, Board::Resource::TREE);

    std::stringstream save;
    board.save(save);
    random.save(save);
    utility::Random restoredRandom(20);
    Board::Catan restored(restoredRandom, 4, false, Board::MapLayout::CUSTOM, &map);
    ASSERT_TRUE(restored.load(save));
    ASSERT_TRUE(restoredRandom.load(save));
    std::stringstream actual, expected;
    board.save(expected);
    random.save(expected);
    restored.save(actual);
    restoredRandom.save(actual);
    EXPECT_EQ(actual.str(), expected.str());
}

TEST(CustomMap, mixedWaterTerrainUsesShipRulesAndSurvivesSaving) {
    auto map = generatedMap();
    const auto centers = Board::customMapCenters();
    std::vector<Board::TerrainHex> terrain;
    for (size_t i = 0; i < centers.size(); ++i)
        terrain.push_back({centers[i], !Board::isWater(map.tiles[i].resource)});
    Board::BoardTopology topology(terrain);
    Board::Coordinate position;
    bool found = false;
    for (const auto& entry : topology.edges()) {
        const auto& edge = entry.second;
        if (edge.hexes.size() != 2 || terrain[edge.hexes[0]].land || terrain[edge.hexes[1]].land) continue;
        map.tiles[edge.hexes[0]] = {static_cast<int>(Board::Resource::DESERT), 0};
        map.tiles[edge.hexes[1]] = {static_cast<int>(Board::Resource::TUNDRA), 0};
        position = edge.position;
        found = true;
        break;
    }
    ASSERT_TRUE(found);
    ASSERT_TRUE(Board::validateCustomMap(map));
    utility::Random random(42);
    Board::Catan board(random, 4, false, Board::MapLayout::CUSTOM, &map);
    const auto types = board.routeTerrain(position.first, position.second);
    ASSERT_EQ(types.size(), 2u);
    EXPECT_NE(std::find(types.begin(), types.end(), Board::Resource::DESERT), types.end());
    EXPECT_NE(std::find(types.begin(), types.end(), Board::Resource::TUNDRA), types.end());
    for (int i = 0; i < board.getHexCount(); ++i) {
        if (board.getHex(i)->getResource() != Board::Resource::DESERT &&
            board.getHex(i)->getResource() != Board::Resource::TUNDRA) continue;
        EXPECT_FALSE(board.moveRobbers(i));
        EXPECT_TRUE(board.movePirate(i));
    }
    std::stringstream save;
    board.save(save);
    utility::Random restoredRandom(42);
    Board::Catan restored(restoredRandom, 4, false, Board::MapLayout::CUSTOM, &map);
    ASSERT_TRUE(restored.load(save));
    EXPECT_EQ(restored.routeTerrain(position.first, position.second), types);
}

TEST(CustomMap, randomFogIsHiddenAndSurvivesLoadingWithAnotherSeed) {
    utility::Random templateRandom(42);
    Board::Catan templateBoard(templateRandom, 4, false, Board::MapLayout::FOG);
    Board::CustomMap map;
    for (int i = 0; i < templateBoard.getHexCount(); ++i) {
        const auto& hex = templateBoard.getHex(i);
        map.tiles.push_back(templateBoard.isFog(i)
            ? utility::cellInfo{Board::RANDOM_FOG_RESOURCE, 0}
            : utility::cellInfo{static_cast<int>(hex->getResource()), hex->getNum()});
    }
    ASSERT_TRUE(Board::validateCustomMap(map));
    std::set<int> generatedResources;
    for (int seed = 0; seed < 32; ++seed) {
        utility::Random random(seed);
        Board::Catan board(random, 4, false, Board::MapLayout::CUSTOM, &map);
        for (int i = 0; i < board.getHexCount(); ++i) {
            const bool hidden = map.tiles[i].resource == Board::RANDOM_FOG_RESOURCE;
            EXPECT_EQ(board.isFog(i), hidden);
            if (!hidden) continue;
            EXPECT_FALSE(board.moveRobbers(i));
            EXPECT_FALSE(board.movePirate(i));
            EXPECT_LE(static_cast<int>(board.getHex(i)->getResource()), static_cast<int>(Board::Resource::GOLD));
        }
        EXPECT_EQ(board.getRobbersIndx(), -1);
        generatedResources.insert(static_cast<int>(board.getHex(0)->getResource()));
        std::stringstream save;
        board.save(save);
        utility::Random otherRandom(seed + 100);
        Board::Catan restored(otherRandom, 4, false, Board::MapLayout::CUSTOM, &map);
        ASSERT_TRUE(restored.load(save));
        std::ostringstream actual, expected;
        restored.save(actual);
        board.save(expected);
        EXPECT_EQ(actual.str(), expected.str());
    }
    EXPECT_GT(generatedResources.size(), 1u);
    map.tiles[0].number = 6;
    EXPECT_FALSE(Board::validateCustomMap(map));
    for (auto& tile : map.tiles) tile = {Board::RANDOM_FOG_RESOURCE, 0};
    EXPECT_FALSE(Board::validateCustomMap(map));
}
