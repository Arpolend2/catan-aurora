#ifndef _BOARDS_H_
#define _BOARDS_H_

#include <vector>
#include <array>
#include <unordered_map>
#include <memory>
#include <set>
#include <string>
#include <random.h>
#include <iosfwd>
#include "BoardTopology.h"

namespace Board {

constexpr int TERRITORIESNUM = 5;
using TradeAmounts = std::array<int, TERRITORIESNUM>;
constexpr int FIELDHEIGHT = 11;
constexpr int FIELDWIDTH = 21;
constexpr int HEXESNUM = 19;
constexpr int HEXVERTNUM = 6;
constexpr int RANDOM_FOG_RESOURCE = 8;

enum class PlayerNum {
    NONE,
    GAMER1,
    GAMER2,
    GAMER3,
    GAMER4
};

enum class Resource {
    NONE,
    WOOL, //овцы
    ORE,
    CLAY, //глина
    TREE,
    WHEAT, //пшеница
    SEA,
    GOLD,
    DESERT = 9,
    TUNDRA,
    ORIGINAL_DESERT
};

inline bool isWater(Resource resource) {
    return resource == Resource::SEA || resource == Resource::DESERT ||
           resource == Resource::TUNDRA || resource == Resource::ORIGINAL_DESERT;
}

inline bool isWater(int resource) {
    return isWater(static_cast<Resource>(resource));
}

struct Harbor {
    std::pair<int, int> first;
    std::pair<int, int> second;
    std::pair<int, int> hexCenter;
    Resource resource;
};

enum class DevelopmentCard {
    NONE,
    KNIGHT,
    VICTORY_POINT,
    ROAD_BUILDING,
    MONOPOLY,
    INVENTION
};

enum class BuildingType {
    NONE,
    VILLAGE,
    CITY,
    ROAD,
    DevCard,
    SHIP
};

enum class MapLayout { CLASSIC, ISLANDS, ARCHIPELAGO, LARGE_ISLANDS, DESERTS, GENERATED, CUSTOM, FOG,
                       SAHARA, LOST_OASES, PROMISED_LAND, SANNIKOV, HOPE_ISLAND };

struct CustomMap {
    std::vector<utility::cellInfo> tiles;
    std::vector<Harbor> harbors;
};

struct ScoreBreakdown {
    int villages = 0;
    int cities = 0;
    int victoryCards = 0;
    int longestRoute = 0;
    int largestArmy = 0;
};

std::vector<Coordinate> customMapCenters();
bool validateCustomMap(const CustomMap& map, std::string* error = nullptr);
bool separatedCustomRedNumbers(const CustomMap& map);

class Cell {
public:
    explicit Cell(BuildingType type);

    PlayerNum getPlayer() const;
    void setPlayer(PlayerNum new_player);

    size_t getVertexNum() const;
    size_t getRoadsNum() const;
    std::pair<int, int> getRoad(int i) const;
    std::pair<int, int> getVertex(int i) const;
    BuildingType getType() const;
    void setBuildingType(BuildingType type);

    bool marked = false;

protected:
    friend class Catan;

    BuildingType type = BuildingType::NONE;
    PlayerNum player = PlayerNum::NONE;
    std::vector<std::pair<int, int>> vertexes;
    std::vector<std::pair<int, int>> roads;
};

class Vertex : public Cell {
public:
    Vertex(int x, int y, bool direction);

};

class Road : public Cell {
public:
    Road(int x, int y, bool is_horizontal, bool is_even);

};

class Hexagon : public Cell {
public:
    Hexagon(int x, int y, int resource, int number);

    void moveRobbers();
    Resource getResource() const;
    int getNum() const;
    bool robbersIsHere() const;

private:
    friend class Catan;
    Resource re;
    int num;
    bool robbers;
};

class Player {
public:
    Player(PlayerNum id);

    void giveResource(Resource re, int num);
    void getResource(Resource re, int num);
    void giveVictoryPoints(int vp);
    void decrVictoryPoints(int vp);
    void giveDevCard(DevelopmentCard dev_card);
    void incrArmy();
    void delDevCard(DevelopmentCard dev_card);

    int getVictoryPoints() const;
    int getKnightsNum() const;
    int getResourceNum(Resource re) const;
    auto& getResources() const;
    auto& getDevCards() const;

    int checkResourceNum(Resource re);

private:
    friend class Catan;
    PlayerNum id;
    int victory_points = 0;
    int knights = 0;
    mutable std::unordered_map<Resource, int> cards;
    mutable std::unordered_map<DevelopmentCard, int> dev_cards;
};

class Catan {
public:
    Catan(utility::Random& ran, int gamersNum_, bool balanced = false,
          MapLayout layout = MapLayout::CLASSIC, const CustomMap* customMap = nullptr,
          bool legacyPromisedLand = false, bool legacyHopeIsland = false);

    void settle(BuildingType s, int x, int y);
    void giveResources(int cubes_num);
    void giveStartingResources(int vertex_x, int vertex_y);
    Resource setRobbers(int hex_num);
    bool moveRobbers(int hex_num);

    bool trade(Resource re_for_trade, Resource need_re);
    bool canOfferTrade(const TradeAmounts& amounts) const;
    bool canTrade(const TradeAmounts& amounts, PlayerNum partner = PlayerNum::NONE) const;
    bool trade(const TradeAmounts& amounts, PlayerNum partner = PlayerNum::NONE);
    int tradeRate(PlayerNum player, Resource resource) const;
    const std::vector<Harbor>& getHarbors() const;
    bool isHarborVisible(const Harbor& harbor) const;

    DevelopmentCard buildDevCard();
    void playDevCard(DevelopmentCard card, int extraData);

    bool canBuild(BuildingType mod, int x, int y) const;
    bool checkCards(BuildingType building);

    int getPlayerResNum(PlayerNum playerID, Resource re) const;
    const std::unordered_map<Resource, int>& getPlayerResources(PlayerNum playerID) const;
    const std::unordered_map<DevelopmentCard, int>& getPlayerDevCards(PlayerNum playerID) const;
    std::vector<int> getVictoryPoints() const;
    ScoreBreakdown getScoreBreakdown(PlayerNum player) const;
    const std::unique_ptr<Cell>& getFieldCell(int x, int y) const;
    const std::unique_ptr<Hexagon>& getHex(int indx) const;
    int getRobbersIndx() const;
    int getHexCount() const;
    int getFieldHeight() const;
    int getFieldWidth() const;
    std::vector<Resource> routeTerrain(int x, int y) const;
    bool hasSea() const;
    bool isFog(int hex) const;
    std::vector<Resource> takeDiscoveries();
    bool canMoveShip(int x, int y) const;
    bool canMoveShipTo(int fromX, int fromY, int toX, int toY);
    bool moveShip(int fromX, int fromY, int toX, int toY);
    void startTurn();
    int getPirateIndex() const;
    bool movePirate(int hex);
    bool playKnightPirate(int hex);
    bool playKnightRobbers(int hex);
    std::vector<PlayerNum> raiderVictims(bool pirate) const;
    Resource stealFrom(PlayerNum victim, bool pirate);
    bool discardResource(PlayerNum player, Resource resource);
    int freeRoutesRemaining() const;
    void finishFreeRoutes();
    int getPendingGold(PlayerNum player) const;
    bool chooseGoldResource(PlayerNum player, Resource resource);

    void changeCurPlayer(PlayerNum new_player);

    int getRoadsRecord() const;
    PlayerNum getRoadsRecordHolder() const;

    void gotoNextGamePhase();
    bool isFinished();
    void save(std::ostream& out) const;
    bool load(std::istream& in);

private:
    std::vector<std::vector<std::unique_ptr<Cell>>> field;
    std::vector<std::unique_ptr<Hexagon>> hexes;
    std::vector<Harbor> harbors;
    mutable std::unordered_map<PlayerNum, std::unique_ptr<Player>> players;
    int robbers_hex = -1;
    PlayerNum cur_player = PlayerNum::NONE;
    int gamersNum = 0;
    bool is_beginning = true;
    MapLayout layout_;
    bool legacy_promised_land_;
    bool legacy_hope_island_;
    std::unique_ptr<BoardTopology> topology_;
    std::vector<bool> fog_;
    std::vector<bool> random_fog_;
    std::vector<Resource> discoveries_;
    std::pair<int, int> last_setup_village_ = {-1, -1};
    int pirate_hex_ = -1;
    int free_routes_ = 0;
    bool ship_moved_ = false;
    std::set<Coordinate> new_ships_;
    std::unordered_map<PlayerNum, int> pending_gold_;

    PlayerNum last_roads_record_holder = PlayerNum::NONE;
    int roads_record = 4;
    PlayerNum last_knights_record_holder = PlayerNum::NONE;
    int knights_record = 2;

    std::vector<PlayerNum> playersIDs = {
            PlayerNum::NONE, PlayerNum::GAMER1,
            PlayerNum::GAMER2, PlayerNum::GAMER3,
            PlayerNum::GAMER4
    };

    void setKnightRecord(int new_record);
    void awardKnight();
    void balanceNumbers();
    bool hasAdjacentRedNumbers() const;
    void separateRandomFogNumbers();
    void createMaritimeBoard(const CustomMap* customMap);
    void updateTopology();
    void discoverAtRoute(int x, int y);
    bool seaEdgeBlocked(int x, int y) const;
    bool canBuildMaritime(BuildingType mod, int x, int y) const;

    int findRoadsRecord(const std::unique_ptr<Cell>& v);
    void setRoadsRecord(int new_record);
    void updateRoadsRecord();
    const std::unique_ptr<Cell>& getStart(const std::unique_ptr<Cell>& v, int x, int y, int dir);
    void clearMarks();

    utility::Random& random;
};

} // namespace Board

#endif
