#include "gtest/gtest.h"

#include "../Board.h"
#include <sstream>

TEST(Fog, explorationRevealsAndPreservesRoutesAndSave) {
    utility::Random random(42);
    Board::Catan board(random, 2, false, Board::MapLayout::FOG);
    std::vector<Board::TerrainHex> terrain;
    int hidden = 0;
    for (int i = 0; i < board.getHexCount(); ++i) {
        const auto& hex = board.getHex(i);
        const auto corner = hex->getVertex(0);
        terrain.push_back({{corner.first - 1, corner.second - 2},
                           !Board::isWater(hex->getResource()), board.isFog(i)});
        if (board.isFog(i)) {
            ++hidden;
            EXPECT_FALSE(board.moveRobbers(i));
            EXPECT_FALSE(board.movePirate(i));
        }
    }
    ASSERT_GT(hidden, 0);
    const Board::BoardTopology topology(terrain);
    for (const auto& entry : topology.edges()) {
        const auto& edge = entry.second;
        if (!edge.allowsRoad) continue;
        bool nearFog = false;
        for (int i = 0; i < board.getHexCount() && !nearFog; ++i) {
            if (!board.isFog(i)) continue;
            for (int v = 0; v < Board::HEXVERTNUM; ++v)
                if (board.getHex(i)->getVertex(v) == edge.vertices[0] ||
                    board.getHex(i)->getVertex(v) == edge.vertices[1]) nearFog = true;
        }
        if (!nearFog) continue;
        const auto village = edge.vertices[0];
        if (!board.canBuild(Board::BuildingType::VILLAGE, village.first, village.second)) continue;
        board.settle(Board::BuildingType::VILLAGE, village.first, village.second);
        ASSERT_TRUE(board.canBuild(Board::BuildingType::ROAD, entry.first.first, entry.first.second));
        board.settle(Board::BuildingType::ROAD, entry.first.first, entry.first.second);
        const auto discoveries = board.takeDiscoveries();
        ASSERT_FALSE(discoveries.empty());
        for (int r = 1; r <= Board::TERRITORIESNUM; ++r) {
            int expected = 0;
            for (auto resource : discoveries) if (static_cast<int>(resource) == r) ++expected;
            EXPECT_EQ(board.getPlayerResNum(Board::PlayerNum::GAMER1, static_cast<Board::Resource>(r)), expected);
        }
        EXPECT_EQ(board.getFieldCell(entry.first.first, entry.first.second)->getPlayer(), Board::PlayerNum::GAMER1);
        int remaining = 0;
        for (int i = 0; i < board.getHexCount(); ++i) remaining += board.isFog(i);
        EXPECT_LT(remaining, hidden);

        std::stringstream save;
        board.save(save);
        random.save(save);
        utility::Random restoredRandom(42);
        Board::Catan restored(restoredRandom, 2, false, Board::MapLayout::FOG);
        ASSERT_TRUE(restored.load(save));
        ASSERT_TRUE(restoredRandom.load(save));
        for (int i = 0; i < board.getHexCount(); ++i) EXPECT_EQ(board.isFog(i), restored.isFog(i));
        EXPECT_EQ(restored.getFieldCell(entry.first.first, entry.first.second)->getPlayer(), Board::PlayerNum::GAMER1);
        return;
    }

    FAIL() << "No legal starting road reaches the fog";
}

TEST(Fog, hiddenTerrainDoesNotProduceResources) {
        utility::Random random(42);
        Board::Catan board(random, 2, false, Board::MapLayout::FOG);
        for (int i = 0; i < board.getHexCount(); ++i) {
            const auto& hex = board.getHex(i);
            if (!board.isFog(i) || hex->getNum() == 0) continue;
            const auto vertex = hex->getVertex(0);
            board.getFieldCell(vertex.first, vertex.second)->setPlayer(Board::PlayerNum::GAMER1);
            board.giveResources(hex->getNum());
            for (int r = 1; r <= Board::TERRITORIESNUM; ++r)
                EXPECT_EQ(board.getPlayerResNum(Board::PlayerNum::GAMER1, static_cast<Board::Resource>(r)), 0);
            EXPECT_EQ(board.getPendingGold(Board::PlayerNum::GAMER1), 0);
            return;
        }
        FAIL() << "No hidden resource hex";
    }

TEST(Fog, existingVersionOneSavesRemainReadable) {
        utility::Random random(11);
        Board::Catan board(random, 2, false, Board::MapLayout::ISLANDS);
        std::ostringstream saved;
        board.save(saved);
        std::string legacy = saved.str();
        legacy[0] = '1';
        const auto flags = legacy.rfind('\n', legacy.size() - 2);
        const auto count = legacy.rfind('\n', flags - 1);
        legacy.erase(count + 1);
        std::stringstream input(legacy);
        utility::Random restoredRandom(11);
        Board::Catan restored(restoredRandom, 2, false, Board::MapLayout::ISLANDS);
        EXPECT_TRUE(restored.load(input));
    }
