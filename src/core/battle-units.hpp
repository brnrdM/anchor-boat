#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <queue>
#include <sstream>
#include <utility>
#include <vector>

class TerrainGrid;

enum class GridAlgorithm { AStar, Dijkstra, Bfs, Dfs };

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

// A* search on the terrain grid.
class AStarUnit final : public AbstractUnit {
 public:
  AStarUnit(int pos_x, int pos_y, int target_x, int target_y);

  State step_algorithm(const TerrainGrid& terrain) override;
  GridAlgorithm algorithm() const override { return GridAlgorithm::AStar; }
  SearchSnapshot snapshot() const override;

 private:
  struct OpenNode {
    int x;
    int y;
    int f;
  };

  struct FartherFirst {
    bool operator()(const OpenNode& lhs, const OpenNode& rhs) const {
      if (lhs.f != rhs.f) {
        return lhs.f > rhs.f;
      }
      if (lhs.y != rhs.y) {
        return lhs.y > rhs.y;
      }
      return lhs.x > rhs.x;
    }
  };

  void initialize_path_finding(const TerrainGrid& terrain);
  int heuristic(int x, int y) const;
  int index(int x, int y) const;
  std::pair<int, int> parent_of(int x, int y) const;
  void reconstruct_path();

  int _width = 0;
  std::vector<int> _g;
  std::vector<int> _parent;
  std::vector<bool> _closed;
  std::priority_queue<OpenNode, std::vector<OpenNode>, FartherFirst> _open;
  std::vector<SearchClosedEntry> _closed_entries;
  std::pair<int, int> _last_expanded{-1, -1};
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
