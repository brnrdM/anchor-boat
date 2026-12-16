#include "core/grid-search-unit.hpp"

#include <algorithm>
#include <cstddef>

#include "core/terrain.hpp"

GridSearchUnit::GridSearchUnit(int pos_x, int pos_y, int target_x, int target_y)
    : AbstractUnit(pos_x, pos_y, target_x, target_y) {}

bool GridSearchUnit::initialize_search(const TerrainGrid& terrain) {
  _width = terrain.tile_width;
  _height = terrain.tile_height;
  const std::size_t count = static_cast<std::size_t>(_width) *
                            static_cast<std::size_t>(terrain.tile_height);
  _cost.assign(count, -1);
  _parent.assign(count, -1);
  _closed.assign(count, false);
  _closed_entries.clear();
  _history.clear();
  _last_expanded = {-1, -1};
  _path_index = 0;

  if (!terrain.is_walkable(pos_x, pos_y) ||
      !terrain.is_walkable(target_x, target_y)) {
    _state = State::Failed;
    return false;
  }

  _state = State::Searching;
  return true;
}

int GridSearchUnit::index(int x, int y) const {
  return y * _width + x;
}

bool GridSearchUnit::in_bounds(int x, int y) const {
  return x >= 0 && y >= 0 && x < _width && y < _height;
}

bool GridSearchUnit::is_discovered(int x, int y) const {
  return in_bounds(x, y) && _cost[static_cast<std::size_t>(index(x, y))] >= 0;
}

bool GridSearchUnit::is_closed(int x, int y) const {
  return in_bounds(x, y) && _closed[static_cast<std::size_t>(index(x, y))];
}

int GridSearchUnit::cost_at(int x, int y) const {
  return _cost[static_cast<std::size_t>(index(x, y))];
}

std::pair<int, int> GridSearchUnit::parent_of(int x, int y) const {
  if (!in_bounds(x, y)) {
    return {-1, -1};
  }
  const int parent = _parent[static_cast<std::size_t>(index(x, y))];
  return parent < 0 ? std::pair<int, int>{-1, -1}
                    : std::pair<int, int>{parent % _width, parent / _width};
}

void GridSearchUnit::mark_expanded(int x, int y) {
  const int tile = index(x, y);
  _closed[static_cast<std::size_t>(tile)] = true;
  _last_expanded = {x, y};
  const std::pair<int, int> parent = parent_of(x, y);
  _closed_entries.push_back({x, y, cost_at(x, y), parent.first, parent.second});
}

void GridSearchUnit::reconstruct_path() {
  _history.clear();

  int current = index(target_x, target_y);
  while (current >= 0) {
    _history.emplace_back(current % _width, current / _width);
    current = _parent[static_cast<std::size_t>(current)];
  }
  std::reverse(_history.begin(), _history.end());

  _path_index = 1;
  _state = _history.size() <= 1 ? State::Finished : State::Moving;
}

SearchSnapshot GridSearchUnit::snapshot_base(GridAlgorithm algorithm) const {
  SearchSnapshot view;
  view.state = _state;
  view.algorithm = algorithm;
  view.expanded = _last_expanded;
  view.closed = _closed_entries;
  return view;
}
