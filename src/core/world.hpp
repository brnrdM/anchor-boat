#pragma once

#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "battle-units.hpp"
#include "terrain.hpp"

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
   * @brief Load terrain and create A* units, one per start.
   * @param file_name Input JSON path.
   * @param error_msg Receives an error message on failure.
   */
  World(const std::string& file_name, std::stringstream& error_msg);

  /**
   * @brief Load terrain and create units with the selected algorithm.
   * @param file_name Input JSON path.
   * @param algorithm Search algorithm for every unit.
   * @param error_msg Receives an error message on failure.
   */
  World(const std::string& file_name, GridAlgorithm algorithm,
        std::stringstream& error_msg);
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
   * @brief Search algorithm selected for this world's units.
   */
  GridAlgorithm algorithm() const { return _algorithm; }

  /**
   * @brief Advance one simulation tick for all units.
   * @param finished_unit_ids Receives IDs that reached Finished or Failed.
   */
  void poll(std::vector<int>& finished_unit_ids);

  UnitMap units;

 private:
  TerrainGrid* _terrain = nullptr;
  GridAlgorithm _algorithm = GridAlgorithm::AStar;
  bool _valid = false;
};

class WorldFactory {
 public:
  /**
   * @brief Load an A* world from a JSON file.
   * @param file_name Input JSON path.
   * @param error_msg Receives an error message on failure.
   * @return New world, or nullptr on error.
   */
  static World* createWorld(const std::string& file_name,
                            std::stringstream& error_msg);

  /**
   * @brief Load a world with the selected algorithm from a JSON file.
   * @param file_name Input JSON path.
   * @param algorithm Search algorithm for every unit.
   * @param error_msg Receives an error message on failure.
   * @return New world, or nullptr on error.
   */
  static World* createWorld(const std::string& file_name,
                            GridAlgorithm algorithm,
                            std::stringstream& error_msg);
};
