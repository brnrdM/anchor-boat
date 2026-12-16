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
   * @brief Create one unit per start, pairing targets.
   * @param terrain Source terrain; must not be null.
   * @param units Receives units keyed by ID starting at 1.
   * @param error_msg Receives an error message on failure.
   * @return True on success.
   */
  static bool createUnits(TerrainGrid* terrain,
                          std::map<int, BattleUnit>& units,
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
   * @brief Load terrain and create one unit per start.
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
  TerrainGrid* terrain() { return _terrain; }
  const TerrainGrid* terrain() const { return _terrain; }

  /**
   * @brief Advance one simulation tick for all units.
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
