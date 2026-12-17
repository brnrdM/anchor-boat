#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "core/terrain.hpp"
#include "core/world.hpp"
#include "editor/generation/terrain-generation.hpp"
#include "editor/terrain-draft.hpp"

namespace {

constexpr float kGround = TerrainGrid::kGround;
constexpr float kElevated = TerrainGrid::kElevated;
constexpr float kStart = TerrainGrid::kStart;
constexpr float kTarget = TerrainGrid::kTarget;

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
        "anchor-boat-draft-" + std::to_string(++serial) + '-' + tag + ".json";
    return std::filesystem::temp_directory_path() / name;
  }

  std::filesystem::path path_;
};

std::filesystem::path fixture_path(const char* name) {
  return std::filesystem::path(ANCHOR_BOAT_TEST_DIR) / name;
}

int count_tiles(const TerrainDraft& draft, float value) {
  int count = 0;
  for (int y = 0; y < draft.height(); ++y) {
    for (int x = 0; x < draft.width(); ++x) {
      if (draft.at(x, y) == value) {
        ++count;
      }
    }
  }
  return count;
}

bool all_ground_connected(const TerrainDraft& draft) {
  const int total = count_tiles(draft, kGround);
  if (total == 0) {
    return false;
  }

  std::vector<std::vector<bool>> visited(
      static_cast<std::size_t>(draft.height()),
      std::vector<bool>(static_cast<std::size_t>(draft.width()), false));
  std::pair<int, int> start{-1, -1};
  for (int y = 0; y < draft.height() && start.first < 0; ++y) {
    for (int x = 0; x < draft.width(); ++x) {
      if (draft.at(x, y) == kGround) {
        start = {x, y};
        break;
      }
    }
  }
  if (start.first < 0) {
    return false;
  }

  std::vector<std::pair<int, int>> stack{start};
  visited[static_cast<std::size_t>(start.second)]
         [static_cast<std::size_t>(start.first)] = true;
  int reached = 0;
  while (!stack.empty()) {
    const auto [x, y] = stack.back();
    stack.pop_back();
    ++reached;
    static constexpr int kDx[] = {1, -1, 0, 0};
    static constexpr int kDy[] = {0, 0, 1, -1};
    for (int direction = 0; direction < 4; ++direction) {
      const int next_x = x + kDx[direction];
      const int next_y = y + kDy[direction];
      if (next_x < 0 || next_y < 0 || next_x >= draft.width() ||
          next_y >= draft.height()) {
        continue;
      }
      const auto row = static_cast<std::size_t>(next_y);
      const auto column = static_cast<std::size_t>(next_x);
      if (draft.at(next_x, next_y) != kGround || visited[row][column]) {
        continue;
      }
      visited[row][column] = true;
      stack.emplace_back(next_x, next_y);
    }
  }
  return reached == total;
}

bool contains(const std::vector<std::pair<int, int>>& positions, int x, int y) {
  for (const auto& [pos_x, pos_y] : positions) {
    if (pos_x == x && pos_y == y) {
      return true;
    }
  }
  return false;
}

void test_round_trip_preserves_cells_and_validates() {
  std::string error;
  const std::optional<TerrainDraft> loaded = TerrainDraft::load(
      fixture_path("multi_units_distinct.json").string(), error);
  CHECK(loaded.has_value());
  if (!loaded) {
    std::cerr << "load error: " << error << '\n';
    return;
  }
  const TerrainDraft& draft = *loaded;
  CHECK_EQ(draft.width(), 32);
  CHECK_EQ(draft.height(), 32);
  CHECK_EQ(draft.name(), std::string("multi_units_distinct"));
  CHECK(!draft.validation_error().has_value());
  CHECK_EQ(count_tiles(draft, kStart), 3);
  CHECK_EQ(count_tiles(draft, kTarget), 3);

  std::vector<std::pair<int, int>> ground;
  for (int y = 0; y < draft.height() && ground.size() < 3; ++y) {
    for (int x = 0; x < draft.width() && ground.size() < 3; ++x) {
      if (draft.at(x, y) == kGround) {
        ground.emplace_back(x, y);
      }
    }
  }
  CHECK_EQ(ground.size(), std::size_t{3});
  if (ground.size() != 3) {
    return;
  }

  TerrainDraft edited = draft;
  const auto& [wall_x, wall_y] = ground[0];
  const auto& [start_x, start_y] = ground[1];
  const auto& [target_x, target_y] = ground[2];
  edited.paint(wall_x, wall_y, kElevated);
  edited.paint(start_x, start_y, kStart);
  edited.paint(target_x, target_y, kTarget);

  TempFile output("round-trip");
  CHECK(edited.save(output.path().string(), error));
  if (!error.empty()) {
    std::cerr << "save error: " << error << '\n';
  }

  const std::optional<TerrainDraft> reloaded =
      TerrainDraft::load(output.path().string(), error);
  CHECK(reloaded.has_value());
  if (!reloaded) {
    std::cerr << "reload error: " << error << '\n';
    return;
  }
  CHECK_EQ(reloaded->width(), edited.width());
  CHECK_EQ(reloaded->height(), edited.height());
  CHECK_EQ(reloaded->name(), edited.name());
  for (int y = 0; y < edited.height(); ++y) {
    for (int x = 0; x < edited.width(); ++x) {
      CHECK_EQ(reloaded->at(x, y), edited.at(x, y));
    }
  }

  std::stringstream stream;
  const std::unique_ptr<TerrainGrid> terrain(
      TerrainGridFactory::createTerrain(output.path().string(), stream));
  CHECK(terrain != nullptr);
  if (!terrain) {
    std::cerr << "terrain error: " << stream.str() << '\n';
    return;
  }
  CHECK_EQ(terrain->starts().size(), std::size_t{4});
  CHECK_EQ(terrain->targets().size(), std::size_t{4});
  CHECK(contains(terrain->starts(), start_x, start_y));
  CHECK(contains(terrain->targets(), target_x, target_y));
  CHECK(!terrain->is_walkable(wall_x, wall_y));
}

void test_generation_replaces_markers_and_connects_ground() {
  TerrainDraft draft = TerrainDraft::make_new(32, "generated");
  draft.paint(0, 0, kStart);
  draft.paint(31, 31, kTarget);

  generate_wfc(draft, 12345);

  const int walls = count_tiles(draft, kElevated);
  const int ground = count_tiles(draft, kGround);
  CHECK_EQ(count_tiles(draft, kStart), 0);
  CHECK_EQ(count_tiles(draft, kTarget), 0);
  CHECK(walls > 0);
  CHECK(ground > 0);
  CHECK_EQ(walls + ground, 32 * 32);
  CHECK(all_ground_connected(draft));

  TerrainDraft same = TerrainDraft::make_new(32, "generated");
  generate_wfc(same, 12345);
  for (int y = 0; y < draft.height(); ++y) {
    for (int x = 0; x < draft.width(); ++x) {
      CHECK_EQ(same.at(x, y), draft.at(x, y));
    }
  }
}

void test_validation_reports_loader_rules() {
  TerrainDraft draft = TerrainDraft::make_new(32, "validate");
  CHECK_EQ(draft.validation_error().value_or(""),
           std::string("map must contain at least one start tile"));

  draft.paint(0, 0, kStart);
  CHECK_EQ(draft.validation_error().value_or(""),
           std::string("map must contain at least one target tile"));

  draft.paint(1, 0, kTarget);
  CHECK(!draft.validation_error().has_value());

  draft.paint(2, 0, kStart);
  CHECK(!draft.validation_error().has_value());  // One common target.

  draft.paint(3, 0, kTarget);
  CHECK(!draft.validation_error().has_value());  // One target per start.

  draft.paint(4, 0, kTarget);
  CHECK_EQ(draft.validation_error().value_or(""),
           std::string("map needs one common target or one target per start"));

  TerrainDraft small = TerrainDraft::make_new(16, "small");
  small.paint(0, 0, kStart);
  small.paint(1, 0, kTarget);
  CHECK_EQ(small.validation_error().value_or(""),
           std::string("map is smaller than 32x32"));
}

}  // namespace

int main() {
  test_round_trip_preserves_cells_and_validates();
  test_validation_reports_loader_rules();
  test_generation_replaces_markers_and_connects_ground();

  if (failures != 0) {
    std::cerr << failures << " check(s) failed\n";
    return 1;
  }
  std::cout << "all terrain draft tests passed\n";
  return 0;
}
