#include "world.hpp"

#include <cmath>
#include <cstddef>
#include <fstream>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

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
  std::vector<std::pair<int, int>> starts;
  std::vector<std::pair<int, int>> targets;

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
      if (value == TerrainGrid::kStart) {
        starts.emplace_back(x, y);
      } else if (value == TerrainGrid::kTarget) {
        targets.emplace_back(x, y);
      } else if (value != TerrainGrid::kGround &&
                 value != TerrainGrid::kElevated) {
        return fail("invalid tile at " + std::to_string(x) + "," +
                    std::to_string(y));
      }
      row.push_back(value);
    }
    data.push_back(std::move(row));
  }

  if (starts.empty()) {
    return fail("map must contain at least one start tile");
  }
  if (targets.empty()) {
    return fail("map must contain at least one target tile");
  }
  if (targets.size() != 1 && targets.size() != starts.size()) {
    return fail("map needs one common target or one target per start");
  }

  std::string name;
  if (layer.contains("name") && layer["name"].is_string()) {
    name = layer["name"].get<std::string>();
  }
  return new TerrainGrid(name, width, height, std::move(data),
                         std::move(starts), std::move(targets));
}

bool BattleUnitFactory::createUnits(TerrainGrid* terrain, UnitMap& units,
                                    GridAlgorithm algorithm,
                                    std::stringstream& error_msg) {
  if (terrain == nullptr) {
    error_msg << "cannot create units without terrain";
    return false;
  }

  const auto& starts = terrain->starts();
  const auto& targets = terrain->targets();
  if (starts.empty() || targets.empty()) {
    error_msg << "terrain has no start or target tiles";
    return false;
  }
  if (targets.size() != 1 && targets.size() != starts.size()) {
    error_msg << "map needs one common target or one target per unit";
    return false;
  }

  for (std::size_t i = 0; i < starts.size(); ++i) {
    const std::pair<int, int>& target =
        targets.size() == 1 ? targets.front() : targets[i];
    std::unique_ptr<AbstractUnit> unit = BattleUnitFactory::createUnit(
        algorithm, starts[i].first, starts[i].second, target.first,
        target.second, error_msg);
    if (unit == nullptr) {
      return false;
    }
    const int id = static_cast<int>(i) + 1;
    units.insert_or_assign(id, std::move(unit));
  }
  return true;
}

World::World(const std::string& file_name, std::stringstream& error_msg)
    : World(file_name, GridAlgorithm::AStar, error_msg) {}

World::World(const std::string& file_name, GridAlgorithm algorithm,
             std::stringstream& error_msg)
    : _algorithm(algorithm) {
  _terrain = TerrainGridFactory::createTerrain(file_name, error_msg);
  if (_terrain == nullptr) {
    return;
  }

  if (!BattleUnitFactory::createUnits(_terrain, units, algorithm, error_msg)) {
    delete _terrain;
    _terrain = nullptr;
    return;
  }

  _valid = true;
}

World::~World() {
  delete _terrain;
}

void World::poll(std::vector<int>& finished_unit_ids) {
  if (_terrain == nullptr) {
    return;
  }

  // Search phase: one algorithm iteration per searching unit.
  for (auto& [id, unit] : units) {
    const AbstractUnit::State before = unit->state();
    if (before != AbstractUnit::State::Ready &&
        before != AbstractUnit::State::Searching) {
      continue;
    }

    unit->step_algorithm(*_terrain);
    const AbstractUnit::State after = unit->state();
    if (after == AbstractUnit::State::Finished ||
        after == AbstractUnit::State::Failed) {
      finished_unit_ids.push_back(id);
    }
  }

  // Movement phase: each moving unit proposes its next tile.
  std::map<int, std::pair<int, int>> next_tile;
  std::set<int> active;
  for (const auto& [id, unit] : units) {
    if (unit->state() == AbstractUnit::State::Moving) {
      active.insert(id);
      next_tile.emplace(id, unit->next_position());
    }
  }

  // Resolve collisions before committing any move, keeping lower IDs first.
  while (!active.empty()) {
    bool changed = false;

    std::map<std::pair<int, int>, int> destination_owner;
    for (const int id : active) {
      const auto [it, inserted] =
          destination_owner.emplace(next_tile.at(id), id);
      if (!inserted && id < it->second) {
        it->second = id;
      }
    }

    std::set<int> survivors;
    for (const auto& [destination, id] : destination_owner) {
      survivors.insert(id);
    }
    if (survivors.size() != active.size()) {
      active = std::move(survivors);
      changed = true;
    }

    std::set<std::pair<int, int>> stationary;
    for (const auto& [id, unit] : units) {
      if (active.find(id) == active.end()) {
        stationary.insert(unit->position());
      }
    }

    std::set<int> movable;
    for (const int id : active) {
      if (stationary.find(next_tile.at(id)) == stationary.end()) {
        movable.insert(id);
      }
    }
    if (movable.size() != active.size()) {
      active = std::move(movable);
      changed = true;
    }

    if (!changed) {
      break;
    }
  }

  const bool moved = !active.empty();
  for (const int id : active) {
    auto unit = units.find(id);
    unit->second->advance();
    if (unit->second->state() == AbstractUnit::State::Finished) {
      finished_unit_ids.push_back(id);
    }
  }

  bool search_pending = false;
  bool moving_pending = false;
  for (const auto& [id, unit] : units) {
    search_pending = search_pending ||
                     unit->state() == AbstractUnit::State::Ready ||
                     unit->state() == AbstractUnit::State::Searching;
    moving_pending =
        moving_pending || unit->state() == AbstractUnit::State::Moving;
  }

  // No searching and no movement means the remaining movers can never progress.
  if (!search_pending && moving_pending && !moved) {
    for (auto& [id, unit] : units) {
      if (unit->state() == AbstractUnit::State::Moving) {
        unit->fail();
        finished_unit_ids.push_back(id);
      }
    }
  }
}

World* WorldFactory::createWorld(const std::string& file_name,
                                 std::stringstream& error_msg) {
  return createWorld(file_name, GridAlgorithm::AStar, error_msg);
}

World* WorldFactory::createWorld(const std::string& file_name,
                                 GridAlgorithm algorithm,
                                 std::stringstream& error_msg) {
  World* world = new World(file_name, algorithm, error_msg);
  if (!world->valid()) {
    delete world;
    return nullptr;
  }
  return world;
}
