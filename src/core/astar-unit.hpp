#pragma once

#include <queue>

#include "core/grid-search-unit.hpp"

// A* search on the terrain grid.
class AStarUnit final : public GridSearchUnit {
 public:
  AStarUnit(int pos_x, int pos_y, int target_x, int target_y);

  State step_algorithm(const TerrainGrid& terrain) override;
  GridAlgorithm algorithm() const override { return GridAlgorithm::AStar; }
  SearchSnapshot snapshot() const override;

 private:
  struct OpenNode {
    int x;
    int y;
    int f;
  };

  struct FartherFirst {
    bool operator()(const OpenNode& lhs, const OpenNode& rhs) const {
      if (lhs.f != rhs.f) {
        return lhs.f > rhs.f;
      }
      if (lhs.y != rhs.y) {
        return lhs.y > rhs.y;
      }
      return lhs.x > rhs.x;
    }
  };

  int heuristic(int x, int y) const;
  std::priority_queue<OpenNode, std::vector<OpenNode>, FartherFirst> _open;
};
