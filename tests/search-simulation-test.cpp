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

#include "core/terrain.hpp"
#include "core/world.hpp"
#include "frontend/anchor-simulation.hpp"
#include "frontend/search-simulation.hpp"

/*
 *  Search simulation coverage:
 *  - Fresh views: ticks 0, one Ready unit, empty lists
 *  - One expansion per searching unit per tick
 *  - Filtered open list has g/h/f and never contains closed tiles
 *  - A solved unit holds the shortest path in history and leaves the search
 *  - A map with no path fails the search
 *  - Handoff finishes remaining searches; solved units animate, no-path units stay
 *  - Handoff at tick 0 solves paths before playback
 *  - Handoff with no path: playback is complete immediately
 *  - Reset clears ticks, lists, and unit state
 */

namespace {

constexpr float kGround = TerrainGrid::kGround;
constexpr float kElevated = TerrainGrid::kElevated;
constexpr float kStart = TerrainGrid::kStart;
constexpr float kTarget = TerrainGrid::kTarget;
constexpr std::size_t kMaxPolls = 100000;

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
        "anchor-search-test-" + std::to_string(++serial) + '-' + tag + ".json";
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
  layer["name"] = "test";
  layer["data"] = tiles;
  nlohmann::json document;
  document["layers"] = nlohmann::json::array();
  document["layers"].push_back(layer);
  return document.dump();
}

std::unique_ptr<World> load_world(
    const std::filesystem::path& path,
    GridAlgorithm algorithm = GridAlgorithm::AStar) {
  std::stringstream error;
  std::unique_ptr<World> world(
      WorldFactory::createWorld(path.string(), algorithm, error));
  if (!world) {
    ++failures;
    std::cerr << "cannot load " << path << ": " << error.str() << '\n';
  }
  return world;
}

std::unique_ptr<World> make_world(
    const std::vector<std::pair<int, int>>& starts,
    const std::vector<std::pair<int, int>>& targets,
    const std::vector<std::pair<int, int>>& elevated,
    const std::filesystem::path& path,
    GridAlgorithm algorithm = GridAlgorithm::AStar) {
  write_text(path, map_json(32, 32, starts, targets, elevated));
  return load_world(path, algorithm);
}

void run_until_complete(SearchSimulation& simulation) {
  std::size_t guard = 0;
  while (!simulation.search_complete() && guard < kMaxPolls) {
    simulation.step();
    ++guard;
  }
  CHECK(guard < kMaxPolls);
}

void test_fresh_view() {
  TempFile file("fresh");
  auto world = make_world({{0, 0}}, {{0, 3}}, {}, file.path());
  CHECK(world != nullptr);
  SearchSimulation simulation(std::move(world), file.path().string());

  CHECK_EQ(simulation.ticks(), 0);
  CHECK_EQ(simulation.units(), std::size_t{1});
  CHECK(!simulation.search_complete());
  CHECK_EQ(simulation.found(), std::size_t{0});
  CHECK_EQ(simulation.failed(), std::size_t{0});

  const SearchSnapshot& view = simulation.view(1);
  CHECK(view.state == AbstractUnit::State::Ready);
  CHECK(view.algorithm == GridAlgorithm::AStar);
  CHECK(simulation.world().algorithm() == GridAlgorithm::AStar);
  CHECK(view.open.empty());
  CHECK(view.closed.empty());
  CHECK_EQ(view.expanded.first, -1);
  CHECK_EQ(view.expanded.second, -1);
}

void test_one_expansion_per_tick() {
  TempFile file("tick");
  auto world = make_world({{0, 0}}, {{0, 3}}, {}, file.path());
  CHECK(world != nullptr);
  SearchSimulation simulation(std::move(world), file.path().string());

  simulation.step();
  CHECK_EQ(simulation.ticks(), 1);
  const SearchSnapshot& view = simulation.view(1);
  CHECK(view.state == AbstractUnit::State::Searching);
  CHECK_EQ(view.closed.size(), std::size_t{1});
  CHECK_EQ(view.closed.front().x, 0);
  CHECK_EQ(view.closed.front().y, 0);
  CHECK_EQ(view.closed.front().cost, 0);
  CHECK_EQ(view.closed.front().parent_x, -1);
  CHECK_EQ(view.expanded.first, 0);
  CHECK_EQ(view.expanded.second, 0);
  CHECK(!view.open.empty());
  // Start's neighbours are (0,1) and (1,0); both are live open entries.
  CHECK_EQ(view.open.size(), std::size_t{2});
  CHECK_EQ(view.open.front().priority, 3);
  CHECK_EQ(view.open.front().x, 0);
  CHECK_EQ(view.open.front().y, 1);
  bool saw_one_zero = false;
  for (const SearchFrontierEntry& entry : view.open) {
    CHECK(entry.cost >= 0);
    CHECK_EQ(entry.cost + entry.estimate, entry.priority);
    if (entry.x == 0 && entry.y == 0) {
      saw_one_zero = true;
    }
  }
  CHECK(!saw_one_zero);

  run_until_complete(simulation);
  const SearchSnapshot& done = simulation.view(1);
  CHECK(done.state == AbstractUnit::State::Moving);
  CHECK_EQ(done.closed.size(), std::size_t{4});
  CHECK_EQ(simulation.found(), std::size_t{1});
  CHECK_EQ(simulation.failed(), std::size_t{0});
  const std::vector<std::pair<int, int>>& history =
      simulation.world().units.at(1)->history();
  CHECK_EQ(history.size(), std::size_t{4});
  CHECK_EQ(history.front().first, 0);
  CHECK_EQ(history.front().second, 0);
  CHECK_EQ(history.back().first, 0);
  CHECK_EQ(history.back().second, 3);
}

void test_no_path_fails() {
  TempFile file("blocked");
  std::vector<std::pair<int, int>> walls;
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      if (dx != 0 || dy != 0) {
        walls.emplace_back(5 + dx, 5 + dy);
      }
    }
  }
  auto world = make_world({{0, 0}}, {{5, 5}}, walls, file.path());
  CHECK(world != nullptr);
  SearchSimulation simulation(std::move(world), file.path().string());

  run_until_complete(simulation);
  const SearchSnapshot& view = simulation.view(1);
  CHECK(view.state == AbstractUnit::State::Failed);
  CHECK(view.open.empty());
  CHECK(!view.closed.empty());
  CHECK_EQ(simulation.found(), std::size_t{0});
  CHECK_EQ(simulation.failed(), std::size_t{1});
}

void test_selective_handoff() {
  TempFile file("handoff");
  auto world =
      make_world({{0, 0}, {0, 10}}, {{0, 2}, {10, 10}}, {}, file.path());
  CHECK(world != nullptr);
  SearchSimulation simulation(std::move(world), file.path().string());

  // Three ticks solve unit 1's 3-tile path; unit 2 still needs expansions.
  simulation.step();
  simulation.step();
  simulation.step();
  CHECK(simulation.view(1).state == AbstractUnit::State::Moving);
  CHECK(simulation.view(2).state == AbstractUnit::State::Searching);
  CHECK(!simulation.search_complete());

  std::unique_ptr<World> handed = simulation.release_world();
  CHECK(handed != nullptr);
  CHECK(handed->units.at(1)->state() == AbstractUnit::State::Moving);
  CHECK(handed->units.at(2)->state() == AbstractUnit::State::Moving);

  AnchorSimulation playback(std::move(handed));
  CHECK(!playback.complete());
  std::size_t guard = 0;
  while (!playback.complete() && guard < kMaxPolls) {
    playback.step();
    ++guard;
  }
  CHECK(guard < kMaxPolls);

  const World& result = playback.world();
  CHECK(result.units.at(1)->state() == AbstractUnit::State::Finished);
  CHECK_EQ(result.units.at(1)->position().first, 0);
  CHECK_EQ(result.units.at(1)->position().second, 2);
  CHECK(result.units.at(2)->state() == AbstractUnit::State::Finished);
  CHECK_EQ(result.units.at(2)->position().first, 10);
  CHECK_EQ(result.units.at(2)->position().second, 10);
}

void test_handoff_at_start() {
  TempFile file("handoff-start");
  auto world = make_world({{0, 0}}, {{0, 3}}, {}, file.path());
  CHECK(world != nullptr);
  SearchSimulation simulation(std::move(world), file.path().string());

  std::unique_ptr<World> handed = simulation.release_world();
  CHECK(handed != nullptr);
  CHECK(handed->units.at(1)->state() == AbstractUnit::State::Moving);

  AnchorSimulation playback(std::move(handed));
  CHECK(!playback.complete());
  std::size_t guard = 0;
  while (!playback.complete() && guard < kMaxPolls) {
    playback.step();
    ++guard;
  }
  CHECK(guard < kMaxPolls);

  const World& result = playback.world();
  CHECK(result.units.at(1)->state() == AbstractUnit::State::Finished);
  CHECK_EQ(result.units.at(1)->position().first, 0);
  CHECK_EQ(result.units.at(1)->position().second, 3);
}

void test_handoff_without_path() {
  TempFile file("handoff-blocked");
  std::vector<std::pair<int, int>> walls;
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      if (dx != 0 || dy != 0) {
        walls.emplace_back(5 + dx, 5 + dy);
      }
    }
  }
  auto world = make_world({{0, 0}}, {{5, 5}}, walls, file.path());
  CHECK(world != nullptr);
  SearchSimulation simulation(std::move(world), file.path().string());
  run_until_complete(simulation);

  std::unique_ptr<World> handed = simulation.release_world();
  CHECK(handed != nullptr);
  const std::pair<int, int> start = handed->units.at(1)->position();
  AnchorSimulation playback(std::move(handed));
  CHECK(playback.complete());
  playback.step();
  const World& result = playback.world();
  CHECK(result.units.at(1)->state() == AbstractUnit::State::Failed);
  CHECK_EQ(result.units.at(1)->position().first, start.first);
  CHECK_EQ(result.units.at(1)->position().second, start.second);
}

void test_reset() {
  TempFile file("reset");
  auto world = make_world({{0, 0}}, {{0, 3}}, {}, file.path());
  CHECK(world != nullptr);
  SearchSimulation simulation(std::move(world), file.path().string());

  simulation.step();
  simulation.step();
  CHECK_EQ(simulation.ticks(), 2);
  CHECK_EQ(simulation.view(1).closed.size(), std::size_t{2});

  CHECK(simulation.reset());
  CHECK_EQ(simulation.ticks(), 0);
  CHECK(!simulation.search_complete());
  const SearchSnapshot& view = simulation.view(1);
  CHECK(view.state == AbstractUnit::State::Ready);
  CHECK(view.algorithm == GridAlgorithm::AStar);
  CHECK(simulation.world().algorithm() == GridAlgorithm::AStar);
  CHECK(view.open.empty());
  CHECK(view.closed.empty());
  CHECK_EQ(simulation.world().units.at(1)->position().first, 0);
  CHECK_EQ(simulation.world().units.at(1)->position().second, 0);
}

void test_views_for_each_algorithm() {
  constexpr GridAlgorithm kAlgorithms[] = {
      GridAlgorithm::AStar, GridAlgorithm::Dijkstra, GridAlgorithm::Bfs,
      GridAlgorithm::Dfs};

  for (const GridAlgorithm algorithm : kAlgorithms) {
    TempFile file(std::string("views-") + grid_algorithm_name(algorithm));
    auto world = make_world({{0, 0}}, {{0, 3}}, {}, file.path(), algorithm);
    CHECK(world != nullptr);
    if (!world) {
      continue;
    }
    SearchSimulation simulation(std::move(world), file.path().string());

    CHECK(simulation.world().algorithm() == algorithm);
    const SearchSnapshot& fresh = simulation.view(1);
    CHECK(fresh.state == AbstractUnit::State::Ready);
    CHECK(fresh.algorithm == algorithm);
    CHECK(fresh.open.empty());
    CHECK(fresh.closed.empty());

    simulation.step();
    const SearchSnapshot& view = simulation.view(1);
    CHECK(view.state == AbstractUnit::State::Searching);
    CHECK(view.algorithm == algorithm);
    CHECK_EQ(view.closed.size(), std::size_t{1});
    CHECK_EQ(view.closed.front().x, 0);
    CHECK_EQ(view.closed.front().y, 0);
    CHECK_EQ(view.closed.front().cost, 0);
    CHECK_EQ(view.closed.front().parent_x, -1);
    CHECK_EQ(view.closed.front().parent_y, -1);
    CHECK_EQ(view.expanded.first, view.closed.back().x);
    CHECK_EQ(view.expanded.second, view.closed.back().y);
    CHECK(!view.open.empty());

    if (algorithm == GridAlgorithm::Bfs || algorithm == GridAlgorithm::AStar) {
      CHECK(view.open.front().x == 0 && view.open.front().y == 1);
    } else {
      CHECK(view.open.front().x == 1 && view.open.front().y == 0);
    }

    std::set<std::pair<int, int>> closed;
    for (const SearchClosedEntry& entry : view.closed) {
      closed.emplace(entry.x, entry.y);
      CHECK((entry.parent_x == -1 && entry.parent_y == -1) ||
            (entry.parent_x >= 0 && entry.parent_x < 32 &&
             entry.parent_y >= 0 && entry.parent_y < 32));
    }
    int previous_priority = -1;
    for (const SearchFrontierEntry& entry : view.open) {
      CHECK(closed.find({entry.x, entry.y}) == closed.end());
      CHECK(entry.cost >= 0);
      if (algorithm == GridAlgorithm::AStar) {
        CHECK(entry.estimate >= 0);
        CHECK_EQ(entry.priority, entry.cost + entry.estimate);
      } else {
        CHECK_EQ(entry.estimate, -1);
        CHECK_EQ(entry.priority, entry.cost);
      }
      if (algorithm != GridAlgorithm::Dfs) {
        CHECK(entry.priority >= previous_priority);
        previous_priority = entry.priority;
      }
    }

    run_until_complete(simulation);
    const SearchSnapshot& done = simulation.view(1);
    CHECK(done.state == AbstractUnit::State::Moving ||
          done.state == AbstractUnit::State::Finished);
    CHECK_EQ(simulation.found(), std::size_t{1});
    CHECK_EQ(simulation.failed(), std::size_t{0});
    const auto& history = simulation.world().units.at(1)->history();
    CHECK(!history.empty());
    CHECK(history.front() == std::make_pair(0, 0));
    CHECK(history.back() == std::make_pair(0, 3));

    CHECK(simulation.reset());
    CHECK_EQ(simulation.ticks(), 0);
    CHECK(simulation.world().algorithm() == algorithm);
    const SearchSnapshot& reset = simulation.view(1);
    CHECK(reset.state == AbstractUnit::State::Ready);
    CHECK(reset.algorithm == algorithm);
    CHECK(reset.open.empty());
    CHECK(reset.closed.empty());
  }
}

void test_handoff_for_each_algorithm() {
  constexpr GridAlgorithm kAlgorithms[] = {
      GridAlgorithm::AStar, GridAlgorithm::Dijkstra, GridAlgorithm::Bfs,
      GridAlgorithm::Dfs};

  for (const GridAlgorithm algorithm : kAlgorithms) {
    TempFile file(std::string("handoff-") + grid_algorithm_name(algorithm));
    auto world = make_world({{0, 0}}, {{0, 3}}, {}, file.path(), algorithm);
    CHECK(world != nullptr);
    if (!world) {
      continue;
    }
    SearchSimulation simulation(std::move(world), file.path().string());

    std::unique_ptr<World> handed = simulation.release_world();
    CHECK(handed != nullptr);
    CHECK(handed->algorithm() == algorithm);
    if (!handed) {
      continue;
    }
    CHECK(handed->units.at(1)->state() == AbstractUnit::State::Moving);

    AnchorSimulation playback(std::move(handed));
    std::size_t guard = 0;
    while (!playback.complete() && guard < kMaxPolls) {
      playback.step();
      ++guard;
    }
    CHECK(guard < kMaxPolls);
    const AbstractUnit& unit = *playback.world().units.at(1);
    CHECK(unit.state() == AbstractUnit::State::Finished);
    CHECK(unit.position() == std::make_pair(0, 3));
  }
}

void test_failed_handoff_for_each_algorithm() {
  constexpr GridAlgorithm kAlgorithms[] = {
      GridAlgorithm::AStar, GridAlgorithm::Dijkstra, GridAlgorithm::Bfs,
      GridAlgorithm::Dfs};
  std::vector<std::pair<int, int>> walls;
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      if (dx != 0 || dy != 0) {
        walls.emplace_back(5 + dx, 5 + dy);
      }
    }
  }

  for (const GridAlgorithm algorithm : kAlgorithms) {
    TempFile file(std::string("blocked-") + grid_algorithm_name(algorithm));
    auto world = make_world({{0, 0}}, {{5, 5}}, walls, file.path(), algorithm);
    CHECK(world != nullptr);
    if (!world) {
      continue;
    }
    SearchSimulation simulation(std::move(world), file.path().string());

    std::unique_ptr<World> handed = simulation.release_world();
    CHECK(handed != nullptr);
    if (!handed) {
      continue;
    }
    CHECK(handed->units.at(1)->state() == AbstractUnit::State::Failed);
    const std::pair<int, int> start = handed->units.at(1)->position();
    AnchorSimulation playback(std::move(handed));
    CHECK(playback.complete());
    const AbstractUnit& unit = *playback.world().units.at(1);
    CHECK(unit.state() == AbstractUnit::State::Failed);
    CHECK(unit.position() == start);
  }
}

}  // namespace

int main() {
  test_fresh_view();
  test_one_expansion_per_tick();
  test_no_path_fails();
  test_selective_handoff();
  test_handoff_at_start();
  test_handoff_without_path();
  test_reset();
  test_views_for_each_algorithm();
  test_handoff_for_each_algorithm();
  test_failed_handoff_for_each_algorithm();

  if (failures != 0) {
    std::cerr << failures << " check(s) failed\n";
    return 1;
  }
  std::cout << "all search simulation tests passed\n";
  return 0;
}
