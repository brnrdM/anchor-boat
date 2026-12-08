#include "world.hpp"

#include <cmath>
#include <cstddef>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace {

constexpr float kGround = -1.0f;
constexpr float kElevated = 3.0f;
constexpr float kStart = 8.3f;
constexpr float kTarget = 0.5f;

}  // namespace

TerrainGrid* TerrainGridFactory::createTerrain(const std::string& file_name,
                                               std::stringstream& error_msg) {
  auto fail = [&error_msg](const std::string& message) -> TerrainGrid* {
    error_msg << message;
    return nullptr;
  };

  std::ifstream input(file_name);
  if (!input) {
    return fail("cannot open '" + file_name + "'");
  }

  const nlohmann::json document = nlohmann::json::parse(input, nullptr, false);
  if (document.is_discarded()) {
    return fail("invalid JSON");
  }
  if (!document.contains("layers") || !document["layers"].is_array() ||
      document["layers"].empty()) {
    return fail("missing layer data");
  }

  const nlohmann::json& layer = document["layers"].front();
  if (!layer.contains("data") || !layer["data"].is_array() ||
      layer["data"].empty()) {
    return fail("missing tile data");
  }

  const nlohmann::json& tiles = layer["data"];
  const std::size_t side =
      static_cast<std::size_t>(std::sqrt(static_cast<double>(tiles.size())));
  if (side == 0 || side * side != tiles.size()) {
    return fail("tile data is not a square grid");
  }
  if (side < static_cast<std::size_t>(TerrainGrid::tile_min_width) ||
      side < static_cast<std::size_t>(TerrainGrid::tile_min_height)) {
    return fail("map is smaller than " +
                std::to_string(TerrainGrid::tile_min_width) + "x" +
                std::to_string(TerrainGrid::tile_min_height));
  }

  const int width = static_cast<int>(side);
  const int height = width;
  int starts = 0;
  int targets = 0;
  int start_x = -1;
  int start_y = -1;
  int target_x = -1;
  int target_y = -1;

  std::vector<std::vector<float>> data;
  data.reserve(side);
  for (int y = 0; y < height; ++y) {
    std::vector<float> row;
    row.reserve(side);
    for (int x = 0; x < width; ++x) {
      const nlohmann::json& tile = tiles[static_cast<std::size_t>(y) * side +
                                         static_cast<std::size_t>(x)];
      if (!tile.is_number()) {
        return fail("tile is not a number at " + std::to_string(x) + "," +
                    std::to_string(y));
      }
      const float value = tile.get<float>();
      if (value == kStart) {
        ++starts;
        start_x = x;
        start_y = y;
      } else if (value == kTarget) {
        ++targets;
        target_x = x;
        target_y = y;
      } else if (value != kGround && value != kElevated) {
        return fail("invalid tile at " + std::to_string(x) + "," +
                    std::to_string(y));
      }
      row.push_back(value);
    }
    data.push_back(std::move(row));
  }

  if (starts != 1) {
    return fail("map must contain exactly one start tile");
  }
  if (targets != 1) {
    return fail("map must contain exactly one target tile");
  }

  std::string name;
  if (layer.contains("name") && layer["name"].is_string()) {
    name = layer["name"].get<std::string>();
  }
  return new TerrainGrid(name, width, height, std::move(data), start_x, start_y,
                         target_x, target_y);
}

BattleUnit* BattleUnitFactory::createUnit(TerrainGrid* terrain,
                                          std::stringstream& error_msg) {
  if (terrain == nullptr) {
    error_msg << "cannot create a unit without terrain";
    return nullptr;
  }
  return new BattleUnit(terrain->start_x(), terrain->start_y(),
                        terrain->target_x(), terrain->target_y());
}

World::World(const std::string& file_name, std::stringstream& error_msg) {
  _terrain = TerrainGridFactory::createTerrain(file_name, error_msg);
  if (_terrain == nullptr) {
    return;
  }

  BattleUnit* unit = BattleUnitFactory::createUnit(_terrain, error_msg);
  if (unit == nullptr) {
    delete _terrain;
    _terrain = nullptr;
    return;
  }

  units.emplace(1, *unit);
  delete unit;
  _valid = true;
}

World::~World() {
  delete _terrain;
}

void World::poll(std::vector<int>& finished_unit_ids) {
  if (_terrain == nullptr) {
    return;
  }

  for (auto& [id, unit] : units) {
    const BattleUnit::State before = unit.state();
    if (before == BattleUnit::State::Finished ||
        before == BattleUnit::State::Failed) {
      continue;
    }

    unit.step_algorithm(*_terrain);
    const BattleUnit::State after = unit.state();
    if (after != before && (after == BattleUnit::State::Finished ||
                            after == BattleUnit::State::Failed)) {
      finished_unit_ids.push_back(id);
    }
  }
}

World* WorldFactory::createWorld(const std::string& file_name,
                                 std::stringstream& error_msg) {
  World* world = new World(file_name, error_msg);
  if (!world->valid()) {
    delete world;
    return nullptr;
  }
  return world;
}
