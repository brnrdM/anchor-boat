#pragma once

#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "battle-units.hpp"
#include "terrain.hpp"

class BattleUnitFactory {
 public:
  /**
   * @brief Create a unit from the terrain markers.
   * @param terrain Source terrain; must not be null.
   * @param error_msg Receives an error message on failure.
   * @return New unit, or nullptr on error.
   */
  static BattleUnit* createUnit(TerrainGrid* terrain,
                                std::stringstream& error_msg);
};

class TerrainGridFactory {
 public:
  /**
   * @brief Load a terrain grid from a JSON file.
   * @param file_name Input JSON path.
   * @param error_msg Receives an error message on failure.
   * @return New grid, or nullptr on error.
   */
  static TerrainGrid* createTerrain(const std::string& file_name,
                                    std::stringstream& error_msg);
};

class World {
 public:
  /**
   * @brief Load terrain and create unit 1.
   * @param file_name Input JSON path.
   * @param error_msg Receives an error message on failure.
   */
  World(const std::string& file_name, std::stringstream& error_msg);
  ~World();

  World(const World&) = delete;
  World& operator=(const World&) = delete;

  /**
   * @brief Check whether loading succeeded. @return True on success.
   */
  bool valid() const { return _valid; }

  /**
   * @brief Get the owned terrain. @return Terrain, or nullptr.
   */
  TerrainGrid* terrain() const { return _terrain; }

  /**
   * @brief Advance every active unit one A* iteration.
   * @param finished_unit_ids Receives IDs that reached Finished or Failed.
   */
  void poll(std::vector<int>& finished_unit_ids);

  std::map<int, BattleUnit> units;

 private:
  TerrainGrid* _terrain = nullptr;
  bool _valid = false;
};

class WorldFactory {
 public:
  /**
   * @brief Load a world from a JSON file.
   * @param file_name Input JSON path.
   * @param error_msg Receives an error message on failure.
   * @return New world, or nullptr on error.
   */
  static World* createWorld(const std::string& file_name,
                            std::stringstream& error_msg);
};
