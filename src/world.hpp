#pragma once

#include <map>
#include <sstream>
#include <string>

#include "battle-units.hpp"
#include "terrain.hpp"

class BattleUnitFactory {
 public:
  // Returns nullptr on error. The caller owns the returned unit.
  static BattleUnit* createUnit(TerrainGrid* terrain,
                                std::stringstream& error_msg);
};

class TerrainGridFactory {
 public:
  // Returns nullptr on error. The caller owns the returned grid.
  static TerrainGrid* createTerrain(const std::string& file_name,
                                    std::stringstream& error_msg);
};

class World {
 public:
  // Loads the terrain and its battle unit. Check valid() before use.
  World(const std::string& file_name, std::stringstream& error_msg);
  ~World();

  World(const World&) = delete;
  World& operator=(const World&) = delete;

  bool valid() const { return _valid; }
  TerrainGrid* terrain() const { return _terrain; }
  bool check_movement(int unit_id, int from_x, int from_y, int to_x, int to_y);

  std::map<int, BattleUnit> units;

 private:
  TerrainGrid* _terrain = nullptr;
  bool _valid = false;
};

class WorldFactory {
 public:
  // Returns nullptr on error. The caller owns the returned world.
  static World* createWorld(const std::string& file_name,
                            std::stringstream& error_msg);
};
