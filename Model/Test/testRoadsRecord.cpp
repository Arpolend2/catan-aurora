#include "gtest/gtest.h"
#include "../Board.h"
#include <sstream>

using utility::Random;
using namespace Board;

TEST(ScoreBreakdown, buildings_cards_and_save) {
    Random random(42);
    Catan board(random, 2);
    auto& resources = const_cast<std::unordered_map<Resource, int>&>(
        board.getPlayerResources(PlayerNum::GAMER1));
    for (int r = 1; r <= TERRITORIESNUM; ++r) resources[static_cast<Resource>(r)] = 50;
    board.settle(BuildingType::VILLAGE, 0, 4);
    board.settle(BuildingType::VILLAGE, 6, 8);
    board.settle(BuildingType::CITY, 0, 4);
    auto& cards = const_cast<std::unordered_map<DevelopmentCard, int>&>(
        board.getPlayerDevCards(PlayerNum::GAMER1));
    cards[DevelopmentCard::VICTORY_POINT] = 2;
    board.playDevCard(DevelopmentCard::VICTORY_POINT, 0);
    const auto score = board.getScoreBreakdown(PlayerNum::GAMER1);
    EXPECT_EQ(score.villages, 1);
    EXPECT_EQ(score.cities, 1);
    EXPECT_EQ(score.victoryCards, 1);
    EXPECT_EQ(score.longestRoute, 0);
    EXPECT_EQ(score.largestArmy, 0);
    EXPECT_EQ(board.getVictoryPoints()[0], 4);

    std::stringstream saved;
    board.save(saved);
    Catan restored(random, 2);
    ASSERT_TRUE(restored.load(saved));
    const auto loaded = restored.getScoreBreakdown(PlayerNum::GAMER1);
    EXPECT_EQ(loaded.villages, score.villages);
    EXPECT_EQ(loaded.cities, score.cities);
    EXPECT_EQ(loaded.victoryCards, score.victoryCards);
}

TEST(ScoreBreakdown, army_award_transfer) {
    Random random(42);
    Catan board(random, 2);
    for (const auto player : {PlayerNum::GAMER1, PlayerNum::GAMER2}) {
        board.changeCurPlayer(player);
        auto& cards = const_cast<std::unordered_map<DevelopmentCard, int>&>(
            board.getPlayerDevCards(player));
        const int knights = player == PlayerNum::GAMER1 ? 3 : 4;
        cards[DevelopmentCard::KNIGHT] = knights;
        for (int i = 0; i < knights; ++i) {
            int target = (board.getRobbersIndx() + 1) % board.getHexCount();
            while (isWater(board.getHex(target)->getResource()))
                target = (target + 1) % board.getHexCount();
            board.playDevCard(DevelopmentCard::KNIGHT, target);
        }
        const auto score = board.getScoreBreakdown(player);
        EXPECT_EQ(score.largestArmy, 2);
        EXPECT_EQ(score.victoryCards, 0);
    }
    EXPECT_EQ(board.getScoreBreakdown(PlayerNum::GAMER1).largestArmy, 0);
    EXPECT_EQ(board.getScoreBreakdown(PlayerNum::GAMER1).victoryCards, 0);
}

TEST(RoadsRecord, simple_case) {
    Random random(time(nullptr));
    Catan board(random, 2);
    board.settle(BuildingType::VILLAGE, 0, 4);
    board.settle(BuildingType::ROAD, 1, 4);
    board.settle(BuildingType::ROAD, 2, 5);
    board.settle(BuildingType::ROAD, 2, 7);
    board.settle(BuildingType::ROAD, 2, 9);
    board.settle(BuildingType::ROAD, 3, 10);
    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER1);
    ASSERT_EQ(board.getRoadsRecord(), 5);
    const auto score = board.getScoreBreakdown(PlayerNum::GAMER1);
    EXPECT_EQ(score.villages, 1);
    EXPECT_EQ(score.longestRoute, 2);
    EXPECT_EQ(score.victoryCards, 0);
}

TEST(RoadsRecord, record_race) {
    Random random(time(nullptr));
    Catan board(random, 2);
    board.settle(BuildingType::VILLAGE, 0, 4);
    board.settle(BuildingType::ROAD, 1, 4);
    board.settle(BuildingType::ROAD, 2, 5);
    board.settle(BuildingType::ROAD, 2, 7);
    board.settle(BuildingType::ROAD, 2, 9);
    board.settle(BuildingType::ROAD, 3, 10);

    board.changeCurPlayer(PlayerNum::GAMER2);
    board.settle(BuildingType::VILLAGE, 6, 8);
    board.settle(BuildingType::ROAD, 6, 9);
    board.settle(BuildingType::ROAD, 6, 11);
    board.settle(BuildingType::ROAD, 5, 12);
    board.settle(BuildingType::ROAD, 4, 13);
    board.settle(BuildingType::ROAD, 4, 15);
    board.settle(BuildingType::ROAD, 5, 16);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER2);
    ASSERT_EQ(board.getRoadsRecord(), 6);
}

TEST(RoadsRecord, enemy_village) {
    Random random(time(nullptr));
    Catan board(random, 2);
    board.settle(BuildingType::VILLAGE, 4, 2);
    board.settle(BuildingType::ROAD, 4, 3);
    board.settle(BuildingType::ROAD, 4, 5);

    board.changeCurPlayer(PlayerNum::GAMER2);
    board.settle(BuildingType::VILLAGE, 4, 6);

    board.changeCurPlayer(PlayerNum::GAMER1);
    board.settle(BuildingType::ROAD, 4, 7);
    board.settle(BuildingType::ROAD, 4, 8);
    board.settle(BuildingType::ROAD, 4, 9);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::NONE);
}

TEST(RoadsRecord, from_rules) {
    Random random(time(nullptr));
    Catan board(random, 2);
    board.settle(BuildingType::VILLAGE, 4, 2);
    board.settle(BuildingType::ROAD, 4, 1);
    board.settle(BuildingType::ROAD, 4, 3);
    board.settle(BuildingType::ROAD, 5, 4);
    board.settle(BuildingType::ROAD, 6, 5);
    board.settle(BuildingType::ROAD, 6, 7);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER1);
    ASSERT_EQ(board.getRoadsRecord(), 5);

    board.changeCurPlayer(PlayerNum::GAMER2);
    board.settle(BuildingType::VILLAGE, 6, 8);
    board.settle(BuildingType::ROAD, 6, 9);
    board.settle(BuildingType::ROAD, 6, 11);
    board.settle(BuildingType::VILLAGE, 6, 12);
    board.settle(BuildingType::ROAD, 6, 13);
    board.settle(BuildingType::ROAD, 6, 15);
    board.settle(BuildingType::ROAD, 5, 12);
    board.settle(BuildingType::ROAD, 4, 13);
    board.settle(BuildingType::ROAD, 4, 15);
    // board.settle(BuildingType::ROAD, 5, 16); так получаем цикл и ответ уже 8
    board.settle(BuildingType::ROAD, 4, 17);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER2);
    ASSERT_EQ(board.getRoadsRecord(), 6);
}

TEST(RoadsRecord, branches) {
    Random random(time(nullptr));
    Catan board(random, 2);

    board.settle(BuildingType::VILLAGE, 4, 10);
    board.settle(BuildingType::ROAD, 4, 9);
    board.settle(BuildingType::ROAD, 4, 7);
    board.settle(BuildingType::ROAD, 5, 8);
    board.settle(BuildingType::ROAD, 3, 10);
    board.settle(BuildingType::ROAD, 4, 11);
    board.settle(BuildingType::ROAD, 4, 13);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::NONE);
}

TEST(RoadsRecord, fork) {
    Random random(time(nullptr));
    Catan board(random, 2);

    board.settle(BuildingType::VILLAGE, 2, 10);
    board.settle(BuildingType::ROAD, 3, 10);
    board.settle(BuildingType::ROAD, 4, 9);
    board.settle(BuildingType::ROAD, 4, 7);
    board.settle(BuildingType::ROAD, 4, 5);
    board.settle(BuildingType::ROAD, 4, 11);
    board.settle(BuildingType::ROAD, 4, 13);
    board.settle(BuildingType::ROAD, 4, 15);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER1);
    ASSERT_EQ(board.getRoadsRecord(), 6);
}

TEST(RoadsRecord, cycle_level0) {
    Random random(time(nullptr));
    Catan board(random, 2);
    board.settle(BuildingType::VILLAGE, 6 ,8);
    board.settle(BuildingType::ROAD, 6, 9);
    board.settle(BuildingType::ROAD, 6, 7);
    board.settle(BuildingType::ROAD, 7, 6);
    board.settle(BuildingType::ROAD, 7, 10);
    board.settle(BuildingType::ROAD, 8, 7);
    board.settle(BuildingType::ROAD, 8, 9);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER1);
    ASSERT_EQ(board.getRoadsRecord(), 5);
}

TEST(RoadsRecord, cycle_level1) {
    Random random(time(nullptr));
    Catan board(random, 2);

    board.settle(BuildingType::VILLAGE, 6 ,4);
    board.settle(BuildingType::ROAD, 6, 5);
    board.settle(BuildingType::ROAD, 6, 7);
    board.settle(BuildingType::ROAD, 6, 9);
    board.settle(BuildingType::ROAD, 6, 11);
    board.settle(BuildingType::ROAD, 7, 6);
    board.settle(BuildingType::ROAD, 7, 10);
    board.settle(BuildingType::ROAD, 8, 7);
    board.settle(BuildingType::ROAD, 8, 9);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER1);
    ASSERT_EQ(board.getRoadsRecord(), 6);
}

TEST(RoadsRecord, cycle_level2) {
    Random random(time(nullptr));
    Catan board(random, 2);

    board.settle(BuildingType::VILLAGE, 6 ,8);
    board.settle(BuildingType::ROAD, 6, 7);
    board.settle(BuildingType::ROAD, 6, 9);
    board.settle(BuildingType::ROAD, 6, 5);
    board.settle(BuildingType::ROAD, 6, 11);
    board.settle(BuildingType::ROAD, 7, 6);
    board.settle(BuildingType::ROAD, 7, 10);
    board.settle(BuildingType::ROAD, 8, 7);
    board.settle(BuildingType::ROAD, 8, 9);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER1);
    ASSERT_EQ(board.getRoadsRecord(), 6);
}

TEST(RoadsRecord, cycle_level3_boss) {
    Random random(time(nullptr));
    Catan board(random, 2);
    board.settle(BuildingType::VILLAGE, 4 ,8);
    board.settle(BuildingType::ROAD, 4, 7);
    board.settle(BuildingType::ROAD, 4, 9);
    board.settle(BuildingType::ROAD, 4, 5);
    board.settle(BuildingType::ROAD, 4, 11);
    board.settle(BuildingType::ROAD, 3, 6);
    board.settle(BuildingType::ROAD, 3, 10);
    board.settle(BuildingType::ROAD, 2, 7);
    board.settle(BuildingType::ROAD, 2, 9);

    board.settle(BuildingType::ROAD, 5, 8);
    board.settle(BuildingType::ROAD, 5, 4);
    board.settle(BuildingType::ROAD, 5, 12);

    board.settle(BuildingType::ROAD, 6, 7);
    board.settle(BuildingType::ROAD, 6, 9);
    board.settle(BuildingType::ROAD, 6, 5);
    board.settle(BuildingType::ROAD, 6, 11);
    board.settle(BuildingType::ROAD, 7, 6);
    board.settle(BuildingType::ROAD, 7, 10);
    board.settle(BuildingType::ROAD, 8, 7);
    board.settle(BuildingType::ROAD, 8, 9);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER1);
    ASSERT_EQ(board.getRoadsRecord(), 15);
}
TEST(RoadsRecord, cycle_level_death1) {
    Random random(time(nullptr));
    Catan board(random, 2);
    board.settle(BuildingType::VILLAGE, 4 ,8);
    board.settle(BuildingType::ROAD, 5, 8);
    board.settle(BuildingType::ROAD, 6, 9);
    board.settle(BuildingType::ROAD, 6, 11);

    board.settle(BuildingType::ROAD, 5, 12);

    board.settle(BuildingType::ROAD, 4, 9);
    board.settle(BuildingType::ROAD, 4, 11);
    board.settle(BuildingType::ROAD, 4, 13);
    board.settle(BuildingType::ROAD, 4, 15);

    board.settle(BuildingType::ROAD, 5, 16);
    board.settle(BuildingType::ROAD, 6, 13);
    board.settle(BuildingType::ROAD, 6, 15);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER1);
    ASSERT_EQ(board.getRoadsRecord(), 8);
}

TEST(RoadsRecord, cycle_level_death2) {
    Random random(time(nullptr));
    Catan board(random, 2);
    board.settle(BuildingType::VILLAGE, 4 ,8);
    board.settle(BuildingType::ROAD, 5, 8);
    board.settle(BuildingType::ROAD, 6, 9);
    board.settle(BuildingType::ROAD, 6, 11);
    board.settle(BuildingType::ROAD, 5, 12);
    board.settle(BuildingType::ROAD, 4, 9);
    board.settle(BuildingType::ROAD, 4, 11);
    board.settle(BuildingType::ROAD, 4, 13);
    board.settle(BuildingType::ROAD, 4, 15);

    board.settle(BuildingType::ROAD, 5, 16);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER1);
    ASSERT_EQ(board.getRoadsRecord(), 8);
}

TEST(RoadsRecord, dynamic) {
    Random random(time(nullptr));
    Catan board(random, 2);

    board.settle(BuildingType::VILLAGE, 0, 4);
    board.settle(BuildingType::ROAD, 1, 4);
    board.settle(BuildingType::ROAD, 2, 5);
    board.settle(BuildingType::ROAD, 2, 7);
    board.settle(BuildingType::ROAD, 2, 9);
    board.settle(BuildingType::ROAD, 3, 10);

    board.changeCurPlayer(PlayerNum::GAMER2);
    board.settle(BuildingType::VILLAGE, 4, 10);
    board.settle(BuildingType::ROAD, 4, 9);
    board.settle(BuildingType::ROAD, 4, 7);
    board.settle(BuildingType::ROAD, 4, 5);
    board.settle(BuildingType::ROAD, 4, 3);
    board.settle(BuildingType::ROAD, 4, 11);
    board.settle(BuildingType::ROAD, 4, 13);

    ASSERT_EQ(board.getRoadsRecordHolder(), PlayerNum::GAMER2);
    ASSERT_EQ(board.getRoadsRecord(), 6);
}
