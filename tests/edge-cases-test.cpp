#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/astar-unit.hpp"
#include "core/battle-units.hpp"
#include "core/terrain.hpp"
#include "core/world.hpp"

/*
 *  Edge cases covered:
 *  - 31x31 — correctly rejected (map is smaller than 32x32)
 *  - 64x64 — loads, corner-to-corner path is exactly 127 tiles
 *  - 32x32 no elevation — path is exactly Manhattan+1 (63 tiles), valid and duplicate-free
 *  - Demo regression — take_home_project_corrected.json still yields 96 positions
 *  - Non-square data (32x31), invalid tile 2, non-number tile, malformed JSON, missing/empty layers, missing data, missing file
 *  - Zero start tiles, zero target tiles, start/target count mismatch
 *  - Row-major [y][x] loading and marker positions
 *  - Start == target (path of 1), adjacent target, border-to-border
 *  - Wall requiring a detour (exact shortest length), wall with no gap (Failed), elevated start/target, out-of-bounds unit coords
 *  - Deterministic search, poll idempotence (finished IDs not repeated)
 *  - Multiple starts sharing one target: exactly one unit finishes, all final positions unique
 *  - Multiple starts with distinct targets: all finish along valid paths
 */

namespace {

constexpr float kGround = TerrainGrid::kGround;
constexpr float kElevated = TerrainGrid::kElevated;
constexpr float kStart = TerrainGrid::kStart;
constexpr float kTarget = TerrainGrid::kTarget;
constexpr std::size_t kMaxPolls = 1000000;

int failures = 0;

void expect(bool condition, const char* expression, const char* file,
            int line) {
  if (!condition) {
    ++failures;
    std::cerr << file << ':' << line << ": expected " << expression << '\n';
  }
}

template <typename Actual, typename Expected>
void expect_equal(const Actual& actual, const Expected& expected,
                  const char* actual_expression,
                  const char* expected_expression, const char* file, int line) {
  if (!(actual == expected)) {
    ++failures;
    std::cerr << file << ':' << line << ": expected " << actual_expression
              << " == " << expected_expression << " (got " << actual << " vs "
              << expected << ")\n";
  }
}

#define CHECK(condition) expect((condition), #condition, __FILE__, __LINE__)
#define CHECK_EQ(actual, expected) \
  expect_equal((actual), (expected), #actual, #expected, __FILE__, __LINE__)

class TempFile {
 public:
  explicit TempFile(const std::string& tag) : path_(temporary_path(tag)) {}
  ~TempFile() {
    std::error_code error;
    std::filesystem::remove(path_, error);
  }
  TempFile(const TempFile&) = delete;
  TempFile& operator=(const TempFile&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  static std::filesystem::path temporary_path(const std::string& tag) {
    static int serial = 0;
    const std::string name =
        "anchor-boat-test-" + std::to_string(++serial) + '-' + tag + ".json";
    return std::filesystem::temp_directory_path() / name;
  }

  std::filesystem::path path_;
};

void write_text(const std::filesystem::path& path, const std::string& text) {
  std::ofstream output(path);
  output << text;
  if (!output) {
    ++failures;
    std::cerr << "cannot write " << path << '\n';
  }
}

std::string map_json(int width, int height,
                     const std::vector<std::pair<int, int>>& starts,
                     const std::vector<std::pair<int, int>>& targets,
                     const std::vector<std::pair<int, int>>& elevated = {}) {
  std::vector<float> tiles(static_cast<std::size_t>(width) * height, kGround);
  for (const auto& [x, y] : elevated) {
    tiles[static_cast<std::size_t>(y) * width + x] = kElevated;
  }
  for (const auto& [x, y] : starts) {
    tiles[static_cast<std::size_t>(y) * width + x] = kStart;
  }
  for (const auto& [x, y] : targets) {
    tiles[static_cast<std::size_t>(y) * width + x] = kTarget;
  }

  nlohmann::json layer;
  layer["name"] = "edge-test";
  layer["data"] = tiles;

  nlohmann::json document;
  document["layers"] = nlohmann::json::array();
  document["layers"].push_back(std::move(layer));
  return document.dump();
}

std::unique_ptr<TerrainGrid> load_terrain(const std::filesystem::path& path,
                                          std::string& error) {
  std::stringstream stream;
  std::unique_ptr<TerrainGrid> terrain(
      TerrainGridFactory::createTerrain(path.string(), stream));
  error = stream.str();
  return terrain;
}

std::unique_ptr<World> load_world(
    const std::filesystem::path& path, std::string& error,
    GridAlgorithm algorithm = GridAlgorithm::AStar) {
  std::stringstream stream;
  std::unique_ptr<World> world(
      WorldFactory::createWorld(path.string(), algorithm, stream));
  error = stream.str();
  return world;
}

TerrainGrid make_grid(int side,
                      const std::vector<std::pair<int, int>>& elevated = {}) {
  std::vector<std::vector<float>> data(
      static_cast<std::size_t>(side),
      std::vector<float>(static_cast<std::size_t>(side), kGround));
  for (const auto& [x, y] : elevated) {
    data[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] = kElevated;
  }
  return TerrainGrid("edge-test", side, side, std::move(data), {}, {});
}

std::unique_ptr<AbstractUnit> make_unit(GridAlgorithm algorithm, int pos_x,
                                        int pos_y, int target_x, int target_y) {
  std::stringstream error;
  std::unique_ptr<AbstractUnit> unit = BattleUnitFactory::createUnit(
      algorithm, pos_x, pos_y, target_x, target_y, error);
  if (unit == nullptr) {
    ++failures;
    std::cerr << "cannot create " << grid_algorithm_name(algorithm)
              << " unit: " << error.str() << '\n';
  }
  return unit;
}

void run_to_end(AbstractUnit& unit, const TerrainGrid& terrain) {
  std::size_t polls = 0;
  while (polls < kMaxPolls && unit.state() != AbstractUnit::State::Finished &&
         unit.state() != AbstractUnit::State::Failed) {
    unit.step_algorithm(terrain);
    if (unit.state() == AbstractUnit::State::Moving) {
      unit.advance();
    }
    ++polls;
  }
  CHECK(unit.state() == AbstractUnit::State::Finished ||
        unit.state() == AbstractUnit::State::Failed);
}

std::vector<int> drain(World& world) {
  std::vector<int> finished;
  std::size_t polls = 0;
  while (finished.size() < world.units.size() && polls < kMaxPolls) {
    world.poll(finished);
    ++polls;
  }
  CHECK_EQ(finished.size(), world.units.size());
  return finished;
}

bool is_valid_path(const std::vector<std::pair<int, int>>& path,
                   const TerrainGrid& terrain, const std::pair<int, int>& start,
                   const std::pair<int, int>& target) {
  if (path.empty() || path.front() != start || path.back() != target) {
    return false;
  }

  std::set<std::pair<int, int>> seen;
  for (std::size_t i = 0; i < path.size(); ++i) {
    const auto& [x, y] = path[i];
    if (x < 0 || y < 0 || x >= terrain.tile_width || y >= terrain.tile_height) {
      return false;
    }
    if (terrain.data[static_cast<std::size_t>(y)]
                    [static_cast<std::size_t>(x)] == kElevated) {
      return false;
    }
    if (!seen.insert(path[i]).second) {
      return false;
    }
    if (i > 0) {
      const auto& [previous_x, previous_y] = path[i - 1];
      if (std::abs(x - previous_x) + std::abs(y - previous_y) != 1) {
        return false;
      }
    }
  }
  return true;
}

void test_rejects_31x31() {
  TempFile file("31x31");
  write_text(file.path(), map_json(31, 31, {{0, 0}}, {{30, 30}}));

  std::string error;
  const auto terrain = load_terrain(file.path(), error);
  CHECK(terrain == nullptr);
  CHECK(error.find("map is smaller than 32x32") != std::string::npos);
}

void test_accepts_64x64() {
  TempFile file("64x64");
  write_text(file.path(), map_json(64, 64, {{0, 0}}, {{63, 63}}));

  std::string error;
  const auto terrain = load_terrain(file.path(), error);
  CHECK(terrain != nullptr);
  if (terrain == nullptr) {
    return;
  }
  CHECK_EQ(terrain->tile_width, 64);
  CHECK_EQ(terrain->tile_height, 64);
  CHECK_EQ(terrain->data.size(), 64);
  CHECK_EQ(terrain->data.front().size(), 64);
  CHECK_EQ(terrain->starts().size(), 1);
  CHECK_EQ(terrain->targets().size(), 1);
  CHECK(terrain->starts().front() == std::make_pair(0, 0));
  CHECK(terrain->targets().front() == std::make_pair(63, 63));

  AStarUnit unit(0, 0, 63, 63);
  run_to_end(unit, *terrain);
  CHECK(unit.state() == AbstractUnit::State::Finished);
  CHECK_EQ(unit.history().size(), 127);
  CHECK(is_valid_path(unit.history(), *terrain, {0, 0}, {63, 63}));
}

void test_32x32_without_elevation() {
  TempFile file("32x32-open");
  write_text(file.path(), map_json(32, 32, {{0, 0}}, {{31, 31}}));

  std::string error;
  const auto world = load_world(file.path(), error);
  CHECK(world != nullptr);
  if (world == nullptr) {
    return;
  }
  CHECK(world->valid());
  CHECK_EQ(world->units.size(), 1);

  const auto finished = drain(*world);
  CHECK_EQ(finished.size(), 1);
  const AbstractUnit& unit = *world->units.at(1);
  CHECK(unit.state() == AbstractUnit::State::Finished);
  CHECK_EQ(unit.history().size(), 63);
  CHECK(is_valid_path(unit.history(), *world->terrain(), {0, 0}, {31, 31}));
}

void test_demo_map_regression() {
  const std::filesystem::path path =
      std::filesystem::path(ANCHOR_BOAT_TEST_DIR) /
      "take_home_project_corrected.json";

  std::string error;
  const auto world = load_world(path, error);
  CHECK(world != nullptr);
  if (world == nullptr) {
    return;
  }

  drain(*world);
  const AbstractUnit& unit = *world->units.at(1);
  CHECK(unit.state() == AbstractUnit::State::Finished);
  CHECK_EQ(unit.history().size(), 96);
  CHECK(is_valid_path(unit.history(), *world->terrain(), {0, 25}, {30, 8}));
}

void test_demo_map_all_algorithms() {
  const std::filesystem::path path =
      std::filesystem::path(ANCHOR_BOAT_TEST_DIR) /
      "take_home_project_corrected.json";
  constexpr GridAlgorithm kAlgorithms[] = {
      GridAlgorithm::AStar, GridAlgorithm::Dijkstra, GridAlgorithm::Bfs,
      GridAlgorithm::Dfs};
  std::size_t astar_size = 0;
  std::size_t dfs_size = 0;

  for (const GridAlgorithm algorithm : kAlgorithms) {
    std::string error;
    const auto world = load_world(path, error, algorithm);
    CHECK(world != nullptr);
    if (!world) {
      continue;
    }
    const auto finished = drain(*world);
    CHECK_EQ(finished.size(), 1);
    const AbstractUnit& unit = *world->units.at(1);
    CHECK(unit.state() == AbstractUnit::State::Finished);
    CHECK(is_valid_path(unit.history(), *world->terrain(), {0, 25}, {30, 8}));
    if (algorithm == GridAlgorithm::AStar) {
      astar_size = unit.history().size();
    } else if (algorithm == GridAlgorithm::Dfs) {
      dfs_size = unit.history().size();
    }
  }
  CHECK(astar_size > 0);
  CHECK(dfs_size > astar_size);
}

void test_rejects_non_square_grid() {
  TempFile file("non-square");
  write_text(file.path(), map_json(32, 31, {{0, 0}}, {{31, 30}}));

  std::string error;
  const auto terrain = load_terrain(file.path(), error);
  CHECK(terrain == nullptr);
  CHECK(error.find("tile data is not a square grid") != std::string::npos);
}

void test_rejects_bad_tiles() {
  TempFile file("bad-tiles");

  nlohmann::json document =
      nlohmann::json::parse(map_json(32, 32, {{0, 0}}, {{31, 31}}));
  document["layers"][0]["data"][5] = 2;
  write_text(file.path(), document.dump());

  std::string error;
  const auto terrain = load_terrain(file.path(), error);
  CHECK(terrain == nullptr);
  CHECK(error.find("invalid tile at 5,0") != std::string::npos);

  document["layers"][0]["data"][5] = "oops";
  write_text(file.path(), document.dump());

  const auto non_number = load_terrain(file.path(), error);
  CHECK(non_number == nullptr);
  CHECK(error.find("tile is not a number at 5,0") != std::string::npos);
}

void test_rejects_missing_markers() {
  TempFile file("missing-markers");

  std::string error;
  write_text(file.path(), map_json(32, 32, {}, {{0, 0}}));
  const auto no_start = load_terrain(file.path(), error);
  CHECK(no_start == nullptr);
  CHECK(error.find("map must contain at least one start tile") !=
        std::string::npos);

  write_text(file.path(), map_json(32, 32, {{0, 0}}, {}));
  const auto no_target = load_terrain(file.path(), error);
  CHECK(no_target == nullptr);
  CHECK(error.find("map must contain at least one target tile") !=
        std::string::npos);
}

void test_rejects_marker_count_mismatch() {
  TempFile file("marker-mismatch");
  write_text(file.path(), map_json(32, 32, {{0, 0}, {1, 0}},
                                   {{10, 10}, {11, 11}, {12, 12}}));

  std::string error;
  const auto world = load_world(file.path(), error);
  CHECK(world == nullptr);
  CHECK(error.find("map needs one common target or one target per start") !=
        std::string::npos);
}

void test_row_major_loading() {
  TempFile file("row-major");
  write_text(file.path(), map_json(32, 32, {{5, 7}}, {{9, 11}}, {{3, 2}}));

  std::string error;
  const auto terrain = load_terrain(file.path(), error);
  CHECK(terrain != nullptr);
  if (terrain == nullptr) {
    return;
  }
  CHECK(terrain->data[2][3] == kElevated);
  CHECK(terrain->data[7][5] == kStart);
  CHECK(terrain->data[11][9] == kTarget);
  CHECK(terrain->starts().front() == std::make_pair(5, 7));
  CHECK(terrain->targets().front() == std::make_pair(9, 11));
}

void test_accepts_multiple_units() {
  TempFile file("multiple-units");
  write_text(file.path(),
             map_json(32, 32, {{0, 0}, {1, 0}, {2, 0}}, {{20, 20}}));

  std::string error;
  const auto world = load_world(file.path(), error);
  CHECK(world != nullptr);
  if (world == nullptr) {
    return;
  }
  CHECK_EQ(world->units.size(), 3);
}

void test_rejects_bad_documents() {
  struct Case {
    const char* tag;
    const char* text;
    const char* error;
  };
  const std::vector<Case> cases = {
      {"garbage", "{", "invalid JSON"},
      {"no-layers", R"({"layers":[]})", "missing layer data"},
      {"no-data", R"({"layers":[{}]})", "missing tile data"},
      {"empty-data", R"({"layers":[{"data":[]}]})", "missing tile data"},
  };

  for (const auto& test : cases) {
    TempFile file(test.tag);
    write_text(file.path(), test.text);

    std::string error;
    const auto terrain = load_terrain(file.path(), error);
    CHECK(terrain == nullptr);
    CHECK(error.find(test.error) != std::string::npos);
  }

  std::string error;
  const auto missing = load_terrain(
      std::filesystem::temp_directory_path() / "anchor-boat-missing.json",
      error);
  CHECK(missing == nullptr);
  CHECK(error.find("cannot open") != std::string::npos);
}

void test_start_equals_target() {
  const TerrainGrid terrain = make_grid(32);
  AStarUnit unit(5, 5, 5, 5);

  run_to_end(unit, terrain);
  CHECK(unit.state() == AbstractUnit::State::Finished);
  CHECK_EQ(unit.history().size(), 1);
  CHECK(unit.history().front() == std::make_pair(5, 5));
}

void test_adjacent_target() {
  const TerrainGrid terrain = make_grid(32);
  AStarUnit unit(4, 4, 5, 4);

  run_to_end(unit, terrain);
  CHECK(unit.state() == AbstractUnit::State::Finished);
  CHECK_EQ(unit.history().size(), 2);
  CHECK(is_valid_path(unit.history(), terrain, {4, 4}, {5, 4}));
}

void test_wall_forces_detour() {
  std::vector<std::pair<int, int>> wall;
  for (int y = 0; y < 32; ++y) {
    if (y != 15) {
      wall.emplace_back(16, y);
    }
  }

  const TerrainGrid terrain = make_grid(32, wall);
  AStarUnit unit(0, 16, 31, 16);

  run_to_end(unit, terrain);
  CHECK(unit.state() == AbstractUnit::State::Finished);
  CHECK_EQ(unit.history().size(), 34);
  CHECK(is_valid_path(unit.history(), terrain, {0, 16}, {31, 16}));

  bool used_gap = false;
  for (const auto& position : unit.history()) {
    used_gap = used_gap || position == std::make_pair(16, 15);
  }
  CHECK(used_gap);
}

void test_wall_blocks_target() {
  std::vector<std::pair<int, int>> wall;
  for (int y = 0; y < 32; ++y) {
    wall.emplace_back(16, y);
  }

  const TerrainGrid terrain = make_grid(32, wall);
  AStarUnit unit(0, 16, 31, 16);

  run_to_end(unit, terrain);
  CHECK(unit.state() == AbstractUnit::State::Failed);
  CHECK(unit.history().empty());
}

void test_elevated_endpoints() {
  const TerrainGrid elevated_start = make_grid(32, {{5, 5}});
  AStarUnit from_elevated(5, 5, 10, 10);
  run_to_end(from_elevated, elevated_start);
  CHECK(from_elevated.state() == AbstractUnit::State::Failed);

  const TerrainGrid elevated_target = make_grid(32, {{10, 10}});
  AStarUnit to_elevated(5, 5, 10, 10);
  run_to_end(to_elevated, elevated_target);
  CHECK(to_elevated.state() == AbstractUnit::State::Failed);
}

void test_out_of_bounds_unit() {
  const TerrainGrid terrain = make_grid(32);

  AStarUnit negative_start(-1, 0, 5, 5);
  run_to_end(negative_start, terrain);
  CHECK(negative_start.state() == AbstractUnit::State::Failed);

  AStarUnit past_width_start(0, 0, 32, 0);
  run_to_end(past_width_start, terrain);
  CHECK(past_width_start.state() == AbstractUnit::State::Failed);

  AStarUnit past_height_target(0, 0, 0, 32);
  run_to_end(past_height_target, terrain);
  CHECK(past_height_target.state() == AbstractUnit::State::Failed);
}

void test_border_to_border_path() {
  const TerrainGrid terrain = make_grid(32);
  AStarUnit unit(31, 0, 0, 31);

  run_to_end(unit, terrain);
  CHECK(unit.state() == AbstractUnit::State::Finished);
  CHECK_EQ(unit.history().size(), 63);
  CHECK(is_valid_path(unit.history(), terrain, {31, 0}, {0, 31}));
}

void test_search_is_deterministic() {
  const TerrainGrid terrain = make_grid(32);
  AStarUnit first(0, 0, 31, 31);
  AStarUnit second(0, 0, 31, 31);

  run_to_end(first, terrain);
  run_to_end(second, terrain);
  CHECK(first.state() == AbstractUnit::State::Finished);
  CHECK(second.state() == AbstractUnit::State::Finished);
  CHECK(first.history() == second.history());
}

void test_poll_does_not_repeat_finished_ids() {
  TempFile file("poll-idempotent");
  write_text(file.path(), map_json(32, 32, {{0, 0}}, {{31, 31}}));

  std::string error;
  const auto world = load_world(file.path(), error);
  CHECK(world != nullptr);
  if (world == nullptr) {
    return;
  }

  drain(*world);
  const AbstractUnit& unit = *world->units.at(1);
  CHECK(unit.state() == AbstractUnit::State::Finished);
  CHECK_EQ(unit.history().size(), 63);

  std::vector<int> extra;
  for (int poll = 0; poll < 3; ++poll) {
    world->poll(extra);
  }
  CHECK(extra.empty());
  CHECK(unit.state() == AbstractUnit::State::Finished);
}

void test_common_target_has_one_finished_unit() {
  TempFile file("common-target");
  write_text(file.path(),
             map_json(32, 32, {{0, 0}, {1, 0}, {2, 0}}, {{20, 20}}));

  std::string error;
  const auto world = load_world(file.path(), error);
  CHECK(world != nullptr);
  if (world == nullptr) {
    return;
  }

  const auto finished = drain(*world);
  CHECK_EQ(finished.size(), 3);

  int finished_count = 0;
  std::set<std::pair<int, int>> positions;
  for (const auto& [id, unit] : world->units) {
    if (unit->state() == AbstractUnit::State::Finished) {
      ++finished_count;
      CHECK(unit->position() == std::make_pair(20, 20));
      CHECK(is_valid_path(unit->history(), *world->terrain(),
                          unit->history().front(), {20, 20}));
    }
    CHECK(positions.insert(unit->position()).second);
  }
  CHECK_EQ(finished_count, 1);
  CHECK_EQ(positions.size(), 3);
}

void test_distinct_targets_all_finish() {
  TempFile file("distinct-targets");
  write_text(file.path(), map_json(32, 32, {{0, 0}, {1, 0}, {2, 0}},
                                   {{20, 20}, {21, 21}, {22, 22}}));

  std::string error;
  const auto world = load_world(file.path(), error);
  CHECK(world != nullptr);
  if (world == nullptr) {
    return;
  }

  const auto finished = drain(*world);
  CHECK_EQ(finished.size(), 3);

  const std::vector<std::pair<int, int>> starts = {{0, 0}, {1, 0}, {2, 0}};
  const std::vector<std::pair<int, int>> targets = {
      {20, 20}, {21, 21}, {22, 22}};
  for (std::size_t i = 0; i < starts.size(); ++i) {
    const AbstractUnit& unit = *world->units.at(static_cast<int>(i) + 1);
    CHECK(unit.state() == AbstractUnit::State::Finished);
    CHECK(is_valid_path(unit.history(), *world->terrain(), starts[i],
                        targets[i]));
  }
}

void test_all_algorithms_on_open_grid() {
  constexpr GridAlgorithm kAlgorithms[] = {
      GridAlgorithm::AStar, GridAlgorithm::Dijkstra, GridAlgorithm::Bfs,
      GridAlgorithm::Dfs};
  const TerrainGrid terrain = make_grid(32);

  for (const GridAlgorithm algorithm : kAlgorithms) {
    auto unit = make_unit(algorithm, 0, 0, 31, 31);
    CHECK(unit != nullptr);
    if (!unit) {
      continue;
    }
    run_to_end(*unit, terrain);
    CHECK(unit->state() == AbstractUnit::State::Finished);
    CHECK(is_valid_path(unit->history(), terrain, {0, 0}, {31, 31}));
    CHECK(unit->snapshot().algorithm == algorithm);
    if (algorithm == GridAlgorithm::Dfs) {
      CHECK(unit->history().size() >= std::size_t{63});
    } else {
      CHECK_EQ(unit->history().size(), std::size_t{63});
    }
  }
}

void test_all_algorithms_trivial_paths() {
  constexpr GridAlgorithm kAlgorithms[] = {
      GridAlgorithm::AStar, GridAlgorithm::Dijkstra, GridAlgorithm::Bfs,
      GridAlgorithm::Dfs};
  const TerrainGrid terrain = make_grid(32);

  for (const GridAlgorithm algorithm : kAlgorithms) {
    auto same = make_unit(algorithm, 5, 5, 5, 5);
    auto adjacent = make_unit(algorithm, 4, 4, 5, 4);
    CHECK(same != nullptr);
    CHECK(adjacent != nullptr);
    if (!same || !adjacent) {
      continue;
    }
    run_to_end(*same, terrain);
    CHECK(same->state() == AbstractUnit::State::Finished);
    CHECK_EQ(same->history().size(), std::size_t{1});
    CHECK(is_valid_path(same->history(), terrain, {5, 5}, {5, 5}));

    run_to_end(*adjacent, terrain);
    CHECK(adjacent->state() == AbstractUnit::State::Finished);
    CHECK_EQ(adjacent->history().size(), std::size_t{2});
    CHECK(is_valid_path(adjacent->history(), terrain, {4, 4}, {5, 4}));
  }
}

void test_all_algorithms_fail_without_path() {
  constexpr GridAlgorithm kAlgorithms[] = {
      GridAlgorithm::AStar, GridAlgorithm::Dijkstra, GridAlgorithm::Bfs,
      GridAlgorithm::Dfs};
  std::vector<std::pair<int, int>> wall;
  for (int y = 0; y < 32; ++y) {
    wall.emplace_back(16, y);
  }
  const TerrainGrid terrain = make_grid(32, wall);

  for (const GridAlgorithm algorithm : kAlgorithms) {
    auto unit = make_unit(algorithm, 0, 16, 31, 16);
    CHECK(unit != nullptr);
    if (!unit) {
      continue;
    }
    run_to_end(*unit, terrain);
    CHECK(unit->state() == AbstractUnit::State::Failed);
    CHECK(unit->history().empty());
  }
}

void test_all_algorithms_reject_bad_endpoints() {
  constexpr GridAlgorithm kAlgorithms[] = {
      GridAlgorithm::AStar, GridAlgorithm::Dijkstra, GridAlgorithm::Bfs,
      GridAlgorithm::Dfs};
  const TerrainGrid elevated_start = make_grid(32, {{5, 5}});
  const TerrainGrid elevated_target = make_grid(32, {{10, 10}});
  const TerrainGrid terrain = make_grid(32);

  for (const GridAlgorithm algorithm : kAlgorithms) {
    auto from_elevated = make_unit(algorithm, 5, 5, 10, 10);
    auto to_elevated = make_unit(algorithm, 5, 5, 10, 10);
    auto negative_start = make_unit(algorithm, -1, 0, 5, 5);
    auto past_width_start = make_unit(algorithm, 0, 0, 32, 0);
    auto past_height_target = make_unit(algorithm, 0, 0, 0, 32);
    CHECK(from_elevated != nullptr);
    CHECK(to_elevated != nullptr);
    CHECK(negative_start != nullptr);
    CHECK(past_width_start != nullptr);
    CHECK(past_height_target != nullptr);
    if (!from_elevated || !to_elevated || !negative_start ||
        !past_width_start || !past_height_target) {
      continue;
    }

    run_to_end(*from_elevated, elevated_start);
    run_to_end(*to_elevated, elevated_target);
    run_to_end(*negative_start, terrain);
    run_to_end(*past_width_start, terrain);
    run_to_end(*past_height_target, terrain);
    CHECK(from_elevated->state() == AbstractUnit::State::Failed);
    CHECK(to_elevated->state() == AbstractUnit::State::Failed);
    CHECK(negative_start->state() == AbstractUnit::State::Failed);
    CHECK(past_width_start->state() == AbstractUnit::State::Failed);
    CHECK(past_height_target->state() == AbstractUnit::State::Failed);
  }
}

void test_algorithm_parsing_and_names() {
  CHECK(parse_grid_algorithm("astar") == GridAlgorithm::AStar);
  CHECK(parse_grid_algorithm("dijkstra") == GridAlgorithm::Dijkstra);
  CHECK(parse_grid_algorithm("bfs") == GridAlgorithm::Bfs);
  CHECK(parse_grid_algorithm("dfs") == GridAlgorithm::Dfs);
  CHECK(!parse_grid_algorithm("best").has_value());
  CHECK(!parse_grid_algorithm("A*").has_value());
  CHECK(std::string(grid_algorithm_name(GridAlgorithm::AStar)) == "A*");
  CHECK(std::string(grid_algorithm_name(GridAlgorithm::Dijkstra)) ==
        "Dijkstra");
  CHECK(std::string(grid_algorithm_name(GridAlgorithm::Bfs)) == "BFS");
  CHECK(std::string(grid_algorithm_name(GridAlgorithm::Dfs)) == "DFS");
  CHECK(std::string(grid_algorithm_tokens()).find("bfs") != std::string::npos);

  auto unit = make_unit(GridAlgorithm::Dfs, 0, 0, 1, 0);
  CHECK(unit != nullptr);
  if (unit) {
    CHECK(unit->algorithm() == GridAlgorithm::Dfs);
    CHECK(unit->snapshot().algorithm == GridAlgorithm::Dfs);
  }
}

void test_all_algorithms_multi_unit_targets() {
  constexpr GridAlgorithm kAlgorithms[] = {
      GridAlgorithm::AStar, GridAlgorithm::Dijkstra, GridAlgorithm::Bfs,
      GridAlgorithm::Dfs};
  TempFile distinct("all-algorithms-distinct");
  write_text(distinct.path(), map_json(32, 32, {{0, 0}, {1, 0}, {2, 0}},
                                       {{20, 20}, {21, 21}, {22, 22}}));
  const std::vector<std::pair<int, int>> starts = {{0, 0}, {1, 0}, {2, 0}};
  const std::vector<std::pair<int, int>> targets = {
      {20, 20}, {21, 21}, {22, 22}};

  for (const GridAlgorithm algorithm : kAlgorithms) {
    std::string error;
    const auto world = load_world(distinct.path(), error, algorithm);
    CHECK(world != nullptr);
    if (!world) {
      continue;
    }
    CHECK(world->algorithm() == algorithm);
    const auto finished = drain(*world);
    CHECK_EQ(finished.size(), 3);
    for (std::size_t i = 0; i < starts.size(); ++i) {
      const AbstractUnit& unit = *world->units.at(static_cast<int>(i) + 1);
      CHECK(unit.state() == AbstractUnit::State::Finished);
      CHECK(is_valid_path(unit.history(), *world->terrain(), starts[i],
                          targets[i]));
    }
  }

  TempFile common("all-algorithms-common");
  write_text(common.path(),
             map_json(32, 32, {{0, 0}, {1, 0}, {2, 0}}, {{20, 20}}));
  for (const GridAlgorithm algorithm : kAlgorithms) {
    std::string error;
    const auto world = load_world(common.path(), error, algorithm);
    CHECK(world != nullptr);
    if (!world) {
      continue;
    }
    CHECK(world->algorithm() == algorithm);
    const auto finished = drain(*world);
    CHECK_EQ(finished.size(), 3);

    int finished_count = 0;
    std::set<std::pair<int, int>> positions;
    for (const auto& [id, unit] : world->units) {
      if (unit->state() == AbstractUnit::State::Finished) {
        ++finished_count;
        CHECK(unit->position() == std::make_pair(20, 20));
      }
      CHECK(positions.insert(unit->position()).second);
    }
    CHECK_EQ(finished_count, 1);
    CHECK_EQ(positions.size(), 3);
  }
}

}  // namespace

int main() {
  test_rejects_31x31();
  test_accepts_64x64();
  test_32x32_without_elevation();
  test_demo_map_regression();
  test_demo_map_all_algorithms();

  test_rejects_non_square_grid();
  test_rejects_bad_tiles();
  test_rejects_missing_markers();
  test_rejects_marker_count_mismatch();
  test_row_major_loading();
  test_accepts_multiple_units();
  test_rejects_bad_documents();

  test_start_equals_target();
  test_adjacent_target();
  test_wall_forces_detour();
  test_wall_blocks_target();
  test_elevated_endpoints();
  test_out_of_bounds_unit();
  test_border_to_border_path();
  test_search_is_deterministic();
  test_poll_does_not_repeat_finished_ids();
  test_common_target_has_one_finished_unit();
  test_distinct_targets_all_finish();
  test_all_algorithms_on_open_grid();
  test_all_algorithms_trivial_paths();
  test_all_algorithms_fail_without_path();
  test_all_algorithms_reject_bad_endpoints();
  test_algorithm_parsing_and_names();
  test_all_algorithms_multi_unit_targets();

  if (failures != 0) {
    std::cerr << failures << " check(s) failed\n";
    return 1;
  }
  std::cout << "all edge-case tests passed\n";
  return 0;
}
