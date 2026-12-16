#pragma once

#include <queue>

#include "core/grid-search-unit.hpp"

// Cheapest-first search without a heuristic.
class DijkstraUnit final : public GridSearchUnit {
 public:
  DijkstraUnit(int pos_x, int pos_y, int target_x, int target_y);

  State step_algorithm(const TerrainGrid& terrain) override;
  GridAlgorithm algorithm() const override { return GridAlgorithm::Dijkstra; }
  SearchSnapshot snapshot() const override;

 private:
  struct OpenNode {
    int x;
    int y;
    int g;
  };

  struct FartherFirst {
    bool operator()(const OpenNode& lhs, const OpenNode& rhs) const {
      if (lhs.g != rhs.g) {
        return lhs.g > rhs.g;
      }
      if (lhs.y != rhs.y) {
        return lhs.y > rhs.y;
      }
      return lhs.x > rhs.x;
    }
  };

  std::priority_queue<OpenNode, std::vector<OpenNode>, FartherFirst> _open;
};
