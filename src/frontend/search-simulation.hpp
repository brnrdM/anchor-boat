#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/world.hpp"

/**
 * @brief Steppers the World one search iteration per searching unit per tick.
 */
class SearchSimulation {
 public:
  SearchSimulation(std::unique_ptr<World> world, std::string map_path);

  /**
   * @brief Advance the search one step for every searching unit.
   */
  void step();

  /**
   * @brief Whether every unit left Ready/Searching.
   */
  bool search_complete() const;

  /**
   * @brief Hand off the world for playback.
   * @return The owned world; playback finishes any remaining searches, and
   *         this simulation must not be used afterwards.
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
  const SearchSnapshot& view(int unit_id) const;

 private:
  void reset_views();
  void refresh_views();

  std::unique_ptr<World> world_;
  std::string map_path_;
  GridAlgorithm algorithm_ = GridAlgorithm::AStar;
  std::map<int, SearchSnapshot> views_;
  int ticks_ = 0;
};
