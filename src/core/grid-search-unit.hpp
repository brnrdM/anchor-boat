#pragma once

#include <utility>
#include <vector>

#include "core/battle-units.hpp"

class TerrainGrid;

/**
 * @brief Shared grid-search state and path plumbing for concrete units.
 */
class GridSearchUnit : public AbstractUnit {
 protected:
  GridSearchUnit(int pos_x, int pos_y, int target_x, int target_y);

  /**
   * @brief Validate the endpoints and reset all shared search state.
   * @return False when an endpoint is not walkable.
   */
  bool initialize_search(const TerrainGrid& terrain);

  int index(int x, int y) const;
  bool in_bounds(int x, int y) const;
  bool is_discovered(int x, int y) const;
  bool is_closed(int x, int y) const;
  int cost_at(int x, int y) const;
  std::pair<int, int> parent_of(int x, int y) const;

  /** Mark one tile expanded and record its parent. */
  void mark_expanded(int x, int y);

  /** Build the history path from the target through parent links. */
  void reconstruct_path();

  /** Snapshot fields common to every algorithm; callers add their frontier. */
  SearchSnapshot snapshot_base(GridAlgorithm algorithm) const;

  int _width = 0;
  int _height = 0;
  std::vector<int> _cost;
  std::vector<int> _parent;
  std::vector<bool> _closed;
  std::vector<SearchClosedEntry> _closed_entries;
  std::pair<int, int> _last_expanded{-1, -1};
};
