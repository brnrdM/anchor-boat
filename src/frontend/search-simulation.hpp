#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/world.hpp"

// One live open-list row, already filtered of stale queue duplicates.
struct SearchOpenEntry {
  int x;
  int y;
  int g;
  int h;
  int f;
};

// One expanded tile and its parent link.
struct SearchClosedEntry {
  int x;
  int y;
  int g;
  int parent_x;
  int parent_y;
};

// Per-unit A* view for the Simulate page, captured after each tick.
struct UnitSearchView {
  BattleUnit::State state = BattleUnit::State::Ready;
  std::pair<int, int> expanded{-1, -1};
  std::vector<SearchOpenEntry> open;
  std::vector<SearchClosedEntry> closed;  // expansion order, oldest first
};

// Steppers the World one A* expansion per searching unit per tick.
class SearchSimulation {
 public:
  SearchSimulation(std::unique_ptr<World> world, std::string map_path);

  /**
   * @brief Expand one A* node for every searching unit.
   */
  void step();

  /**
   * @brief Whether every unit left Ready/Searching.
   */
  bool search_complete() const;

  /**
   * @brief Finish any remaining searches and hand off the world for playback.
   * @return The owned world; this simulation must not be used afterwards.
   */
  std::unique_ptr<World> release_world();

  /**
   * @brief Reload the map and clear search progress.
   * @return True when the reload succeeded.
   */
  bool reset();

  int ticks() const { return ticks_; }
  std::size_t units() const { return world_->units.size(); }
  std::size_t found() const;
  std::size_t failed() const;

  const World& world() const { return *world_; }
  const std::string& map_path() const { return map_path_; }
  const UnitSearchView& view(int unit_id) const;

 private:
  void reset_views();
  void refresh_views();

  std::unique_ptr<World> world_;
  std::string map_path_;
  std::map<int, UnitSearchView> views_;
  int ticks_ = 0;
};
