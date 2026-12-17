#include "editor/terrain-draft.hpp"

#include <cmath>
#include <cstddef>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace {

bool is_known_tile(float value) {
  return value == TerrainGrid::kGround || value == TerrainGrid::kElevated ||
         value == TerrainGrid::kStart || value == TerrainGrid::kTarget;
}

}  // namespace

std::optional<TerrainDraft> TerrainDraft::load(const std::string& path,
                                               std::string& error) {
  std::ifstream input(path);
  if (!input) {
    error = "cannot open '" + path + "'";
    return std::nullopt;
  }

  const nlohmann::json document = nlohmann::json::parse(input, nullptr, false);
  if (document.is_discarded()) {
    error = "invalid JSON";
    return std::nullopt;
  }
  if (!document.contains("layers") || !document["layers"].is_array() ||
      document["layers"].empty()) {
    error = "missing layer data";
    return std::nullopt;
  }

  const nlohmann::json& layer = document["layers"].front();
  if (!layer.contains("data") || !layer["data"].is_array() ||
      layer["data"].empty()) {
    error = "missing tile data";
    return std::nullopt;
  }

  const nlohmann::json& tiles = layer["data"];
  const std::size_t side =
      static_cast<std::size_t>(std::sqrt(static_cast<double>(tiles.size())));
  if (side < 2 || side * side != tiles.size()) {
    error = "tile data is not a square grid";
    return std::nullopt;
  }

  TerrainDraft draft;
  draft._width = static_cast<int>(side);
  draft._height = static_cast<int>(side);
  draft._cells.reserve(tiles.size());
  for (int y = 0; y < draft._height; ++y) {
    for (int x = 0; x < draft._width; ++x) {
      const nlohmann::json& tile = tiles[static_cast<std::size_t>(y) * side +
                                         static_cast<std::size_t>(x)];
      if (!tile.is_number()) {
        error = "tile is not a number at " + std::to_string(x) + "," +
                std::to_string(y);
        return std::nullopt;
      }
      const float value = tile.get<float>();
      if (!is_known_tile(value)) {
        error =
            "invalid tile at " + std::to_string(x) + "," + std::to_string(y);
        return std::nullopt;
      }
      draft._cells.push_back(value);
    }
  }

  if (layer.contains("name") && layer["name"].is_string()) {
    draft._name = layer["name"].get<std::string>();
  }
  if (layer.contains("tileset") && layer["tileset"].is_string()) {
    draft._tileset = layer["tileset"].get<std::string>();
  }
  return draft;
}

TerrainDraft TerrainDraft::make_new(int side, std::string name) {
  if (side < 2) {
    side = 2;
  }

  TerrainDraft draft;
  draft._name = std::move(name);
  draft._width = side;
  draft._height = side;
  draft._cells.assign(
      static_cast<std::size_t>(side) * static_cast<std::size_t>(side),
      TerrainGrid::kGround);
  return draft;
}

bool TerrainDraft::save(const std::string& path, std::string& error) const {
  nlohmann::json layer;
  if (!_name.empty()) {
    layer["name"] = _name;
  }
  if (!_tileset.empty()) {
    layer["tileset"] = _tileset;
  }
  layer["data"] = _cells;

  nlohmann::json document;
  document["layers"] = nlohmann::json::array();
  document["layers"].push_back(std::move(layer));

  std::ofstream output(path);
  if (!output) {
    error = "cannot write '" + path + "'";
    return false;
  }
  output << document.dump(2) << '\n';
  if (!output) {
    error = "cannot write '" + path + "'";
    return false;
  }
  return true;
}

std::optional<std::string> TerrainDraft::validation_error() const {
  if (_width < TerrainGrid::tile_min_width ||
      _height < TerrainGrid::tile_min_height) {
    return "map is smaller than " +
           std::to_string(TerrainGrid::tile_min_width) + "x" +
           std::to_string(TerrainGrid::tile_min_height);
  }

  int starts = 0;
  int targets = 0;
  for (int y = 0; y < _height; ++y) {
    for (int x = 0; x < _width; ++x) {
      const float value = _cells[static_cast<std::size_t>(y) *
                                     static_cast<std::size_t>(_width) +
                                 static_cast<std::size_t>(x)];
      if (!is_known_tile(value)) {
        return "invalid tile at " + std::to_string(x) + "," + std::to_string(y);
      }
      if (value == TerrainGrid::kStart) {
        ++starts;
      } else if (value == TerrainGrid::kTarget) {
        ++targets;
      }
    }
  }

  if (starts == 0) {
    return "map must contain at least one start tile";
  }
  if (targets == 0) {
    return "map must contain at least one target tile";
  }
  if (targets != 1 && targets != starts) {
    return "map needs one common target or one target per start";
  }
  return std::nullopt;
}

float TerrainDraft::at(int x, int y) const {
  if (x < 0 || y < 0 || x >= _width || y >= _height) {
    return TerrainGrid::kGround;
  }
  return _cells[static_cast<std::size_t>(y) * static_cast<std::size_t>(_width) +
                static_cast<std::size_t>(x)];
}

void TerrainDraft::paint(int x, int y, float value) {
  if (x < 0 || y < 0 || x >= _width || y >= _height) {
    return;
  }
  _cells[static_cast<std::size_t>(y) * static_cast<std::size_t>(_width) +
         static_cast<std::size_t>(x)] = value;
}
