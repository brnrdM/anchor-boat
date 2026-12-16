#include "battle-units.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <sstream>

#include "terrain.hpp"

namespace {

constexpr int kUnreachable = std::numeric_limits<int>::max();

}  // namespace

AbstractUnit::AbstractUnit(int pos_x, int pos_y, int target_x, int target_y)
    : pos_x(pos_x), pos_y(pos_y), target_x(target_x), target_y(target_y) {}

std::pair<int, int> AbstractUnit::next_position() const {
  if (_state != State::Moving || _path_index >= _history.size()) {
    return {pos_x, pos_y};
  }
  return _history[_path_index];
}

void AbstractUnit::advance() {
  if (_state != State::Moving || _path_index >= _history.size()) {
    return;
  }

  pos_x = _history[_path_index].first;
  pos_y = _history[_path_index].second;
  ++_path_index;

  if (pos_x == target_x && pos_y == target_y) {
    _state = State::Finished;
  }
}

void AbstractUnit::fail() {
  if (_state == State::Moving) {
    _state = State::Failed;
  }
}

AStarUnit::AStarUnit(int pos_x, int pos_y, int target_x, int target_y)
    : AbstractUnit(pos_x, pos_y, target_x, target_y) {}

AStarUnit::State AStarUnit::step_algorithm(const TerrainGrid& terrain) {
  if (_state == State::Finished || _state == State::Failed ||
      _state == State::Moving) {
    return _state;
  }
  if (_state == State::Ready) {
    initialize_path_finding(terrain);
  }
  if (_state == State::Failed) {
    return _state;
  }
  if (_open.empty()) {
    _state = State::Failed;
    return _state;
  }

  const OpenNode node = _open.top();
  _open.pop();
  const int node_index = index(node.x, node.y);

  if (_closed[node_index]) {
    if (_open.empty()) {
      _state = State::Failed;
    }
    return _state;
  }
  _closed[node_index] = true;
  _last_expanded = {node.x, node.y};

  const std::pair<int, int> parent = parent_of(node.x, node.y);
  _closed_entries.push_back(
      {node.x, node.y, _g[node_index], parent.first, parent.second});

  if (node.x == target_x && node.y == target_y) {
    reconstruct_path();
    return _state;
  }

  static constexpr int kDx[] = {0, 0, -1, 1};
  static constexpr int kDy[] = {-1, 1, 0, 0};
  const int next_g = _g[node_index] + 1;

  for (int direction = 0; direction < 4; ++direction) {
    const int x = node.x + kDx[direction];
    const int y = node.y + kDy[direction];
    if (!terrain.is_walkable(x, y)) {
      continue;
    }

    const int neighbour = index(x, y);
    if (_closed[neighbour] || next_g >= _g[neighbour]) {
      continue;
    }

    _g[neighbour] = next_g;
    _parent[neighbour] = node_index;
    _open.push({x, y, next_g + heuristic(x, y)});
  }

  if (_open.empty()) {
    _state = State::Failed;
  }
  return _state;
}

void AStarUnit::initialize_path_finding(const TerrainGrid& terrain) {
  _width = terrain.tile_width;
  const std::size_t count = static_cast<std::size_t>(_width) *
                            static_cast<std::size_t>(terrain.tile_height);
  _g.assign(count, kUnreachable);
  _parent.assign(count, -1);
  _closed.assign(count, false);
  _open = {};
  _closed_entries.clear();
  _history.clear();
  _last_expanded = {-1, -1};
  _path_index = 0;

  if (!terrain.is_walkable(pos_x, pos_y) ||
      !terrain.is_walkable(target_x, target_y)) {
    _state = State::Failed;
    return;
  }

  const int start = index(pos_x, pos_y);
  _g[start] = 0;
  _open.push({pos_x, pos_y, heuristic(pos_x, pos_y)});
  _state = State::Searching;
}

int AStarUnit::heuristic(int x, int y) const {
  return std::abs(x - target_x) + std::abs(y - target_y);
}

int AStarUnit::index(int x, int y) const {
  return y * _width + x;
}

std::pair<int, int> AStarUnit::parent_of(int x, int y) const {
  if (x < 0 || y < 0 || x >= _width) {
    return {-1, -1};
  }
  const int tile = index(x, y);
  if (tile < 0 || static_cast<std::size_t>(tile) >= _parent.size()) {
    return {-1, -1};
  }
  const int parent = _parent[static_cast<std::size_t>(tile)];
  return parent < 0 ? std::pair<int, int>{-1, -1}
                    : std::pair<int, int>{parent % _width, parent / _width};
}

void AStarUnit::reconstruct_path() {
  _history.clear();

  int current = index(target_x, target_y);
  while (current != -1) {
    _history.emplace_back(current % _width, current / _width);
    current = _parent[current];
  }
  std::reverse(_history.begin(), _history.end());

  _path_index = 1;
  _state = _history.size() <= 1 ? State::Finished : State::Moving;
}

SearchSnapshot AStarUnit::snapshot() const {
  SearchSnapshot view;
  view.state = _state;
  view.algorithm = GridAlgorithm::AStar;
  view.expanded = _last_expanded;
  view.closed = _closed_entries;

  auto queue = _open;
  while (!queue.empty()) {
    const OpenNode node = queue.top();
    queue.pop();
    const int tile = index(node.x, node.y);
    if (_closed[static_cast<std::size_t>(tile)]) {
      continue;
    }
    const int cost = _g[static_cast<std::size_t>(tile)];
    if (cost == kUnreachable) {
      continue;
    }
    const int estimate = heuristic(node.x, node.y);
    if (cost + estimate != node.f) {
      continue;  // stale entry from a higher-cost visit
    }
    view.open.push_back({node.x, node.y, cost, estimate, node.f});
  }
  return view;
}

std::unique_ptr<AbstractUnit> BattleUnitFactory::createUnit(
    GridAlgorithm algorithm, int pos_x, int pos_y, int target_x, int target_y,
    std::stringstream& error_msg) {
  switch (algorithm) {
    case GridAlgorithm::AStar:
      return std::make_unique<AStarUnit>(pos_x, pos_y, target_x, target_y);
    case GridAlgorithm::Dijkstra:
    case GridAlgorithm::Bfs:
    case GridAlgorithm::Dfs:
      error_msg << "unsupported grid algorithm";
      return nullptr;
  }
  error_msg << "unknown grid algorithm";
  return nullptr;
}
