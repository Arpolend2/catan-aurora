#include "BoardTopology.h"

#include <algorithm>
#include <set>
#include <stdexcept>

namespace Board {

BoardTopology::BoardTopology(const std::vector<TerrainHex>& hexes)
    : neighbors_(hexes.size())
{
    const std::array<Coordinate, 6> offsets = {{
        {-1, 0}, {-1, 2}, {1, 2}, {1, 0}, {1, -2}, {-1, -2}
    }};
    std::set<Coordinate> centers;
    for (size_t i = 0; i < hexes.size(); ++i) {
        const auto center = hexes[i].center;
        const int alignment = ((center.first + center.second) % 4 + 4) % 4;
        if (center.first % 2 == 0 || center.second % 2 != 0 || alignment != 3 ||
            !centers.insert(center).second)
            throw std::invalid_argument("Invalid or duplicate hex coordinate");

        std::array<Coordinate, 6> corners;
        for (size_t j = 0; j < corners.size(); ++j) {
            corners[j] = {center.first + offsets[j].first, center.second + offsets[j].second};
            auto& vertex = vertices_[corners[j]];
            vertex.position = corners[j];
            vertex.touchesLand = vertex.touchesLand || (hexes[i].land && !hexes[i].hidden);
        }
        for (size_t j = 0; j < corners.size(); ++j) {
            auto first = corners[j];
            auto second = corners[(j + 1) % corners.size()];
            if (second < first) std::swap(first, second);
            const Coordinate position = {(first.first + second.first) / 2,
                                         (first.second + second.second) / 2};
            auto it = edges_.find(position);
            if (it == edges_.end()) {
                TopologyEdge edge;
                edge.position = position;
                edge.vertices = {{first, second}};
                it = edges_.emplace(position, edge).first;
                vertices_[first].edges.push_back(position);
                vertices_[second].edges.push_back(position);
            } else if (it->second.vertices[0] != first || it->second.vertices[1] != second ||
                       it->second.hexes.size() >= 2) {
                throw std::invalid_argument("Overlapping hex edges");
            }
            it->second.hexes.push_back(static_cast<int>(i));
        }
    }

    for (auto& entry : edges_) {
        auto& edge = entry.second;
        for (int index : edge.hexes) {
            edge.allowsRoad = edge.allowsRoad || (hexes[index].land && !hexes[index].hidden);
            edge.allowsShip = edge.allowsShip || (!hexes[index].land && !hexes[index].hidden);
        }
        if (edge.hexes.size() == 1 && !hexes[edge.hexes[0]].hidden) edge.allowsShip = true;
        if (edge.hexes.size() == 2) {
            neighbors_[edge.hexes[0]].push_back(edge.hexes[1]);
            neighbors_[edge.hexes[1]].push_back(edge.hexes[0]);
        }
    }
}

const std::map<Coordinate, TopologyVertex>& BoardTopology::vertices() const {
    return vertices_;
}

const std::map<Coordinate, TopologyEdge>& BoardTopology::edges() const {
    return edges_;
}

const std::vector<int>& BoardTopology::neighbors(int hex) const {
    return neighbors_.at(static_cast<size_t>(hex));
}

} // namespace Board
