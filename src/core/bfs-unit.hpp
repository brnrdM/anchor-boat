#pragma once

#include <queue>
#include <utility>

#include "core/grid-search-unit.hpp"

// Breadth-first search with a first-in, first-out frontier.
class BfsUnit final : public GridSearchUnit {
 public:
  BfsUnit(int pos_x, int pos_y, int target_x, int target_y);

  State step_algorithm(const TerrainGrid& terrain) override;
  GridAlgorithm algorithm() const override { return GridAlgorithm::Bfs; }
  SearchSnapshot snapshot() const override;

 private:
  std::queue<std::pair<int, int>> _open;
};
