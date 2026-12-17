#include "core/astar-unit.hpp"

#include <array>
#include <cstddef>
#include <cstdlib>

#include "core/terrain.hpp"

AStarUnit::AStarUnit(int pos_x, int pos_y, int target_x, int target_y)
    : GridSearchUnit(pos_x, pos_y, target_x, target_y) {}

AStarUnit::State AStarUnit::step_algorithm(const TerrainGrid& terrain) {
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
    _open.push({pos_x, pos_y, heuristic(pos_x, pos_y)});
  }
  if (_open.empty()) {
    _state = State::Failed;
    return _state;
  }

  const OpenNode node = _open.top();
  _open.pop();

  if (is_closed(node.x, node.y)) {
    if (_open.empty()) {
      _state = State::Failed;
    }
    return _state;
  }
  mark_expanded(node.x, node.y);

  if (node.x == target_x && node.y == target_y) {
    reconstruct_path();
    return _state;
  }

  static constexpr std::array<int, 4> kDx{0, 0, -1, 1};
  static constexpr std::array<int, 4> kDy{-1, 1, 0, 0};
  const int tile = index(node.x, node.y);
  const int next_g = cost_at(node.x, node.y) + 1;

  for (int direction = 0; direction < 4; ++direction) {
    const int x = node.x + kDx[direction];
    const int y = node.y + kDy[direction];
    if (!terrain.is_walkable(x, y) || is_closed(x, y)) {
      continue;
    }
    if (is_discovered(x, y) && next_g >= cost_at(x, y)) {
      continue;
    }

    const int neighbour = index(x, y);
    _cost[static_cast<std::size_t>(neighbour)] = next_g;
    _parent[static_cast<std::size_t>(neighbour)] = tile;
    _open.push({x, y, next_g + heuristic(x, y)});
  }

  if (_open.empty()) {
    _state = State::Failed;
  }
  return _state;
}

int AStarUnit::heuristic(int x, int y) const {
  return std::abs(x - target_x) + std::abs(y - target_y);
}

SearchSnapshot AStarUnit::snapshot() const {
  SearchSnapshot view = snapshot_base(GridAlgorithm::AStar);

  auto queue = _open;
  while (!queue.empty()) {
    const OpenNode node = queue.top();
    queue.pop();
    if (is_closed(node.x, node.y) || !is_discovered(node.x, node.y)) {
      continue;
    }
    const int cost = cost_at(node.x, node.y);
    const int estimate = heuristic(node.x, node.y);
    if (cost + estimate != node.f) {
      continue;  // stale entry from a higher-cost visit
    }
    view.open.push_back({node.x, node.y, cost, estimate, node.f});
  }
  return view;
}
