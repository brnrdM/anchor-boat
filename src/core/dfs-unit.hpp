#pragma once

#include <utility>
#include <vector>

#include "core/grid-search-unit.hpp"

// Depth-first search with a last-in, first-out frontier.
class DfsUnit final : public GridSearchUnit {
 public:
  DfsUnit(int pos_x, int pos_y, int target_x, int target_y);

  State step_algorithm(const TerrainGrid& terrain) override;
  GridAlgorithm algorithm() const override { return GridAlgorithm::Dfs; }
  SearchSnapshot snapshot() const override;

 private:
  std::vector<std::pair<int, int>> _open;
};
