#include "battle-units.hpp"

#include <utility>

#include "core/astar-unit.hpp"
#include "core/bfs-unit.hpp"
#include "core/dfs-unit.hpp"
#include "core/dijkstra-unit.hpp"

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

std::unique_ptr<AbstractUnit> BattleUnitFactory::createUnit(
    GridAlgorithm algorithm, int pos_x, int pos_y, int target_x, int target_y,
    std::stringstream& error_msg) {
  switch (algorithm) {
    case GridAlgorithm::AStar:
      return std::make_unique<AStarUnit>(pos_x, pos_y, target_x, target_y);
    case GridAlgorithm::Dijkstra:
      return std::make_unique<DijkstraUnit>(pos_x, pos_y, target_x, target_y);
    case GridAlgorithm::Bfs:
      return std::make_unique<BfsUnit>(pos_x, pos_y, target_x, target_y);
    case GridAlgorithm::Dfs:
      return std::make_unique<DfsUnit>(pos_x, pos_y, target_x, target_y);
  }
  error_msg << "unknown grid algorithm";
  return nullptr;
}
