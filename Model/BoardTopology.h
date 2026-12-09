#pragma once

#include <array>
#include <map>
#include <utility>
#include <vector>

namespace Board {

using Coordinate = std::pair<int, int>;

struct TerrainHex {
    Coordinate center;
    bool land;
    bool hidden = false;
};

struct TopologyVertex {
    Coordinate position;
    std::vector<Coordinate> edges;
    bool touchesLand = false;
};

struct TopologyEdge {
    Coordinate position;
    std::array<Coordinate, 2> vertices;
    std::vector<int> hexes;
    bool allowsRoad = false;
    bool allowsShip = false;
};

class BoardTopology {
public:
    explicit BoardTopology(const std::vector<TerrainHex>& hexes);

    const std::map<Coordinate, TopologyVertex>& vertices() const;
    const std::map<Coordinate, TopologyEdge>& edges() const;
    const std::vector<int>& neighbors(int hex) const;

private:
    std::map<Coordinate, TopologyVertex> vertices_;
    std::map<Coordinate, TopologyEdge> edges_;
    std::vector<std::vector<int>> neighbors_;
};

} // namespace Board
