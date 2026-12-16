#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/terrain.hpp"
#include "core/world.hpp"
#include "frontend/anchor-playback.hpp"
#include "frontend/anchor-simulation.hpp"

namespace {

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

std::filesystem::path fixture_path(const char* name) {
  return std::filesystem::path(ANCHOR_BOAT_TEST_DIR) / name;
}

std::unique_ptr<World> load_world(const std::filesystem::path& path,
                                  std::string& error) {
  std::stringstream stream;
  std::unique_ptr<World> world(
      WorldFactory::createWorld(path.string(), stream));
  error = stream.str();
  return world;
}

class TempFile {
 public:
  TempFile() : path_(temporary_path()) {}
  ~TempFile() {
    std::error_code error;
    std::filesystem::remove(path_, error);
  }
  TempFile(const TempFile&) = delete;
  TempFile& operator=(const TempFile&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  static std::filesystem::path temporary_path() {
    static int serial = 0;
    return std::filesystem::temp_directory_path() /
           ("anchor-simulation-test-" + std::to_string(++serial) + ".json");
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

std::string walled_map_json() {
  constexpr int kSide = 32;
  constexpr int kWallX = 16;
  std::vector<float> tiles(static_cast<std::size_t>(kSide) * kSide,
                           TerrainGrid::kGround);
  for (int y = 0; y < kSide; ++y) {
    tiles[static_cast<std::size_t>(y) * kSide + kWallX] =
        TerrainGrid::kElevated;
  }
  tiles[static_cast<std::size_t>(16) * kSide + 0] = TerrainGrid::kStart;
  tiles[static_cast<std::size_t>(16) * kSide + 31] = TerrainGrid::kTarget;

  nlohmann::json layer;
  layer["name"] = "walled";
  layer["data"] = tiles;

  nlohmann::json document;
  document["layers"] = nlohmann::json::array();
  document["layers"].push_back(layer);
  return document.dump();
}

void test_single_unit() {
  std::string error;
  std::unique_ptr<World> world =
      load_world(fixture_path("take_home_project_corrected.json"), error);
  CHECK(world != nullptr);
  if (!world) {
    return;
  }

  AnchorSimulation simulation(std::move(world));

  for (const auto& entry : simulation.world().units) {
    const AbstractUnit& unit = *entry.second;
    CHECK(unit.state() != AbstractUnit::State::Ready);
    CHECK(unit.state() != AbstractUnit::State::Searching);
  }

  std::map<int, std::pair<int, int>> before;
  for (const auto& entry : simulation.world().units) {
    before.emplace(entry.first, entry.second->position());
  }

  simulation.step();
  CHECK_EQ(simulation.ticks(), 1);

  bool moved = false;
  for (const auto& entry : simulation.world().units) {
    moved = moved || entry.second->position() != before.at(entry.first);
  }
  CHECK(moved);

  std::size_t polls = 0;
  while (!simulation.complete() && polls < 1000000) {
    simulation.step();
    ++polls;
  }

  CHECK(simulation.complete());
  for (const auto& entry : simulation.world().units) {
    const AbstractUnit& unit = *entry.second;
    CHECK(unit.state() == AbstractUnit::State::Finished ||
          unit.state() == AbstractUnit::State::Failed);
  }
  CHECK_EQ(simulation.finished(), simulation.world().units.size());

  const int ticks = simulation.ticks();
  std::vector<AbstractUnit::State> states;
  for (const auto& entry : simulation.world().units) {
    states.push_back(entry.second->state());
  }

  simulation.step();
  CHECK_EQ(simulation.ticks(), ticks);

  std::vector<AbstractUnit::State> after;
  for (const auto& entry : simulation.world().units) {
    after.push_back(entry.second->state());
  }
  CHECK(states == after);
}

void test_multi_unit_common_target() {
  std::string error;
  std::unique_ptr<World> world =
      load_world(fixture_path("multi_units_common.json"), error);
  CHECK(world != nullptr);
  if (!world) {
    return;
  }

  AnchorSimulation simulation(std::move(world));
  const std::size_t unit_count = simulation.world().units.size();
  CHECK_EQ(unit_count, std::size_t{3});

  for (const auto& entry : simulation.world().units) {
    const AbstractUnit& unit = *entry.second;
    CHECK(unit.state() != AbstractUnit::State::Ready);
    CHECK(unit.state() != AbstractUnit::State::Searching);
  }

  std::size_t polls = 0;
  while (!simulation.complete() && polls < 1000000) {
    simulation.step();
    ++polls;
  }

  CHECK(simulation.complete());
  CHECK_EQ(simulation.finished(), unit_count);

  std::size_t finished = 0;
  std::set<std::pair<int, int>> positions;
  for (const auto& entry : simulation.world().units) {
    const AbstractUnit& unit = *entry.second;
    const AbstractUnit::State state = unit.state();
    CHECK(state == AbstractUnit::State::Finished ||
          state == AbstractUnit::State::Failed);
    if (state == AbstractUnit::State::Finished) {
      ++finished;
    }
    CHECK(positions.insert(unit.position()).second);
  }
  CHECK_EQ(finished, std::size_t{1});
}

void test_unreachable_target() {
  TempFile file;
  write_text(file.path(), walled_map_json());

  std::string error;
  std::unique_ptr<World> world = load_world(file.path(), error);
  CHECK(world != nullptr);
  if (!world) {
    return;
  }
  CHECK_EQ(world->units.size(), std::size_t{1});

  AnchorSimulation simulation(std::move(world));
  const AbstractUnit& unit = *simulation.world().units.at(1);
  CHECK(unit.state() == AbstractUnit::State::Failed);
  CHECK_EQ(simulation.finished(), std::size_t{1});
  CHECK(simulation.complete());
}

void test_playback() {
  std::string error;
  std::unique_ptr<World> world =
      load_world(fixture_path("take_home_project_corrected.json"), error);
  CHECK(world != nullptr);
  if (!world) {
    return;
  }

  AnchorSimulation simulation(std::move(world));
  UiState ui;

  advance_playback(simulation, ui, 1.0);
  CHECK_EQ(simulation.ticks(), 0);
  CHECK_EQ(ui.accumulator, 0.0);

  ui.playback = Playback::Running;
  advance_playback(simulation, ui, 0.5);
  CHECK_EQ(simulation.ticks(), 4);

  ui.accumulator = 0.5;
  ui.change_speed(1);
  CHECK_EQ(ui.ticks_per_second, 16);
  CHECK_EQ(ui.accumulator, 0.0);

  while (ui.ticks_per_second < 60) {
    ui.change_speed(1);
  }
  CHECK_EQ(ui.ticks_per_second, 60);

  while (ui.ticks_per_second > 1) {
    ui.change_speed(-1);
  }
  CHECK_EQ(ui.ticks_per_second, 1);

  CHECK(std::string(status_label(true, true)) == "DONE");
  CHECK(std::string(status_label(false, true)) == "PAUSED");
  CHECK(std::string(status_label(false, false)).empty());

  std::unique_ptr<World> cap_world =
      load_world(fixture_path("take_home_project_corrected.json"), error);
  CHECK(cap_world != nullptr);
  if (!cap_world) {
    return;
  }
  AnchorSimulation cap_simulation(std::move(cap_world));
  UiState cap_ui;
  cap_ui.playback = Playback::Running;
  cap_ui.ticks_per_second = 60;
  advance_playback(cap_simulation, cap_ui, 10.0);
  CHECK_EQ(cap_simulation.ticks(), kMaxCatchUpTicks);
  CHECK_EQ(cap_ui.accumulator, 0.0);
}

}  // namespace

int main() {
  test_single_unit();
  test_multi_unit_common_target();
  test_unreachable_target();
  test_playback();

  if (failures != 0) {
    std::cerr << failures << " failure(s)\n";
    return EXIT_FAILURE;
  }
  std::cout << "anchor-simulation tests passed\n";
  return EXIT_SUCCESS;
}
