#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string_view>
#include <utility>
#include <vector>

class TerrainGrid;

enum class GridAlgorithm { AStar, Dijkstra, Bfs, Dfs };

constexpr const char* grid_algorithm_tokens() {
  return "astar, dijkstra, bfs, dfs";
}

constexpr const char* grid_algorithm_name(GridAlgorithm algorithm) {
  switch (algorithm) {
    case GridAlgorithm::AStar:
      return "A*";
    case GridAlgorithm::Dijkstra:
      return "Dijkstra";
    case GridAlgorithm::Bfs:
      return "BFS";
    case GridAlgorithm::Dfs:
      return "DFS";
  }
  return "unknown";
}

inline std::optional<GridAlgorithm> parse_grid_algorithm(
    std::string_view token) {
  if (token == "astar") {
    return GridAlgorithm::AStar;
  }
  if (token == "dijkstra") {
    return GridAlgorithm::Dijkstra;
  }
  if (token == "bfs") {
    return GridAlgorithm::Bfs;
  }
  if (token == "dfs") {
    return GridAlgorithm::Dfs;
  }
  return std::nullopt;
}

enum class UnitState { Ready, Searching, Moving, Finished, Failed };

// One live frontier tile, in the order the algorithm will pop it.
struct SearchFrontierEntry {
  int x;
  int y;
  int cost;      // g, or BFS/DFS depth
  int estimate;  // h; -1 when the algorithm has no heuristic
  int priority;  // f, g, or depth
};

// One expanded tile and its parent link.
struct SearchClosedEntry {
  int x;
  int y;
  int cost;  // g, or BFS/DFS depth
  int parent_x;
  int parent_y;
};

// Algorithm-neutral search state for the Simulate page.
struct SearchSnapshot {
  UnitState state = UnitState::Ready;
  GridAlgorithm algorithm = GridAlgorithm::AStar;
  std::pair<int, int> expanded{-1, -1};
  std::vector<SearchFrontierEntry> open;
  std::vector<SearchClosedEntry> closed;
};

// A battle unit spawned on a terrain start tile, heading for its target.
class AbstractUnit {
 public:
  using State = UnitState;

  virtual ~AbstractUnit() = default;

  AbstractUnit(const AbstractUnit&) = delete;
  AbstractUnit& operator=(const AbstractUnit&) = delete;

  /**
   * @brief Run one search iteration.
   * @param terrain Map used for bounds and walkability.
   * @return Current search state.
   */
  virtual State step_algorithm(const TerrainGrid& terrain) = 0;

  /**
   * @brief Algorithm used by this unit.
   */
  virtual GridAlgorithm algorithm() const = 0;

  /**
   * @brief Algorithm-neutral view of the current search.
   */
  virtual SearchSnapshot snapshot() const = 0;

  /**
   * @brief Current unit position. @return (x, y).
   */
  std::pair<int, int> position() const { return {pos_x, pos_y}; }

  /**
   * @brief Next planned tile. @return (x, y); current tile if not moving.
   */
  std::pair<int, int> next_position() const;

  /**
   * @brief Commit one step along the planned path.
   */
  void advance();

  /**
   * @brief Mark a moving unit as failed.
   */
  void fail();

  /**
   * @brief Get the current search state. @return State enum.
   */
  State state() const { return _state; }

  /**
   * @brief Path from start to target, inclusive. @return Position list.
   */
  const std::vector<std::pair<int, int>>& history() const { return _history; }

  /**
   * @brief Target tile. @return (x, y).
   */
  std::pair<int, int> target() const { return {target_x, target_y}; }

 protected:
  AbstractUnit(int pos_x, int pos_y, int target_x, int target_y);

  int pos_x;
  int pos_y;
  int target_x;
  int target_y;
  std::size_t _path_index = 0;
  std::vector<std::pair<int, int>> _history;
  State _state = State::Ready;
};

using UnitMap = std::map<int, std::unique_ptr<AbstractUnit>>;

class BattleUnitFactory {
 public:
  /**
   * @brief Create one unit with the selected search algorithm.
   * @param algorithm Search algorithm to use.
   * @param pos_x Start column.
   * @param pos_y Start row.
   * @param target_x Target column.
   * @param target_y Target row.
   * @param error_msg Receives an error message on failure.
   * @return New unit, or nullptr on error.
   */
  static std::unique_ptr<AbstractUnit> createUnit(GridAlgorithm algorithm,
                                                  int pos_x, int pos_y,
                                                  int target_x, int target_y,
                                                  std::stringstream& error_msg);

  /**
   * @brief Create one unit per start, pairing targets.
   * @param terrain Source terrain; must not be null.
   * @param units Receives units keyed by ID starting at 1.
   * @param algorithm Search algorithm for every unit.
   * @param error_msg Receives an error message on failure.
   * @return True on success.
   */
  static bool createUnits(TerrainGrid* terrain, UnitMap& units,
                          GridAlgorithm algorithm,
                          std::stringstream& error_msg);
};
