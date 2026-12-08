#pragma once

#include <sstream>
#include <string>
#include <vector>

class TerrainGrid {
 public:
  // Minimum map size, in tiles.
  static constexpr int tile_min_width = 32;
  static constexpr int tile_min_height = 32;

  TerrainGrid(std::string name, int tile_width, int tile_height,
              std::vector<std::vector<float>> data, int start_x, int start_y,
              int target_x, int target_y);

  int start_x() const { return _start_x; }
  int start_y() const { return _start_y; }
  int target_x() const { return _target_x; }
  int target_y() const { return _target_y; }

  std::string name;
  const int tile_width;
  const int tile_height;
  std::vector<std::vector<float>> data;

 private:
  int _start_x;
  int _start_y;
  int _target_x;
  int _target_y;
};

class TerrainGridFactory {
 public:
  static TerrainGrid* createTerrain(const std::string& file_name,
                                    std::stringstream& error_msg);
};
