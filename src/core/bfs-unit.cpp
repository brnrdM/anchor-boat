#include "core/bfs-unit.hpp"

#include <array>
#include <cstddef>

#include "core/terrain.hpp"

BfsUnit::BfsUnit(int pos_x, int pos_y, int target_x, int target_y)
    : GridSearchUnit(pos_x, pos_y, target_x, target_y) {}

BfsUnit::State BfsUnit::step_algorithm(const TerrainGrid& terrain) {
  if (_state == State::Finished || _state == State::Failed ||
      _state == State::Moving) {
    return _state;
  }
  if (_state == State::Ready) {
    _open = {};
    if (!initialize_search(terrain)) {
      return _state;
    }
    const int start = index(pos_x, pos_y);
    _cost[static_cast<std::size_t>(start)] = 0;
    _open.push({pos_x, pos_y});
  }
  if (_open.empty()) {
    _state = State::Failed;
    return _state;
  }

  const std::pair<int, int> node = _open.front();
  _open.pop();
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
    _open.push({x, y});
  }

  if (_open.empty()) {
    _state = State::Failed;
  }
  return _state;
}

SearchSnapshot BfsUnit::snapshot() const {
  SearchSnapshot view = snapshot_base(GridAlgorithm::Bfs);

  auto queue = _open;
  while (!queue.empty()) {
    const std::pair<int, int> node = queue.front();
    queue.pop();
    const int depth = cost_at(node.first, node.second);
    view.open.push_back({node.first, node.second, depth, -1, depth});
  }
  return view;
}
