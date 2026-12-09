#include <algorithm>
#include <ctime>
#include <memory>
#include <limits>
#include <stdexcept>
#include <istream>
#include <ostream>
#include <string>
#include "Board.h"
#include "BoardTopology.h"

namespace Board {

#define cell(x, y) field[x][y]
#define getPlayerCardNum(card) players[cur_player]->checkResourceNum(card)

static bool check(int x, int y) {
    return !(x < 0 || y < 0 || x >= FIELDHEIGHT || y >= FIELDWIDTH  ||
          ((x < 2 || x > 8) && (y < 4 || y > 16)) ||
          ((x < 4 || x > 6) && (y < 2 || y > 18)));
}

std::vector<Coordinate> customMapCenters() {
    std::vector<Coordinate> centers;
    for (int r = -4; r <= 4; ++r)
        for (int q = -4; q <= 4; ++q)
            if (std::abs(r + q) <= 4)
                centers.push_back({9 + 2 * r, 18 + 4 * q + 2 * r});
    return centers;
}

bool validateCustomMap(const CustomMap& map, std::string* error) {
    const auto fail = [error](const char* reason) {
        if (error) *error = reason;
        return false;
    };
    const auto centers = customMapCenters();
    if (map.tiles.size() != centers.size()) return fail("Неверное количество клеток.");
    std::vector<TerrainHex> terrain;
    for (size_t i = 0; i < centers.size(); ++i) {
        const auto tile = map.tiles[i];
        if (tile.resource <= static_cast<int>(Resource::NONE) ||
            tile.resource > static_cast<int>(Resource::ORIGINAL_DESERT))
            return fail("Неизвестный тип местности.");
        const bool hidden = tile.resource == RANDOM_FOG_RESOURCE;
        const bool empty = isWater(tile.resource) || hidden;
        if ((empty && tile.number != 0) ||
            (!empty && (tile.number < 2 || tile.number > 12 || tile.number == 7)))
            return fail("Укажите допустимое число для каждой ресурсной клетки.");
        terrain.push_back({centers[i], !isWater(tile.resource), hidden});
    }
    const BoardTopology topology(terrain);
    std::set<Coordinate> unavailable;
    int startingPositions = 0;
    for (const auto& entry : topology.vertices()) {
        if (!entry.second.touchesLand || unavailable.count(entry.first)) continue;
        ++startingPositions;
        unavailable.insert(entry.first);
        for (const auto& edge : entry.second.edges) {
            const auto& endpoints = topology.edges().at(edge).vertices;
            unavailable.insert(endpoints[0]);
            unavailable.insert(endpoints[1]);
        }
    }
    if (startingPositions < 8) return fail("Недостаточно места для начальных поселений четырёх игроков.");
    std::set<Coordinate> occupiedVertices;
    for (const auto& harbor : map.harbors) {
        const auto type = static_cast<int>(harbor.resource);
        if (type < 0 || type > TERRITORIESNUM) return fail("Неизвестный тип гавани.");
        const Coordinate edgePos = {(harbor.first.first + harbor.second.first) / 2,
                                    (harbor.first.second + harbor.second.second) / 2};
        const auto found = topology.edges().find(edgePos);
        if (found == topology.edges().end()) return fail("Гавань должна находиться на побережье.");
        const auto& edge = found->second;
        const auto a = std::min(harbor.first, harbor.second);
        const auto b = std::max(harbor.first, harbor.second);
        if (!edge.allowsRoad || !edge.allowsShip || edge.vertices[0] != a || edge.vertices[1] != b ||
            !occupiedVertices.insert(a).second || !occupiedVertices.insert(b).second)
            return fail("Гавани должны находиться на разных участках побережья.");
        bool landHex = false;
        for (int index : edge.hexes)
            if (terrain[index].land && !terrain[index].hidden &&
                terrain[index].center == harbor.hexCenter) landHex = true;
        if (!landHex) return fail("Гавань должна примыкать к суше.");
    }
    return true;
}

bool separatedCustomRedNumbers(const CustomMap& map) {
    const auto centers = customMapCenters();
    if (map.tiles.size() != centers.size()) return false;
    std::vector<TerrainHex> terrain;
    for (const auto& center : centers) terrain.push_back({center, true});
    const BoardTopology topology(terrain);
    for (size_t i = 0; i < map.tiles.size(); ++i) {
        const int number = map.tiles[i].number;
        if (number != 6 && number != 8) continue;
        for (int neighbor : topology.neighbors(static_cast<int>(i))) {
            const int other = map.tiles[static_cast<size_t>(neighbor)].number;
            if (other == 6 || other == 8) return false;
        }
    }
    return true;
}

//===============Player===================

Player::Player(PlayerNum id) : id(id), victory_points(0) {
    cards[Resource::WOOL] = 2;
    cards[Resource::ORE] = 0;
    cards[Resource::CLAY] = 4;
    cards[Resource::TREE] = 4;
    cards[Resource::WHEAT] = 2;

    dev_cards[DevelopmentCard::KNIGHT] = 0;
    dev_cards[DevelopmentCard::ROAD_BUILDING] = 0;
    dev_cards[DevelopmentCard::VICTORY_POINT] = 0;
    dev_cards[DevelopmentCard::MONOPOLY] = 0;
    dev_cards[DevelopmentCard::INVENTION] = 0;
}

void Player::giveResource(Resource re, int num) {
    cards[re] += num;
}

void Player::getResource(Resource re, int num) {
    cards[re] -= num;
}

int Player::checkResourceNum(Resource re) {
    return cards[re];
}

int Player::getVictoryPoints() const {
    return victory_points;
}

void Player::giveVictoryPoints(int vp) {
    victory_points += vp;
}

void Player::decrVictoryPoints(int vp) {
    victory_points -= vp;
}

int Player::getKnightsNum() const {
    return knights;
}

void Player::incrArmy() {
    knights++;
}

void Player::giveDevCard(DevelopmentCard dev_card) {
    cards[Resource::WHEAT]--;
    cards[Resource::WOOL]--;
    cards[Resource::ORE]--;
    dev_cards[dev_card]++;
}

void Player::delDevCard(DevelopmentCard dev_card) {
    dev_cards[dev_card]--;
}

int Player::getResourceNum(Resource re) const {
    return cards[re];
}

auto& Player::getResources() const {
    return cards;
}

auto& Player::getDevCards() const {
    return dev_cards;
}

//==============Cell==================

Cell::Cell(BuildingType type) : type(type) {}

PlayerNum Cell::getPlayer() const {
    return player;
}

BuildingType Cell::getType() const {
    return type;
}

void Cell::setBuildingType(BuildingType t) {
    type = t;
}

void Cell::setPlayer(PlayerNum new_player) {
    player = new_player;
}

size_t Cell::getVertexNum() const {
    return vertexes.size();
}

size_t Cell::getRoadsNum() const {
    return roads.size();
}

std::pair<int, int> Cell::getRoad(int i) const {
    return roads[i];
}

std::pair<int, int> Cell::getVertex(int i) const {
    return vertexes[i];
}

//================Vertex==================

Vertex::Vertex(int x, int y, bool direction) : Cell(BuildingType::VILLAGE) {
    if (direction) {
        if (check(x - 2, y)) {
            vertexes.emplace_back(x - 2, y);
        }
        if (check(x - 1, y)) {
            roads.emplace_back(x - 1, y);
        }
    } else {
        if (check(x + 2, y)) {
            vertexes.emplace_back(x + 2, y);
        }
        if (check(x + 1, y)) {
            roads.emplace_back(x + 1, y);
        }
    }
    if (check(x, y + 2)) {
        vertexes.emplace_back(x, y + 2);
    }
    if (check(x, y - 2)) {
        vertexes.emplace_back(x, y - 2);
    }
    if (check(x, y + 1)) {
        roads.emplace_back(x, y + 1);
    }
    if (check(x, y - 1)) {
        roads.emplace_back(x, y - 1);
    }
}

//===============Road=================

Road::Road(int x, int y, bool is_horizontal, bool is_even) : Cell(BuildingType::ROAD) {
    if (is_horizontal) {
        vertexes.emplace_back(x, y - 1);
        vertexes.emplace_back(x, y + 1);
        if (check(x, y + 2)) {
            roads.emplace_back(x, y + 2);
        }
        if (check(x, y - 2)) {
            roads.emplace_back(x, y - 2);
        }
        if (is_even) {
            if (check(x + 1, y + 1)) {
                roads.emplace_back(x + 1, y + 1);
            }
            if (check(x - 1, y - 1)) {
                roads.emplace_back(x - 1, y - 1);
            }
        } else {
            if (check(x - 1, y + 1)) {
                roads.emplace_back(x - 1, y + 1);
            }
            if (check(x + 1, y - 1)) {
                roads.emplace_back(x + 1, y - 1);
            }
        }
    } else {
        vertexes.emplace_back(x + 1, y);
        vertexes.emplace_back(x - 1, y);
        if (check(x - 1, y + 1)) {
            roads.emplace_back(x - 1, y + 1);
        }
        if (check(x + 1, y - 1)) {
            roads.emplace_back(x + 1, y - 1);
        }
        if (check(x + 1, y + 1)) {
            roads.emplace_back(x + 1, y + 1);
        }
        if (check(x - 1, y - 1)) {
            roads.emplace_back(x - 1, y - 1);
        }
    }
}

//================Hexagon==================

Hexagon::Hexagon(int x, int y, int resource, int number) : Cell(BuildingType::NONE) {
    vertexes.emplace_back(x + 1, y + 2);
    vertexes.emplace_back(x + 1, y);
    vertexes.emplace_back(x + 1, y - 2);
    vertexes.emplace_back(x - 1, y + 2);
    vertexes.emplace_back(x - 1, y);
    vertexes.emplace_back(x - 1, y - 2);

    re = static_cast<Resource>(resource);
    num = number;
    robbers = re == Resource::NONE;
}

void Hexagon::moveRobbers() {
    robbers = !robbers;
}

Resource Hexagon::getResource() const {
    return re;
}

int Hexagon::getNum() const {
    return num;
}

bool Hexagon::robbersIsHere() const {
    return robbers;
}

//=================Catan====================

Catan::Catan(utility::Random& ran, int gamersNum_, bool balanced, MapLayout layout, const CustomMap* customMap,
             bool legacyPromisedLand, bool legacyHopeIsland)
    : field(FIELDHEIGHT), players(4), gamersNum(gamersNum_), layout_(layout),
      legacy_promised_land_(legacyPromisedLand), legacy_hope_island_(legacyHopeIsland), random(ran) {

    if (layout == MapLayout::CUSTOM && (!customMap || !validateCustomMap(*customMap)))
        throw std::invalid_argument("Invalid custom map");
    for (int i = 0; i < FIELDHEIGHT; i++) {
        for (int k = 0; k < FIELDWIDTH; k++) {
            field[i].push_back(nullptr);
        }
    }

    for (int i = 0; i <= gamersNum; i++) {
        auto playerID = playersIDs[i];
        players[playerID] = std::make_unique<Player>(playerID);
    }
    cur_player = PlayerNum::GAMER1;

    if (layout_ != MapLayout::CLASSIC) {
        createMaritimeBoard(customMap);
    } else {
    auto randomResouresAndNumbers = random.generateResourcesAndNumbers();
    for (auto& tile : randomResouresAndNumbers)
        if (tile.resource == static_cast<int>(Resource::NONE))
            tile.resource = static_cast<int>(Resource::ORIGINAL_DESERT);
    auto curResourseAndNumber = std::begin(randomResouresAndNumbers);

    for (int i = 1; i < 4; i += 2) {
        for (int j = 5 - i; j < 16 + i; j++) {
            if ((j + i - 1) % 4 == 0) {
                cell(i, j) = std::make_unique<Road>(i, j, false, false);
                cell(10 - i, j) = std::make_unique<Road>(10 - i, j, false, false);
            } else if (j % 2 == 0) {
                hexes.push_back(std::make_unique<Hexagon>(i, j, curResourseAndNumber->resource,
                                                                curResourseAndNumber->number));
                ++curResourseAndNumber;
                hexes.push_back(std::make_unique<Hexagon>(10 - i, j, curResourseAndNumber->resource,
                                                                     curResourseAndNumber->number));
                ++curResourseAndNumber;
            }
        }
    }

    for (int i = 0; i < 5; i += 2) {
        bool direction = false;
        for (int j = 4 - i; j < 17 + i; j++) {
            if (j % 2 == 0) {
                cell(i, j) = std::make_unique<Vertex>(i, j, direction);
                cell(10 - i, j) = std::make_unique<Vertex>(10 - i, j, !direction);
            } else {
                cell(i, j) = std::make_unique<Road>(i, j, true, direction);
                cell(10 - i, j) = std::make_unique<Road>(10 - i, j, true, !direction);
                direction = !direction;
            }
        }
    }

    for (int j = 0; j < FIELDWIDTH; j++) {
        if (j % 4 == 0) {
            cell(5, j) = std::make_unique<Road>(5, j, false, false);
        } else if (j % 2 == 0) {
            hexes.push_back(std::make_unique<Hexagon>(5, j, curResourseAndNumber->resource,
                                                            curResourseAndNumber->number));
            ++curResourseAndNumber;
        }
    }
    }

    for (int i = 1; i <= gamersNum; ++i) {
        for (int resource = 1; resource <= TERRITORIESNUM; ++resource) {
            const auto type = static_cast<Resource>(resource);
            players[playersIDs[i]]->getResource(type, players[playersIDs[i]]->getResourceNum(type));
        }
    }
    if (layout_ == MapLayout::CLASSIC) updateTopology();

    if (layout_ == MapLayout::CUSTOM) {
        separateRandomFogNumbers();
    } else if (balanced || hasAdjacentRedNumbers()) {
        balanceNumbers();
    }

    for (auto& hex : hexes)
        hex->robbers = false;

    if (layout_ == MapLayout::CUSTOM) {
        harbors = customMap->harbors;
    } else {
    harbors = {
        {{0, 4}, {2, 4}, {1, 6}, Resource::NONE},
        {{4, 2}, {4, 0}, {5, 2}, Resource::NONE},
        {{6, 2}, {8, 2}, {7, 4}, Resource::NONE},
        {{10, 6}, {10, 8}, {9, 6}, Resource::NONE},
        {{10, 12}, {10, 14}, {9, 14}, Resource::WOOL},
        {{8, 16}, {8, 18}, {7, 16}, Resource::ORE},
        {{4, 20}, {4, 18}, {5, 18}, Resource::CLAY},
        {{2, 16}, {0, 16}, {1, 14}, Resource::TREE},
        {{0, 12}, {0, 10}, {1, 10}, Resource::WHEAT}
    };
    if (layout_ == MapLayout::PROMISED_LAND || layout_ == MapLayout::HOPE_ISLAND) harbors.resize(5);
    if (layout_ == MapLayout::PROMISED_LAND && !legacy_promised_land_) {
        for (size_t i = 0; i < harbors.size(); ++i)
            harbors[i].resource = static_cast<Resource>(i + 1);
        harbors.push_back({{8, 16}, {8, 18}, {7, 16}, Resource::NONE});
    }
    if (layout_ != MapLayout::CLASSIC) {
        for (auto& harbor : harbors) {
            harbor.first.first += 4;
            harbor.first.second += 8;
            harbor.second.first += 4;
            harbor.second.second += 8;
            harbor.hexCenter.first += 4;
            harbor.hexCenter.second += 8;
        }
    }
    if (layout_ == MapLayout::PROMISED_LAND && !legacy_promised_land_) {
        for (auto& harbor : harbors) {
            harbor.first.second = getFieldWidth() - 1 - harbor.first.second;
            harbor.second.second = getFieldWidth() - 1 - harbor.second.second;
            harbor.hexCenter.second = getFieldWidth() - 1 - harbor.hexCenter.second;
        }
    }
    std::unique_ptr<BoardTopology> revealedTopology;
    if (layout_ == MapLayout::HOPE_ISLAND) {
        std::vector<TerrainHex> revealed;
        for (const auto& hex : hexes) {
            const auto corner = hex->getVertex(0);
            revealed.push_back({{corner.first - 1, corner.second - 2}, !isWater(hex->getResource())});
        }
        revealedTopology = std::make_unique<BoardTopology>(revealed);
    }
    const BoardTopology& harborTopology = revealedTopology ? *revealedTopology : *topology_;
    std::set<Coordinate> occupiedHarborVertices;
    for (auto& harbor : harbors) {
        const Coordinate oldPosition{(harbor.first.first + harbor.second.first) / 2,
                                     (harbor.first.second + harbor.second.second) / 2};
        const TopologyEdge* bestEdge = nullptr;
        Coordinate bestLand;
        int bestDistance = std::numeric_limits<int>::max();
        for (const auto& entry : harborTopology.edges()) {
            const auto& edge = entry.second;
            if (layout_ == MapLayout::PROMISED_LAND &&
                std::none_of(edge.hexes.begin(), edge.hexes.end(), [this](int index) {
                    return !isFog(index) && hexes[index]->getResource() == Resource::SEA;
                })) continue;
            const bool hiddenCoast = std::any_of(edge.hexes.begin(), edge.hexes.end(),
                [this](int index) { return isFog(index); });
            if (!edge.allowsRoad || (!edge.allowsShip && !hiddenCoast) ||
                occupiedHarborVertices.count(edge.vertices[0]) ||
                occupiedHarborVertices.count(edge.vertices[1])) continue;
            for (int index : edge.hexes) {
                if ((isFog(index) && layout_ != MapLayout::HOPE_ISLAND) ||
                    isWater(hexes[index]->getResource())) continue;
                const auto vertex = hexes[index]->getVertex(0);
                const Coordinate center{vertex.first - 1, vertex.second - 2};
                if (layout_ == MapLayout::HOPE_ISLAND && (!isFog(index) || center.first < 13))
                    continue;
                const int distance = std::abs(edge.position.first - oldPosition.first) +
                                     std::abs(edge.position.second - oldPosition.second);
                if (distance < bestDistance) {
                    bestDistance = distance;
                    bestEdge = &edge;
                    bestLand = center;
                }
            }
        }
        if (!bestEdge) throw std::logic_error("Not enough coastal edges for harbors");
        harbor.first = bestEdge->vertices[0];
        harbor.second = bestEdge->vertices[1];
        harbor.hexCenter = bestLand;
        occupiedHarborVertices.insert(harbor.first);
        occupiedHarborVertices.insert(harbor.second);
    }
    const size_t shuffledHarbors = layout_ == MapLayout::PROMISED_LAND && !legacy_promised_land_
        ? harbors.size() - 1 : harbors.size();
    for (int i = static_cast<int>(shuffledHarbors) - 1; i > 0; --i) {
        const int j = random.getRandomNumberFromTo(0, i);
        std::swap(harbors[i].resource, harbors[j].resource);
    }
    }
}

void Catan::createMaritimeBoard(const CustomMap* customMap) {
    field.clear();
    field.resize(19);
    for (auto& row : field) row.resize(37);

    std::set<Coordinate> outer;
    if (layout_ == MapLayout::ISLANDS || layout_ == MapLayout::FOG)
        outer = {{-4, 0}, {0, 4}, {4, -4}};
    else if (layout_ == MapLayout::LARGE_ISLANDS)
        outer = {{-4, 0}, {-4, 1}, {-4, 2}, {-4, 3}, {-4, 4},
                 {4, -4}, {4, -3}, {4, -2}, {4, -1}, {4, 0}};
    else if (layout_ == MapLayout::DESERTS)
        outer = {{-4, 0}, {-4, 1}, {0, 4}, {1, 3}, {4, -4}, {4, -3}};
    else if (layout_ == MapLayout::GENERATED) {
        for (int r = -4; r <= 4; ++r)
            for (int q = -4; q <= 4; ++q)
                if (std::abs(r + q) <= 4 &&
                    std::max({std::abs(r), std::abs(q), std::abs(r + q)}) > 2 &&
                    random.getRandomNumberFromTo(0, 99) < 32)
                    outer.insert({r, q});
        if (outer.empty()) outer.insert({-4, 0});
    } else
        outer = {{-4, 4}, {0, -4}, {4, 0}, {4, -4}};
    const std::set<Coordinate> archipelago = {
        {-3, 0}, {-3, 1}, {-3, 2}, {-2, 0}, {-2, 1}, {-2, 2},
        {3, 0}, {3, -1}, {3, -2}, {2, 0}, {2, -1}, {2, -2},
        {-1, 3}, {-1, 4}, {0, 3}, {0, 4},
        {1, -3}, {1, -4}, {0, -3}, {0, -4}
    };
    const auto resources = random.generateResourcesAndNumbers();
    size_t landIndex = 0;
    std::vector<TerrainHex> terrain;
    const int numbers[] = {3, 5, 9, 11};
    const std::set<Coordinate> oases = {
        {-3, 0}, {-3, 1}, {-2, 0}, {3, 0}, {3, -1}, {2, 0},
        {-1, 4}, {0, 3}, {0, 4}, {1, -4}, {0, -3}, {0, -4}
    };
    const std::set<Coordinate> sannikovIsland = {{-4, 0}, {-3, 0}, {-3, 1}, {-2, 0}, {-2, 1}};
    const std::set<Coordinate> hopeResources = {
        {-3, 1}, {-3, 2}, {-2, 0}, {-2, 1}, {-2, 2}, {-1, -1}, {-1, 1}, {0, -2}, {0, -1}, {0, 0},
        {1, -2}, {2, -2}, {2, -1}, {2, 0}, {3, -2}, {3, -1}, {3, 0}
    };
    const int hopeNumbers[] = {2, 3, 5, 9, 11, 12, 3, 4, 10, 11, 2, 12, 4, 2, 12, 5, 9};
    const int sparseNumbers[] = {2, 3, 4, 10, 11, 12, 3, 4, 10, 11, 5, 9};
    size_t hopeNumberIndex = 0;
    size_t sparseNumberIndex = 0;
    std::set<Coordinate> hiddenOases;
    if (layout_ == MapLayout::LOST_OASES) {
        for (int r = -4; r <= 4; ++r) {
            for (int q = -4; q <= 4; ++q) {
                if (std::abs(r + q) > 4) continue;
                bool nearLand = false;
                for (const auto& land : oases) {
                    const int dr = r - land.first, dq = q - land.second;
                    if (std::max({std::abs(dr), std::abs(dq), std::abs(dr + dq)}) <= 2)
                        nearLand = true;
                }
                for (const auto& land : hiddenOases) {
                    const int dr = r - land.first, dq = q - land.second;
                    if (std::max({std::abs(dr), std::abs(dq), std::abs(dr + dq)}) <= 1)
                        nearLand = true;
                }
                if (!nearLand && random.getRandomNumberFromTo(0, 99) < 30)
                    hiddenOases.insert({r, q});
            }
        }
    }
    for (int r = -4; r <= 4; ++r) {
        for (int q = -4; q <= 4; ++q) {
            if (std::abs(r + q) > 4) continue;
            const int radius = std::max({std::abs(r), std::abs(q), std::abs(r + q)});
            const bool central = radius <= 2;
            bool land = central || outer.count({r, q}) != 0;
            const Coordinate center = {9 + 2 * r, 18 + 4 * q + 2 * r};
            int resource = static_cast<int>(Resource::SEA);
            int number = 0;
            bool specialFog = false;
            if (layout_ == MapLayout::SAHARA || layout_ == MapLayout::LOST_OASES ||
                layout_ == MapLayout::PROMISED_LAND || layout_ == MapLayout::SANNIKOV ||
                layout_ == MapLayout::HOPE_ISLAND) {
                resource = static_cast<int>(layout_ == MapLayout::SANNIKOV ? Resource::TUNDRA : Resource::DESERT);
                bool resourceLand = false;
                if (layout_ == MapLayout::SAHARA) {
                    resourceLand = r <= -3 || r >= 2;
                    if (resourceLand) {
                        const int north[] = {2, 3, 5};
                        const int south[] = {1, 4};
                        resource = r <= -3 ? north[random.getRandomNumberFromTo(0, 2)] :
                                             south[random.getRandomNumberFromTo(0, 1)];
                        if ((r == -4 && q == 0) || (r == 4 && q == -4)) number = 6;
                        if ((r == -4 && q == 2) || (r == 4 && q == -2)) number = 8;
                    }
                } else if (layout_ == MapLayout::LOST_OASES) {
                    resourceLand = oases.count({r, q}) || hiddenOases.count({r, q});
                    if (resourceLand) resource = random.getRandomNumberFromTo(1, TERRITORIESNUM);
                    bool nearOasis = false;
                    for (const auto& oasis : oases) {
                        const int dr = r - oasis.first, dq = q - oasis.second;
                        if (std::max({std::abs(dr), std::abs(dq), std::abs(dr + dq)}) <= 1)
                            nearOasis = true;
                    }
                    specialFog = !nearOasis;
                } else if (layout_ == MapLayout::PROMISED_LAND) {
                    const int east = (legacy_promised_land_ ? 1 : -1) * (2 * q + r);
                    if (east >= 5) resource = static_cast<int>(Resource::SEA);
                    else if (east >= 1) {
                        resourceLand = true;
                        resource = random.getRandomNumberFromTo(1, TERRITORIESNUM);
                        if (!legacy_promised_land_ && east == 4 && (r == -4 || r == 0 || r == 4))
                            number = r == 0 ? 6 : 8;
                    } else if (east >= -1) {
                        resourceLand = true;
                        resource = (r + q) % 2 == 0 ? static_cast<int>(Resource::ORE)
                                                     : static_cast<int>(Resource::CLAY);
                    } else if (r == 0 && q == (legacy_promised_land_ ? -3 : 3)) {
                        resourceLand = true;
                        resource = static_cast<int>(Resource::GOLD);
                        number = 6;
                    }
                    specialFog = east <= -4;
                } else if (layout_ == MapLayout::SANNIKOV) {
                    resourceLand = r >= 1 || sannikovIsland.count({r, q});
                    if (resourceLand)
                        resource = r == -4 && q == 0 ? static_cast<int>(Resource::GOLD) :
                                                       random.getRandomNumberFromTo(1, TERRITORIESNUM);
                    if ((r == 1 && q == -2) || (r == 2 && q == 1)) number = 6;
                    if ((r == 4 && q == -2) || (r == -3 && q == 1)) number = 8;
                    specialFog = r <= -2;
                } else {
                    resource = static_cast<int>(Resource::SEA);
                    resourceLand = radius <= 3;
                    if (resourceLand) {
                        const bool tundra = legacy_hope_island_
                            ? (r == -1 && q == 0) || (r == 0 && q == 1) || (r == 1 && q == -1)
                            : !hopeResources.count({r, q});
                        if (tundra) {
                            resource = static_cast<int>(Resource::TUNDRA);
                            resourceLand = false;
                        } else {
                            resource = random.getRandomNumberFromTo(1, TERRITORIESNUM);
                            if (!legacy_hope_island_) number = hopeNumbers[hopeNumberIndex++];
                        }
                    }
                    specialFog = r >= 2 && radius <= 3;
                }
                if (resourceLand && number == 0) {
                    if (layout_ == MapLayout::SAHARA || layout_ == MapLayout::SANNIKOV ||
                        (layout_ == MapLayout::PROMISED_LAND && !legacy_promised_land_)) {
                        number = sparseNumbers[sparseNumberIndex++ % 12];
                    } else {
                        while (resources[landIndex % resources.size()].number == 0) ++landIndex;
                        number = resources[landIndex++ % resources.size()].number;
                    }
                }
            } else if (layout_ == MapLayout::ARCHIPELAGO) {
                if (archipelago.count({r, q})) {
                    while (landIndex < resources.size() &&
                           resources[landIndex].resource == static_cast<int>(Resource::NONE))
                        ++landIndex;
                    if (landIndex < resources.size()) {
                        resource = resources[landIndex].resource;
                        number = resources[landIndex].number;
                        ++landIndex;
                    } else {
                        resource = landIndex == resources.size()
                            ? static_cast<int>(Resource::GOLD)
                            : random.getRandomNumberFromTo(1, TERRITORIESNUM);
                        number = numbers[random.getRandomNumberFromTo(0, 3)];
                        ++landIndex;
                    }
                }
            } else if (central) {
                resource = resources[landIndex].resource;
                number = resources[landIndex].number;
                ++landIndex;
                if (layout_ == MapLayout::DESERTS && r + q == 0 && std::abs(r) <= 1) {
                    resource = static_cast<int>(Resource::SEA);
                    number = 0;
                }
            } else if (land) {
                resource = *outer.begin() == Coordinate{r, q}
                    ? static_cast<int>(Resource::GOLD)
                    : random.getRandomNumberFromTo(1, TERRITORIESNUM);
                number = numbers[random.getRandomNumberFromTo(0, 3)];
            }
            bool randomFog = false;
            if (layout_ == MapLayout::CUSTOM) {
                const auto& tile = customMap->tiles[hexes.size()];
                resource = tile.resource;
                number = tile.number;
                randomFog = resource == RANDOM_FOG_RESOURCE;
                if (randomFog) {
                    resource = random.getRandomNumberFromTo(1, static_cast<int>(Resource::GOLD));
                    number = 0;
                    if (resource != static_cast<int>(Resource::SEA)) {
                        number = random.getRandomNumberFromTo(2, 11);
                        if (number >= 7) ++number;
                    }
                }
            }
            if (resource == static_cast<int>(Resource::NONE))
                resource = static_cast<int>(Resource::ORIGINAL_DESERT);
            land = !isWater(resource);
            hexes.push_back(std::make_unique<Hexagon>(center.first, center.second, resource, number));
            const bool hidden = randomFog || specialFog || (layout_ == MapLayout::FOG && radius > 2);
            fog_.push_back(hidden);
            random_fog_.push_back(randomFog);
            terrain.push_back({center, land, hidden});
        }
    }
    topology_ = std::make_unique<BoardTopology>(terrain);
    for (const auto& entry : topology_->vertices()) {
        const auto& position = entry.first;
        cell(position.first, position.second) = std::make_unique<Cell>(BuildingType::VILLAGE);
    }
    for (const auto& entry : topology_->edges()) {
        const auto& edge = entry.second;
        auto& road = cell(edge.position.first, edge.position.second);
        road = std::make_unique<Cell>(BuildingType::ROAD);
        road->vertexes.assign(edge.vertices.begin(), edge.vertices.end());
        for (const auto& vertex : edge.vertices) {
            auto& v = cell(vertex.first, vertex.second);
            v->roads.push_back(edge.position);
            const auto other = vertex == edge.vertices[0] ? edge.vertices[1] : edge.vertices[0];
            v->vertexes.push_back(other);
        }
    }
    for (const auto& entry : topology_->edges()) {
        auto& road = cell(entry.first.first, entry.first.second);
        for (const auto& vertex : entry.second.vertices) {
            for (const auto& neighbor : topology_->vertices().at(vertex).edges) {
                if (neighbor != entry.first) road->roads.push_back(neighbor);
            }
        }
    }
}

bool Catan::hasAdjacentRedNumbers() const {
    std::vector<TerrainHex> terrain;
    for (const auto& hex : hexes) {
        const auto corner = hex->getVertex(0);
        terrain.push_back({{corner.first - 1, corner.second - 2}, !isWater(hex->getResource())});
    }
    const BoardTopology topology(terrain);
    for (int i = 0; i < static_cast<int>(hexes.size()); ++i) {
        const int number = hexes[i]->getNum();
        if (number != 6 && number != 8) continue;
        for (int neighbor : topology.neighbors(i)) {
            const int other = hexes[static_cast<size_t>(neighbor)]->getNum();
            if (other == 6 || other == 8) return true;
        }
    }
    return false;
}

void Catan::separateRandomFogNumbers() {
    std::vector<TerrainHex> terrain;
    for (const auto& hex : hexes) {
        const auto corner = hex->getVertex(0);
        terrain.push_back({{corner.first - 1, corner.second - 2}, !isWater(hex->getResource())});
    }
    const BoardTopology topology(terrain);
    const int safeNumbers[] = {2, 3, 4, 5, 9, 10, 11, 12};
    for (int i = 0; i < static_cast<int>(hexes.size()); ++i) {
        if (!random_fog_[static_cast<size_t>(i)]) continue;
        const int number = hexes[i]->getNum();
        if (number != 6 && number != 8) continue;
        for (int neighbor : topology.neighbors(i)) {
            const int other = hexes[static_cast<size_t>(neighbor)]->getNum();
            if (other == 6 || other == 8) {
                hexes[i]->num = safeNumbers[random.getRandomNumberFromTo(0, 7)];
                break;
            }
        }
    }
}

void Catan::balanceNumbers() {
    std::vector<int> candidates;
    std::vector<int> otherNumbers;
    std::vector<int> redNumbers;
    std::vector<TerrainHex> terrain;
    std::vector<int> fixedRed;
    for (int i = 0; i < static_cast<int>(hexes.size()); ++i) {
        const auto corner = hexes[i]->getVertex(0);
        terrain.push_back({{corner.first - 1, corner.second - 2},
                           !isWater(hexes[i]->getResource())});
        const int number = hexes[i]->getNum();
        if (number == 0) continue;
        if ((layout_ == MapLayout::PROMISED_LAND &&
             (hexes[i]->getResource() == Resource::GOLD ||
              (!legacy_promised_land_ && (number == 6 || number == 8)))) ||
            (layout_ == MapLayout::SANNIKOV && (number == 6 || number == 8))) {
            fixedRed.push_back(i);
            continue;
        }
        candidates.push_back(i);
        (number == 6 || number == 8 ? redNumbers : otherNumbers).push_back(number);
    }
    const auto shuffle = [this](std::vector<int>& values) {
        for (int i = static_cast<int>(values.size()) - 1; i > 0; --i)
            std::swap(values[i], values[random.getRandomNumberFromTo(0, i)]);
    };
    shuffle(candidates);
    shuffle(otherNumbers);
    shuffle(redNumbers);
    const BoardTopology topology(terrain);
    std::vector<int> chosen;
    const auto choose = [&](const auto& self, size_t start) -> bool {
        if (chosen.size() == redNumbers.size()) return true;
        for (size_t i = start; i < candidates.size(); ++i) {
            bool adjacent = false;
            const auto& neighbors = topology.neighbors(candidates[i]);
            for (int fixed : fixedRed) {
                if (std::find(neighbors.begin(), neighbors.end(), fixed) != neighbors.end()) {
                    adjacent = true;
                    break;
                }
            }
            for (int selected : chosen) {
                if (std::find(neighbors.begin(), neighbors.end(), selected) != neighbors.end()) {
                    adjacent = true;
                    break;
                }
            }
            if (adjacent) continue;
            chosen.push_back(candidates[i]);
            if (self(self, i + 1)) return true;
            chosen.pop_back();
        }
        return false;
    };
    if (!choose(choose, 0))
        throw std::logic_error("Unable to place balanced number tokens");
    size_t next = 0;
    for (int candidate : candidates) {
        if (std::find(chosen.begin(), chosen.end(), candidate) == chosen.end())
            hexes[candidate]->num = otherNumbers[next++];
    }
    for (size_t i = 0; i < chosen.size(); ++i)
        hexes[chosen[i]]->num = redNumbers[i];
}

const std::unique_ptr<Cell>& Catan::getFieldCell(int x, int y) const {
    return cell(x, y);
}

const std::unique_ptr<Hexagon>& Catan::getHex(int indx) const {
    return hexes[indx];
}

int Catan::getHexCount() const { return static_cast<int>(hexes.size()); }
int Catan::getFieldHeight() const { return static_cast<int>(field.size()); }
int Catan::getFieldWidth() const { return field.empty() ? 0 : static_cast<int>(field[0].size()); }
bool Catan::hasSea() const { return true; }
std::vector<Resource> Catan::routeTerrain(int x, int y) const {
    std::vector<Resource> result;
    const auto found = topology_->edges().find({x, y});
    if (found == topology_->edges().end()) return result;
    for (int index : found->second.hexes) {
        const auto resource = hexes[static_cast<size_t>(index)]->getResource();
        if (!isFog(index) && isWater(resource)) result.push_back(resource);
    }
    return result;
}
bool Catan::isFog(int hex) const {
    return hex >= 0 && hex < static_cast<int>(fog_.size()) && fog_[static_cast<size_t>(hex)];
}

std::vector<Resource> Catan::takeDiscoveries() {
    std::vector<Resource> result;
    result.swap(discoveries_);
    return result;
}

void Catan::updateTopology() {
    std::vector<TerrainHex> terrain;
    for (int i = 0; i < getHexCount(); ++i) {
        const auto corner = hexes[static_cast<size_t>(i)]->getVertex(0);
        terrain.push_back({{corner.first - 1, corner.second - 2},
                           !isWater(hexes[static_cast<size_t>(i)]->getResource()), isFog(i)});
    }
    topology_ = std::make_unique<BoardTopology>(terrain);
}

void Catan::discoverAtRoute(int x, int y) {
    if (layout_ != MapLayout::FOG && layout_ != MapLayout::CUSTOM &&
        layout_ != MapLayout::LOST_OASES && layout_ != MapLayout::PROMISED_LAND &&
        layout_ != MapLayout::SANNIKOV && layout_ != MapLayout::HOPE_ISLAND) return;
    const auto& route = cell(x, y);
    bool changed = false;
    for (int i = 0; i < getHexCount(); ++i) {
        if (!isFog(i)) continue;
        const auto& hex = hexes[static_cast<size_t>(i)];
        bool adjacent = false;
        for (const auto& endpoint : route->vertexes)
            for (const auto& vertex : hex->vertexes)
                if (endpoint == vertex) adjacent = true;
        if (!adjacent) continue;
        fog_[static_cast<size_t>(i)] = false;
        changed = true;
        const auto resource = hex->getResource();
        discoveries_.push_back(resource);
        if (resource == Resource::GOLD) ++pending_gold_[cur_player];
        else if (resource >= Resource::WOOL && resource <= Resource::WHEAT)
            players[cur_player]->giveResource(resource, 1);
    }
    if (changed) updateTopology();
}
int Catan::getPirateIndex() const { return pirate_hex_; }
int Catan::freeRoutesRemaining() const { return free_routes_; }
void Catan::finishFreeRoutes() { free_routes_ = 0; }
int Catan::getPendingGold(PlayerNum player) const {
    const auto it = pending_gold_.find(player);
    return it == pending_gold_.end() ? 0 : it->second;
}

bool Catan::chooseGoldResource(PlayerNum player, Resource resource) {
    if (player == PlayerNum::NONE || getPendingGold(player) <= 0 ||
        resource < Resource::WOOL || resource > Resource::WHEAT) return false;
    --pending_gold_[player];
    players[player]->giveResource(resource, 1);
    return true;
}

bool Catan::discardResource(PlayerNum player, Resource resource) {
    if (player == PlayerNum::NONE || static_cast<int>(player) > gamersNum ||
        resource < Resource::WOOL || resource > Resource::WHEAT ||
        players[player]->getResourceNum(resource) <= 0) return false;
    players[player]->getResource(resource, 1);
    return true;
}

void Catan::gotoNextGamePhase() {
    is_beginning = false;
}

bool Catan::canBuild(BuildingType mod, int x, int y) const {
    if (x < 0 || y < 0 || x >= getFieldHeight() || y >= getFieldWidth()) return false;
    if (hasSea()) return canBuildMaritime(mod, x, y);
    if (cell(x, y) == nullptr) return false;

    if (mod == BuildingType::CITY)
        return cell(x, y)->getType() == BuildingType::VILLAGE && cell(x, y)->getPlayer() == cur_player;

    if (cell(x, y)->getType() != mod) return false;

    size_t lenV = cell(x, y)->getVertexNum();
    size_t lenR = cell(x, y)->getRoadsNum();


    if (cell(x, y)->getPlayer() != PlayerNum::NONE) return false;

    if (mod == BuildingType::VILLAGE) {
        for (size_t i = 0; i < lenV; i++) {
            std::pair<int, int> neighbour = cell(x, y)->getVertex(i);
            if (cell(neighbour.first, neighbour.second)->getPlayer() != PlayerNum::NONE) {
                return false;
            }
        }
        if (is_beginning) return true;
        for (size_t i = 0; i < lenR; i++) {
            std::pair<int, int> neighbour = cell(x, y)->getRoad(i);
            if (cell(neighbour.first, neighbour.second)->getPlayer() == cur_player) {
                return true;
            }
        }
        return false;
    }

    for (size_t i = 0; i < lenV; i++) {
        std::pair<int, int> neighbourV = cell(x, y)->getVertex(i);
        if (cell(neighbourV.first, neighbourV.second)->getPlayer() == cur_player) {
            return true;
        }
    }

    for (size_t i = 0; i < lenR; i++) {
        int neighbourRx = cell(x, y)->getRoad(i).first;
        int neighbourRy = cell(x, y)->getRoad(i).second;
        if (cell(neighbourRx, neighbourRy)->getPlayer() == cur_player) {
            size_t neigh_lenV = cell(neighbourRx, neighbourRy)->getVertexNum();
            for (size_t j = 0; j < neigh_lenV; j++) {
                int vx = cell(neighbourRx, neighbourRy)->getVertex(j).first;
                int vy = cell(neighbourRx, neighbourRy)->getVertex(j).second;
                if (cell(vx, vy)->getPlayer() != PlayerNum::NONE &&
                    cell(vx, vy)->getPlayer() != cur_player) {
                    return false;
                }
            }
            return true;
        }
    }

    return false;
}

bool Catan::seaEdgeBlocked(int x, int y) const {
    const auto it = topology_->edges().find({x, y});
    return it != topology_->edges().end() &&
        std::find(it->second.hexes.begin(), it->second.hexes.end(), pirate_hex_) != it->second.hexes.end();
}

bool Catan::canBuildMaritime(BuildingType mod, int x, int y) const {
    const auto& target = cell(x, y);
    if (!target) return false;
    if (mod == BuildingType::CITY || mod == BuildingType::VILLAGE ||
        mod == BuildingType::ROAD || mod == BuildingType::SHIP) {
        int placed = 0;
        for (const auto& row : field)
            for (const auto& item : row)
                if (item && item->getPlayer() == cur_player && item->getType() == mod) ++placed;
        const int limit = mod == BuildingType::CITY ? 4 : mod == BuildingType::VILLAGE ? 5 : 15;
        if (placed >= limit) return false;
    }
    if (mod == BuildingType::CITY)
        return target->getType() == BuildingType::VILLAGE && target->getPlayer() == cur_player;
    if (mod == BuildingType::VILLAGE) {
        const auto vertex = topology_->vertices().find({x, y});
        if (vertex == topology_->vertices().end() || !vertex->second.touchesLand ||
            target->getPlayer() != PlayerNum::NONE) return false;
        for (const auto& neighbor : target->vertexes)
            if (cell(neighbor.first, neighbor.second)->getPlayer() != PlayerNum::NONE) return false;
        if (is_beginning) {
            if (layout_ != MapLayout::ISLANDS && layout_ != MapLayout::LARGE_ISLANDS) return true;
            for (const auto& edge : vertex->second.edges) {
                for (int i : topology_->edges().at(edge).hexes) {
                    const auto& hex = hexes[static_cast<size_t>(i)];
                    if (isFog(i) || isWater(hex->getResource())) continue;
                    const auto corner = hex->getVertex(0);
                    const int r = (corner.first - 1 - 9) / 2;
                    const int q = (corner.second - 2 - 18 - 2 * r) / 4;
                    if (std::max({std::abs(r), std::abs(q), std::abs(r + q)}) <= 2) return true;
                }
            }
            return false;
        }
        for (const auto& edge : target->roads)
            if (cell(edge.first, edge.second)->getPlayer() == cur_player) return true;
        return false;
    }
    if (mod != BuildingType::ROAD && mod != BuildingType::SHIP) return false;
    const auto edge = topology_->edges().find({x, y});
    if (edge == topology_->edges().end() || target->getPlayer() != PlayerNum::NONE ||
        (mod == BuildingType::ROAD && !edge->second.allowsRoad) ||
        (mod == BuildingType::SHIP && (!edge->second.allowsShip || seaEdgeBlocked(x, y))))
        return false;
    for (const auto& vertex : edge->second.vertices) {
        const auto& v = cell(vertex.first, vertex.second);
        if (is_beginning && vertex != last_setup_village_) continue;
        if (v->getPlayer() == cur_player) return true;
        if (is_beginning || v->getPlayer() != PlayerNum::NONE) continue;
        for (const auto& adjacent : v->roads) {
            const auto& route = cell(adjacent.first, adjacent.second);
            if (route->getPlayer() == cur_player && route->getType() == mod) return true;
        }
    }
    return false;
}

bool Catan::checkCards(BuildingType building) {
    if (hasSea() && free_routes_ > 0 &&
        (building == BuildingType::ROAD || building == BuildingType::SHIP)) return true;
    if (hasSea() && is_beginning &&
        (building == BuildingType::VILLAGE || building == BuildingType::ROAD ||
         building == BuildingType::SHIP)) return true;
    if (building == BuildingType::SHIP)
        return getPlayerCardNum(Resource::TREE) > 0 && getPlayerCardNum(Resource::WOOL) > 0;
    if (building == BuildingType::VILLAGE) {
        return getPlayerCardNum(Resource::TREE) > 0 && getPlayerCardNum(Resource::CLAY) > 0 &&
               getPlayerCardNum(Resource::WOOL) > 0 && getPlayerCardNum(Resource::WHEAT) > 0;
    }
    if (building == BuildingType::CITY) {
        return getPlayerCardNum(Resource::ORE) >= 3 && getPlayerCardNum(Resource::WHEAT) >= 2;
    }
    if (building == BuildingType::DevCard) {
        return getPlayerCardNum(Resource::ORE) > 0 &&
               getPlayerCardNum(Resource::WOOL) > 0 &&
               getPlayerCardNum(Resource:: WHEAT) > 0;
    }
    return getPlayerCardNum(Resource::TREE) > 0 && getPlayerCardNum(Resource::CLAY) > 0;
}

void Catan::settle(BuildingType s, int x, int y) {
    if (s == BuildingType::VILLAGE) {
        if (!hasSea() || !is_beginning) {
            players[cur_player]->getResource(Resource::TREE, 1);
            players[cur_player]->getResource(Resource::CLAY, 1);
            players[cur_player]->getResource(Resource::WOOL, 1);
            players[cur_player]->getResource(Resource::WHEAT, 1);
        }
        cell(x, y)->setPlayer(cur_player);
        players[cur_player]->giveVictoryPoints(1);
        if (hasSea() && is_beginning) last_setup_village_ = {x, y};
        if (hasSea()) updateRoadsRecord();
    } else if (s == BuildingType::CITY) {
        players[cur_player]->getResource(Resource::ORE, 3);
        players[cur_player]->getResource(Resource::WHEAT, 2);
        cell(x, y)->setBuildingType(BuildingType::CITY);
        players[cur_player]->giveVictoryPoints(1);
    } else {
        const bool freeRoute = hasSea() && free_routes_ > 0;
        if ((!hasSea() || !is_beginning) && !freeRoute) {
            players[cur_player]->getResource(Resource::TREE, 1);
            players[cur_player]->getResource(s == BuildingType::SHIP ? Resource::WOOL : Resource::CLAY, 1);
        }
        cell(x, y)->setPlayer(cur_player);
        if (s == BuildingType::SHIP) {
            cell(x, y)->setBuildingType(BuildingType::SHIP);
            new_ships_.insert({x, y});
        }
        if (freeRoute) --free_routes_;

        discoverAtRoute(x, y);
        updateRoadsRecord();
    }
}

void Catan::startTurn() {
    ship_moved_ = false;
    new_ships_.clear();
}

bool Catan::canMoveShip(int x, int y) const {
    if (!hasSea() || is_beginning || ship_moved_ || x < 0 || y < 0 ||
        x >= getFieldHeight() || y >= getFieldWidth() || !cell(x, y)) return false;
    const auto& ship = cell(x, y);
    if (ship->getType() != BuildingType::SHIP || ship->getPlayer() != cur_player ||
        new_ships_.count({x, y}) || seaEdgeBlocked(x, y)) return false;
    for (const auto& vertex : ship->vertexes) {
        const auto& v = cell(vertex.first, vertex.second);
        if (v->getPlayer() == cur_player) continue;
        int ships = 0;
        for (const auto& edge : v->roads) {
            const auto& route = cell(edge.first, edge.second);
            if (route->getPlayer() == cur_player && route->getType() == BuildingType::SHIP) ++ships;
        }
        if (ships == 1) return true;
    }
    return false;
}

bool Catan::moveShip(int fromX, int fromY, int toX, int toY) {
    if (!canMoveShipTo(fromX, fromY, toX, toY)) return false;
    auto& ship = cell(fromX, fromY);
    ship->setPlayer(PlayerNum::NONE);
    ship->setBuildingType(BuildingType::ROAD);
    cell(toX, toY)->setPlayer(cur_player);
    cell(toX, toY)->setBuildingType(BuildingType::SHIP);
    ship_moved_ = true;
    discoverAtRoute(toX, toY);
    updateRoadsRecord();
    return true;
}

bool Catan::canMoveShipTo(int fromX, int fromY, int toX, int toY) {
    if (!canMoveShip(fromX, fromY) || (fromX == toX && fromY == toY)) return false;
    auto& ship = cell(fromX, fromY);
    ship->setPlayer(PlayerNum::NONE);
    ship->setBuildingType(BuildingType::ROAD);
    const bool valid = canBuild(BuildingType::SHIP, toX, toY);
    ship->setPlayer(cur_player);
    ship->setBuildingType(BuildingType::SHIP);
    return valid;
}

bool Catan::movePirate(int hex) {
    if (!hasSea() || hex < -1 || hex >= getHexCount() || hex == pirate_hex_ ||
        (hex >= 0 && (isFog(hex) || !isWater(hexes[hex]->getResource())))) return false;
    pirate_hex_ = hex;
    return true;
}

bool Catan::playKnightPirate(int hex) {
    if (players[cur_player]->getDevCards()[DevelopmentCard::KNIGHT] <= 0 || !movePirate(hex))
        return false;
    awardKnight();
    return true;
}

bool Catan::playKnightRobbers(int hex) {
    if (players[cur_player]->getDevCards()[DevelopmentCard::KNIGHT] <= 0 || !moveRobbers(hex))
        return false;
    awardKnight();
    return true;
}

void Catan::awardKnight() {
    players[cur_player]->incrArmy();
    if (players[cur_player]->getKnightsNum() > knights_record)
        setKnightRecord(knights_record = players[cur_player]->getKnightsNum());
    players[cur_player]->delDevCard(DevelopmentCard::KNIGHT);
}

std::vector<PlayerNum> Catan::raiderVictims(bool pirate) const {
    std::set<PlayerNum> candidates;
    if (pirate) {
        if (!hasSea() || pirate_hex_ < 0) return {};
        for (const auto& entry : topology_->edges()) {
            const auto& edge = entry.second;
            if (std::find(edge.hexes.begin(), edge.hexes.end(), pirate_hex_) == edge.hexes.end()) continue;
            const auto& route = cell(entry.first.first, entry.first.second);
            if (route->getType() == BuildingType::SHIP) candidates.insert(route->getPlayer());
        }
    } else {
        if (robbers_hex < 0) return {};
        for (const auto& vertex : hexes[robbers_hex]->vertexes)
            candidates.insert(cell(vertex.first, vertex.second)->getPlayer());
    }
    std::vector<PlayerNum> result;
    for (auto player : candidates) {
        if (player == PlayerNum::NONE || player == cur_player) continue;
        int cards = 0;
        for (int r = 1; r <= TERRITORIESNUM; ++r)
            cards += players[player]->getResourceNum(static_cast<Resource>(r));
        if (cards > 0) result.push_back(player);
    }
    return result;
}

Resource Catan::stealFrom(PlayerNum victim, bool pirate) {
    const auto victims = raiderVictims(pirate);
    if (std::find(victims.begin(), victims.end(), victim) == victims.end()) return Resource::NONE;
    int total = 0;
    for (int r = 1; r <= TERRITORIESNUM; ++r)
        total += players[victim]->getResourceNum(static_cast<Resource>(r));
    int choice = random.getRandomNumberFromTo(1, total);
    for (int r = 1; r <= TERRITORIESNUM; ++r) {
        const auto resource = static_cast<Resource>(r);
        choice -= players[victim]->getResourceNum(resource);
        if (choice <= 0) {
            players[victim]->getResource(resource, 1);
            players[cur_player]->giveResource(resource, 1);
            return resource;
        }
    }
    return Resource::NONE;
}

int Catan::findRoadsRecord(const std::unique_ptr<Cell> &v) {
    if (v->getPlayer() != cur_player && v->getPlayer() != PlayerNum::NONE) return -1;
    if (v->marked) return 0;


    v->marked = true;
    std::vector<int> roadsNum(3);
    int numR = v->getRoadsNum();

    for (int i = 0; i < numR; i++) {
        int rx = v->getRoad(i).first;
        int ry = v->getRoad(i).second;

        if (cell(rx, ry)->marked || cell(rx, ry)->getPlayer() != cur_player) {
            continue;
        }
        cell(rx, ry)->marked = true;

        for (int k = 0; k < 2; k++) {
            int vx = cell(rx, ry)->getVertex(k).first;
            int vy = cell(rx, ry)->getVertex(k).second;
            if (cell(vx, vy) == v || cell(vx, vy)->marked) continue;
            roadsNum[i] += findRoadsRecord(cell(vx, vy)) + 1;
        }
    }

    int sum = 0;
    std::vector<int> sumRoads(3);
    int maxRoadsNum = 0;
    sumRoads[0] = roadsNum[0] + roadsNum[1];
    sumRoads[1] = roadsNum[0] + roadsNum[2];
    sumRoads[2] = roadsNum[2] + roadsNum[1];
    sum = std::max(sumRoads[0], std::max(sumRoads[1], sumRoads[2]));
    if (sum > roads_record) {
        setRoadsRecord(sum);
    }

    for (auto roads : roadsNum) {
        if (roads > maxRoadsNum) maxRoadsNum = roads;
    }

    return maxRoadsNum;
}

const std::unique_ptr<Cell>& Catan::getStart(const std::unique_ptr<Cell> &v, int x, int y, int dir) {
    if (y + dir*2 < 0 || cell(x, y + dir) == nullptr || cell(x, y + dir)->marked ||
        cell(x, y + dir)->getPlayer() != cur_player || cell(x, y + dir * 2) == nullptr ||
        (cell(x, y + dir * 2)->getPlayer() != cur_player &&
        cell(x, y + dir * 2)->getPlayer() != PlayerNum::NONE)) {
        if (dir == 1) return v;
        int numR = v->getRoadsNum();
        int cnt = 0;
        for (int i = 0; i < numR; i++) {
            int rx = v->getRoad(i).first;
            int ry = v->getRoad(i).second;
            if (cell(rx, ry)->getPlayer() == cur_player) cnt++;
        }
        if (cnt >= 2) return getStart(cell(x, y + 2), x, y + 2, 1);
        return v;
    }

    return getStart(cell(x, y + dir * 2), x, y + dir * 2, dir);
}

void Catan::clearMarks() {
    for (int x = 0; x < FIELDHEIGHT; x++) {
        for (int y = 0; y < FIELDWIDTH; y++) {
            if (cell(x, y) != nullptr) {
                cell(x, y)->marked = false;
            }
        }
    }
}

void Catan::updateRoadsRecord() {
    if (hasSea()) {
        std::vector<int> lengths(static_cast<size_t>(gamersNum + 1), 0);
        for (int p = 1; p <= gamersNum; ++p) {
            const auto owner = playersIDs[p];
            std::set<Coordinate> used;
            const auto walk = [&](const auto& self, Coordinate vertex,
                                  BuildingType previous, int length) -> int {
                int best = length;
                const auto& node = cell(vertex.first, vertex.second);
                if (length && node->getPlayer() != PlayerNum::NONE &&
                    node->getPlayer() != owner) return best;
                for (const auto& edge : node->roads) {
                    const auto& route = cell(edge.first, edge.second);
                    if (route->getPlayer() != owner || used.count(edge)) continue;
                    if (previous != BuildingType::NONE && previous != route->getType() &&
                        node->getPlayer() != owner) continue;
                    const auto next = route->vertexes[0] == vertex ? route->vertexes[1] : route->vertexes[0];
                    used.insert(edge);
                    best = std::max(best, self(self, next, route->getType(), length + 1));
                    used.erase(edge);
                }
                return best;
            };
            for (const auto& entry : topology_->vertices())
                lengths[static_cast<size_t>(p)] = std::max(lengths[static_cast<size_t>(p)],
                    walk(walk, entry.first, BuildingType::NONE, 0));
        }
        int best = 4;
        for (int p = 1; p <= gamersNum; ++p) best = std::max(best, lengths[static_cast<size_t>(p)]);
        PlayerNum holder = PlayerNum::NONE;
        if (best >= 5) {
            if (last_roads_record_holder != PlayerNum::NONE &&
                lengths[static_cast<size_t>(last_roads_record_holder)] == best) {
                holder = last_roads_record_holder;
            } else {
                for (int p = 1; p <= gamersNum; ++p) {
                    if (lengths[static_cast<size_t>(p)] != best) continue;
                    if (holder != PlayerNum::NONE) {
                        holder = PlayerNum::NONE;
                        break;
                    }
                    holder = playersIDs[p];
                }
            }
        }
        if (holder != last_roads_record_holder) {
            if (last_roads_record_holder != PlayerNum::NONE)
                players[last_roads_record_holder]->decrVictoryPoints(2);
            if (holder != PlayerNum::NONE) players[holder]->giveVictoryPoints(2);
            last_roads_record_holder = holder;
        }
        roads_record = best;
        return;
    }
    int maybeRecord;

    for (int vx = 0; vx < FIELDHEIGHT; vx += 2) {
        for (int vy = 0; vy < FIELDWIDTH; vy += 2) {
            if (cell(vx, vy) == nullptr || cell(vx, vy)->marked ||
                cell(vx, vy)->getPlayer() != cur_player) continue;
            maybeRecord = findRoadsRecord(getStart(cell(vx, vy), vx, vy, -1));
            if (maybeRecord > roads_record) {
                setRoadsRecord(maybeRecord);
            }
        }
    }

    clearMarks();
}

Resource Catan::setRobbers(int hex_num) {
    if (!moveRobbers(hex_num)) return Resource::NONE;
    const auto victims = raiderVictims(false);
    return victims.empty() ? Resource::NONE : stealFrom(victims.front(), false);
}

bool Catan::moveRobbers(int hex_num) {
    if (hex_num < 0 || hex_num >= getHexCount() || isFog(hex_num) ||
        isWater(hexes[hex_num]->getResource()) || hex_num == robbers_hex)
        return false;
    if (robbers_hex >= 0) hexes[robbers_hex]->moveRobbers();
    hexes[hex_num]->moveRobbers();
    robbers_hex = hex_num;
    return true;
}

int Catan::getRobbersIndx() const {
    return robbers_hex;
}

void Catan::changeCurPlayer(PlayerNum new_player) {
    cur_player = new_player;
}

void Catan::giveResources(int cubes_num) {
    for (int i = 0; i < getHexCount(); i++) {
        if (isFog(i) || isWater(hexes[i]->getResource())) continue;
        if (cubes_num != hexes[i]->getNum() || hexes[i]->robbersIsHere()) continue;
        for (int j = 0; j < HEXVERTNUM; j++) {
            int vx = hexes[i]->getVertex(j).first;
            int vy = hexes[i]->getVertex(j).second;
            if (cell(vx, vy)->getPlayer() != PlayerNum::NONE) {
                int re_num = 1;
                if (cell(vx, vy)->getType() == BuildingType::CITY) {
                    re_num = 2;
                }
                const auto player = cell(vx, vy)->getPlayer();
                if (hexes[i]->getResource() == Resource::GOLD) pending_gold_[player] += re_num;
                else players[player]->giveResource(hexes[i]->getResource(), re_num);
            }
        }
    }
}

void Catan::giveStartingResources(int vertex_x, int vertex_y) {
    for (size_t index = 0; index < hexes.size(); ++index) {
        const auto& hex = hexes[index];
        if (isFog(static_cast<int>(index)) || hex->robbersIsHere() || isWater(hex->getResource())) continue;
        for (int i = 0; i < HEXVERTNUM; ++i) {
            const auto vertex = hex->getVertex(i);
            if (vertex.first == vertex_x && vertex.second == vertex_y) {
                if (hex->getResource() == Resource::GOLD) ++pending_gold_[cur_player];
                else players[cur_player]->giveResource(hex->getResource(), 1);
                break;
            }
        }
    }
}

int Catan::getPlayerResNum(PlayerNum playerID, Resource re) const {
    return players[playerID]->getResourceNum(re);
}

const std::unordered_map<Resource, int>& Catan::getPlayerResources(PlayerNum playerID) const {
    return players[playerID]->getResources();
}

bool Catan::trade(Resource re_for_trade, Resource need_re) {
    if (re_for_trade < Resource::WOOL || re_for_trade > Resource::WHEAT ||
        need_re < Resource::WOOL || need_re > Resource::WHEAT ||
        re_for_trade == need_re) {
        return false;
    }
    TradeAmounts amounts{};
    amounts[static_cast<int>(re_for_trade) - 1] = -tradeRate(cur_player, re_for_trade);
    amounts[static_cast<int>(need_re) - 1] = 1;
    return trade(amounts);
}

bool Catan::canOfferTrade(const TradeAmounts& amounts) const {
    const auto player = players.find(cur_player);
    if (player == players.end() || !player->second) return false;
    bool giving = false;
    bool receiving = false;
    for (int i = 0; i < TERRITORIESNUM; ++i) {
        const long long amount = amounts[i];
        const long long remaining = player->second->getResourceNum(static_cast<Resource>(i + 1)) + amount;
        if (remaining < 0 || remaining > std::numeric_limits<int>::max()) return false;
        giving = giving || amount < 0;
        receiving = receiving || amount > 0;
    }
    return giving && receiving;
}

bool Catan::canTrade(const TradeAmounts& amounts, PlayerNum partner) const {
    if (!canOfferTrade(amounts) || partner == cur_player) return false;
    if (partner != PlayerNum::NONE) {
        const auto other = players.find(partner);
        if (other == players.end() || !other->second) return false;
        for (int i = 0; i < TERRITORIESNUM; ++i) {
            const long long remaining = static_cast<long long>(
                other->second->getResourceNum(static_cast<Resource>(i + 1))) - amounts[i];
            if (remaining < 0 || remaining > std::numeric_limits<int>::max()) return false;
        }
        return true;
    }
    long long offered = 0;
    long long requested = 0;
    for (int i = 0; i < TERRITORIESNUM; ++i) {
        const long long amount = amounts[i];
        if (amount < 0) {
            const int rate = tradeRate(cur_player, static_cast<Resource>(i + 1));
            if (-amount % rate != 0) return false;
            offered += -amount / rate;
        } else {
            requested += amount;
        }
    }
    return offered == requested;
}

bool Catan::trade(const TradeAmounts& amounts, PlayerNum partner) {
    if (!canTrade(amounts, partner)) return false;
    for (int i = 0; i < TERRITORIESNUM; ++i) {
        const auto resource = static_cast<Resource>(i + 1);
        players.at(cur_player)->giveResource(resource, amounts[i]);
        if (partner != PlayerNum::NONE)
            players.at(partner)->getResource(resource, amounts[i]);
    }
    return true;
}

int Catan::tradeRate(PlayerNum player, Resource resource) const {
    int rate = 4;
    if (player == PlayerNum::NONE || resource < Resource::WOOL || resource > Resource::WHEAT)
        return rate;
    for (const auto& harbor : harbors) {
        if (!isHarborVisible(harbor)) continue;
        const auto& first = cell(harbor.first.first, harbor.first.second);
        const auto& second = cell(harbor.second.first, harbor.second.second);
        const auto ownsBuilding = [player](const std::unique_ptr<Cell>& vertex) {
            return vertex && vertex->getPlayer() == player &&
                   (vertex->getType() == BuildingType::VILLAGE ||
                    vertex->getType() == BuildingType::CITY);
        };
        if (!ownsBuilding(first) && !ownsBuilding(second)) continue;
        if (harbor.resource == resource) return 2;
        if (harbor.resource == Resource::NONE) rate = 3;
    }
    return rate;
}

const std::vector<Harbor>& Catan::getHarbors() const {
    return harbors;
}

bool Catan::isHarborVisible(const Harbor& harbor) const {
    for (int i = 0; i < getHexCount(); ++i) {
        const auto corner = hexes[static_cast<size_t>(i)]->getVertex(0);
        if (Coordinate{corner.first - 1, corner.second - 2} == harbor.hexCenter)
            return !isFog(i);
    }
    return false;
}

const std::unordered_map<DevelopmentCard, int>& Catan::getPlayerDevCards(PlayerNum playerID) const {
    return players[playerID]->getDevCards();
}

std::vector<int> Catan::getVictoryPoints() const {
    std::vector<int> VP;
    for (int i = 1; i <= gamersNum; i++) {
        auto playerID = playersIDs[i];
        VP.push_back(players[playerID]->getVictoryPoints());
    }
    return VP;
}

ScoreBreakdown Catan::getScoreBreakdown(PlayerNum player) const {
    ScoreBreakdown score;
    for (const auto& row : field) {
        for (const auto& cell : row) {
            if (!cell || cell->getPlayer() != player) continue;
            if (cell->getType() == BuildingType::VILLAGE) ++score.villages;
            if (cell->getType() == BuildingType::CITY) ++score.cities;
        }
    }
    score.longestRoute = last_roads_record_holder == player ? 2 : 0;
    score.largestArmy = last_knights_record_holder == player ? 2 : 0;
    // Played victory cards are the only points not represented on the board or by an award.
    score.victoryCards = players.at(player)->getVictoryPoints() - score.villages -
                        2 * score.cities - score.longestRoute - score.largestArmy;
    return score;
}

DevelopmentCard Catan::buildDevCard() {
    if (getPlayerCardNum(Resource::ORE) < 1 ||
        getPlayerCardNum(Resource::WHEAT) < 1 ||
        getPlayerCardNum(Resource::WOOL) < 1) {
        return DevelopmentCard::NONE;
    }
    auto card = static_cast<DevelopmentCard>(random.getRandomNumberFromTo(1, 5));
    players[cur_player]->giveDevCard(card);
    return card;
}

void Catan::playDevCard(DevelopmentCard card, int extraData) {
    if (card == DevelopmentCard::KNIGHT) {
        setRobbers(extraData);
        players[cur_player]->incrArmy();
        if (players[cur_player]->getKnightsNum() > knights_record) {
            setKnightRecord(knights_record = players[cur_player]->getKnightsNum());
        }
    }
    if (card == DevelopmentCard::VICTORY_POINT) {
        players[cur_player]->giveVictoryPoints(1);
    }
    if (card == DevelopmentCard::INVENTION) {
        auto re1 = static_cast<Resource>(random.getRandomNumberFromTo(1, TERRITORIESNUM));
        auto re2 = static_cast<Resource>(random.getRandomNumberFromTo(1, TERRITORIESNUM));
        players[cur_player]->giveResource(re1, 1);
        players[cur_player]->giveResource(re2, 1);
    }
    if (card == DevelopmentCard::ROAD_BUILDING) {
        if (hasSea()) free_routes_ = 2;
        else {
            players[cur_player]->giveResource(Resource::TREE, 2);
            players[cur_player]->giveResource(Resource::CLAY, 2);
        }
    }
    if (card == DevelopmentCard::MONOPOLY) {
        auto re = static_cast<Resource>(extraData);
        for (int intPlayer = 1; intPlayer <= gamersNum; intPlayer++) {
            auto player = static_cast<PlayerNum>(intPlayer);
            if (player == cur_player) continue;
            int reNum = players[player]->checkResourceNum(re);
            players[player]->getResource(re, reNum);
            players[cur_player]->giveResource(re, reNum);
        }
    }
    players[cur_player]->delDevCard(card);
}

int Catan::getRoadsRecord() const {
    return roads_record;
}

PlayerNum Catan::getRoadsRecordHolder() const {
    return last_roads_record_holder;
}

void Catan::setRoadsRecord(int new_record) {
    players[last_roads_record_holder]->decrVictoryPoints(2);
    players[cur_player]->giveVictoryPoints(2);
    last_roads_record_holder = cur_player;
    roads_record = new_record;
}

void Catan::setKnightRecord(int new_record) {
    players[last_knights_record_holder]->decrVictoryPoints(2);
    players[cur_player]->giveVictoryPoints(2);
    last_knights_record_holder = cur_player;
    knights_record = new_record;
}

bool Catan::isFinished() {
    for(int i = 1; i <= gamersNum; i++) {
        if (players[playersIDs[i]]->getVictoryPoints() >= 10) return true;
    }
    return false;
}

void Catan::save(std::ostream& out) const {
    out << 2 << ' ' << gamersNum << ' ' << static_cast<int>(layout_) << '\n';
    out << static_cast<int>(cur_player) << ' ' << is_beginning << ' ' << robbers_hex << ' '
        << pirate_hex_ << ' ' << free_routes_ << ' ' << ship_moved_ << ' '
        << last_setup_village_.first << ' ' << last_setup_village_.second << ' '
        << static_cast<int>(last_roads_record_holder) << ' ' << roads_record << ' '
        << static_cast<int>(last_knights_record_holder) << ' ' << knights_record << '\n';
    out << hexes.size() << '\n';
    for (const auto& hex : hexes)
        out << static_cast<int>(hex->re) << ' ' << hex->num << ' ' << hex->robbers << '\n';
    out << getFieldHeight() << ' ' << getFieldWidth() << '\n';
    for (const auto& row : field) {
        for (const auto& item : row) {
            if (item) out << static_cast<int>(item->type) << ' ' << static_cast<int>(item->player) << ' ';
            else out << -1 << ' ' << 0 << ' ';
        }
        out << '\n';
    }
    out << harbors.size() << '\n';
    for (const auto& harbor : harbors) out << static_cast<int>(harbor.resource) << ' ';
    out << '\n';
    for (int id = 0; id <= gamersNum; ++id) {
        const auto& player = players.at(static_cast<PlayerNum>(id));
        out << player->victory_points << ' ' << player->knights << ' ';
        for (int resource = 1; resource <= TERRITORIESNUM; ++resource)
            out << player->getResourceNum(static_cast<Resource>(resource)) << ' ';
        for (int card = 1; card <= 5; ++card) {
            const auto it = player->dev_cards.find(static_cast<DevelopmentCard>(card));
            out << (it == player->dev_cards.end() ? 0 : it->second) << ' ';
        }
        const auto gold = pending_gold_.find(static_cast<PlayerNum>(id));
        out << (gold == pending_gold_.end() ? 0 : gold->second) << '\n';
    }
    out << new_ships_.size() << '\n';
    for (const auto& position : new_ships_) out << position.first << ' ' << position.second << '\n';
    out << fog_.size() << '\n';
    for (bool hidden : fog_) out << hidden << ' ';
    out << '\n';
}

bool Catan::load(std::istream& in) {
    int version, savedPlayers, savedLayout;
    if (!(in >> version >> savedPlayers >> savedLayout) || (version != 1 && version != 2) ||
        savedPlayers != gamersNum || savedLayout != static_cast<int>(layout_)) return false;

    int player, beginning, moved, roadsHolder, knightsHolder;
    if (!(in >> player >> beginning >> robbers_hex >> pirate_hex_ >> free_routes_ >> moved
          >> last_setup_village_.first >> last_setup_village_.second
          >> roadsHolder >> roads_record >> knightsHolder >> knights_record) ||
        player < 1 || player > gamersNum || beginning < 0 || beginning > 1 ||
        moved < 0 || moved > 1 || robbers_hex < -1 || robbers_hex >= getHexCount() ||
        pirate_hex_ < -1 || pirate_hex_ >= getHexCount() || free_routes_ < 0 || free_routes_ > 2 ||
        roadsHolder < 0 || roadsHolder > gamersNum || knightsHolder < 0 || knightsHolder > gamersNum ||
        roads_record < 0 || roads_record > 10000 || knights_record < 0 || knights_record > 10000)
        return false;
    cur_player = static_cast<PlayerNum>(player);
    is_beginning = beginning;
    ship_moved_ = moved;
    last_roads_record_holder = static_cast<PlayerNum>(roadsHolder);
    last_knights_record_holder = static_cast<PlayerNum>(knightsHolder);

    size_t count;
    if (!(in >> count) || count != hexes.size()) return false;
    for (size_t i = 0; i < count; ++i) {
        int resource, number, robber;
        const auto corner = hexes[i]->getVertex(0);
        const Coordinate center{corner.first - 1, corner.second - 2};
        const bool oldHopeTundra = layout_ == MapLayout::HOPE_ISLAND && !legacy_hope_island_ &&
            (center == Coordinate{5, 18} || center == Coordinate{9, 14});
        if (!(in >> resource >> number >> robber) || resource < 0 ||
            resource > static_cast<int>(Resource::ORIGINAL_DESERT) || resource == RANDOM_FOG_RESOURCE ||
            number < 0 || number > 12 || robber != static_cast<int>(i == static_cast<size_t>(robbers_hex)) ||
            (isWater(resource) != isWater(hexes[i]->re) &&
             !(oldHopeTundra && resource == static_cast<int>(Resource::TUNDRA)) &&
             (i >= random_fog_.size() || !random_fog_[i]))) return false;
        hexes[i]->re = static_cast<Resource>(resource);
        hexes[i]->num = number;
        hexes[i]->robbers = robber;
    }
    if ((robbers_hex >= 0 && isWater(hexes[static_cast<size_t>(robbers_hex)]->re)) ||
        (pirate_hex_ >= 0 && !isWater(hexes[static_cast<size_t>(pirate_hex_)]->re))) return false;

    int height, width;
    if (!(in >> height >> width) || height != getFieldHeight() || width != getFieldWidth()) return false;
    for (auto& row : field) {
        for (auto& item : row) {
            int type, owner;
            if (!(in >> type >> owner) || owner < 0 || owner > gamersNum) return false;
            if (!item) {
                if (type != -1 || owner != 0) return false;
                continue;
            }
            const bool vertex = item->type == BuildingType::VILLAGE;
            if ((vertex && type != static_cast<int>(BuildingType::VILLAGE) &&
                 type != static_cast<int>(BuildingType::CITY)) ||
                (!vertex && type != static_cast<int>(BuildingType::ROAD) &&
                 type != static_cast<int>(BuildingType::SHIP)) ||
                (owner == 0 && (type == static_cast<int>(BuildingType::CITY) ||
                                type == static_cast<int>(BuildingType::SHIP)))) return false;
            item->type = static_cast<BuildingType>(type);
            item->player = static_cast<PlayerNum>(owner);
        }
    }

    if (!(in >> count)) return false;
    if (layout_ == MapLayout::PROMISED_LAND && !legacy_promised_land_ &&
        count == 5 && harbors.size() == 6)
        harbors.resize(count);
    if (count != harbors.size()) return false;
    for (auto& harbor : harbors) {
        int resource;
        if (!(in >> resource) || resource < 0 || resource > TERRITORIESNUM) return false;
        harbor.resource = static_cast<Resource>(resource);
    }
    for (int id = 0; id <= gamersNum; ++id) {
        auto& current = players.at(static_cast<PlayerNum>(id));
        if (!(in >> current->victory_points >> current->knights) ||
            current->victory_points < -100 || current->victory_points > 10000 ||
            current->knights < 0 || current->knights > 10000) return false;
        for (int resource = 1; resource <= TERRITORIESNUM; ++resource) {
            int amount;
            if (!(in >> amount) || amount < 0 || amount > 10000) return false;
            current->cards[static_cast<Resource>(resource)] = amount;
        }
        for (int card = 1; card <= 5; ++card) {
            int amount;
            if (!(in >> amount) || amount < 0 || amount > 10000) return false;
            current->dev_cards[static_cast<DevelopmentCard>(card)] = amount;
        }
        int gold;
        if (!(in >> gold) || gold < 0 || gold > 10000) return false;
        pending_gold_[static_cast<PlayerNum>(id)] = gold;
    }
    if (!(in >> count) || count > static_cast<size_t>(height * width)) return false;
    new_ships_.clear();
    for (size_t i = 0; i < count; ++i) {
        int x, y;
        if (!(in >> x >> y) || x < 0 || x >= height || y < 0 || y >= width ||
            !cell(x, y) || cell(x, y)->type != BuildingType::SHIP ||
            !new_ships_.insert({x, y}).second) return false;
    }
    if (version == 2) {
        if (!(in >> count) || count != fog_.size()) return false;
        for (size_t i = 0; i < count; ++i) {
            int hidden;
            if (!(in >> hidden) || hidden < 0 || hidden > 1 ||
                (hidden && layout_ != MapLayout::FOG &&
                 !((layout_ == MapLayout::LOST_OASES || layout_ == MapLayout::PROMISED_LAND ||
                    layout_ == MapLayout::SANNIKOV || layout_ == MapLayout::HOPE_ISLAND) && fog_[i]) &&
                 (i >= random_fog_.size() || !random_fog_[i]))) return false;
            fog_[i] = hidden;
        }
        if ((robbers_hex >= 0 && isFog(robbers_hex)) || (pirate_hex_ >= 0 && isFog(pirate_hex_))) return false;
        if (hasSea()) updateTopology();
    } else if (layout_ == MapLayout::FOG || layout_ == MapLayout::LOST_OASES ||
               layout_ == MapLayout::PROMISED_LAND || layout_ == MapLayout::SANNIKOV ||
               layout_ == MapLayout::HOPE_ISLAND ||
               std::any_of(random_fog_.begin(), random_fog_.end(), [](bool hidden) { return hidden; }))
        return false;
    discoveries_.clear();
    return true;
}

}
