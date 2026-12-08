#pragma once

#include <cstddef>
#include <queue>
#include <utility>
#include <vector>

class TerrainGrid;

// A battle unit spawned on the terrain start tile, heading for its target.
class BattleUnit {
 public:
  enum class State { Ready, Searching, Moving, Finished, Failed };

  /**
   * @brief Create a unit at (pos_x, pos_y) targeting (target_x, target_y).
   * @param pos_x Start column.
   * @param pos_y Start row.
   * @param target_x Target column.
   * @param target_y Target row.
   */
  BattleUnit(int pos_x, int pos_y, int target_x, int target_y);

  /**
   * @brief Run one A* iteration.
   * @param terrain Map used for bounds and walkability.
   * @return Current search state.
   */
  State step_algorithm(const TerrainGrid& terrain);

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

 protected:
  int pos_x;
  int pos_y;
  int target_x;
  int target_y;

 private:
  /**
   * @brief Initialize A* arrays for the terrain.
   * @param terrain Map used for dimensions and walkability.
   */
  void initialize_path_finding(const TerrainGrid& terrain);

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

  bool is_walkable(const TerrainGrid& terrain, int x, int y) const;
  int heuristic(int x, int y) const;
  int index(int x, int y) const;
  void reconstruct_path();

  int _width = 0;
  std::size_t _path_index = 0;
  std::vector<int> _g;
  std::vector<int> _parent;
  std::vector<bool> _closed;
  std::priority_queue<OpenNode, std::vector<OpenNode>, FartherFirst> _open;
  std::vector<std::pair<int, int>> _history;
  State _state = State::Ready;
};
