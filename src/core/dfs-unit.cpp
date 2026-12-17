#include "core/dfs-unit.hpp"

#include <array>
#include <cstddef>

#include "core/terrain.hpp"

DfsUnit::DfsUnit(int pos_x, int pos_y, int target_x, int target_y)
    : GridSearchUnit(pos_x, pos_y, target_x, target_y) {}

DfsUnit::State DfsUnit::step_algorithm(const TerrainGrid& terrain) {
  if (_state == State::Finished || _state == State::Failed ||
      _state == State::Moving) {
    return _state;
  }
  if (_state == State::Ready) {
    _open.clear();
    if (!initialize_search(terrain)) {
      return _state;
    }
    const int start = index(pos_x, pos_y);
    _cost[static_cast<std::size_t>(start)] = 0;
    _open.push_back({pos_x, pos_y});
  }
  if (_open.empty()) {
    _state = State::Failed;
    return _state;
  }

  const std::pair<int, int> node = _open.back();
  _open.pop_back();
  mark_expanded(node.first, node.second);

  if (node.first == target_x && node.second == target_y) {
    reconstruct_path();
    return _state;
  }

  static constexpr std::array<int, 4> kDx{0, 0, -1, 1};
  static constexpr std::array<int, 4> kDy{-1, 1, 0, 0};
  const int tile = index(node.first, node.second);
  const int next_depth = cost_at(node.first, node.second) + 1;

  for (int direction = 0; direction < 4; ++direction) {
    const int x = node.first + kDx[direction];
    const int y = node.second + kDy[direction];
    if (!terrain.is_walkable(x, y) || is_discovered(x, y)) {
      continue;
    }

    const int neighbour = index(x, y);
    _cost[static_cast<std::size_t>(neighbour)] = next_depth;
    _parent[static_cast<std::size_t>(neighbour)] = tile;
    _open.push_back({x, y});
  }

  if (_open.empty()) {
    _state = State::Failed;
  }
  return _state;
}

SearchSnapshot DfsUnit::snapshot() const {
  SearchSnapshot view = snapshot_base(GridAlgorithm::Dfs);

  for (auto it = _open.rbegin(); it != _open.rend(); ++it) {
    const int depth = cost_at(it->first, it->second);
    view.open.push_back({it->first, it->second, depth, -1, depth});
  }
  return view;
}
