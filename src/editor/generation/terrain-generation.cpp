#include "editor/generation/terrain-generation.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <random>
#include <vector>

#include "core/terrain.hpp"
#include "editor/terrain-draft.hpp"

namespace {

constexpr int kPatternSide = 2;
constexpr int kPatternCells = kPatternSide * kPatternSide;
constexpr int kAttemptCount = 64;
constexpr double kEntropyTieBreak = 1e-6;

struct Pattern {
  std::uint8_t cells = 0;
  double weight = 1.0;
};

struct Offset {
  int dx;
  int dy;
};

constexpr Offset kOffsets[] = {
    {-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1},
};
constexpr int kOffsetCount = sizeof(kOffsets) / sizeof(kOffsets[0]);

bool is_wall(std::uint8_t pattern, int x, int y) {
  return ((pattern >> (y * kPatternSide + x)) & 1u) != 0;
}

bool patterns_agree(const Pattern& current, const Pattern& neighbor, int dx,
                    int dy) {
  const int x_min = dx < 0 ? 0 : dx;
  const int x_max = dx < 0 ? dx + kPatternSide : kPatternSide;
  const int y_min = dy < 0 ? 0 : dy;
  const int y_max = dy < 0 ? dy + kPatternSide : kPatternSide;

  for (int y = y_min; y < y_max; ++y) {
    for (int x = x_min; x < x_max; ++x) {
      if (is_wall(current.cells, x, y) !=
          is_wall(neighbor.cells, x - dx, y - dy)) {
        return false;
      }
    }
  }
  return true;
}

bool is_pattern_allowed(int mask, int walls) {
  return !(walls == 2 && (mask == 0b0110 || mask == 0b1001));
}

std::vector<Pattern> make_patterns(const WfcSettings& settings) {
  std::vector<Pattern> patterns;
  patterns.reserve(14);

  for (int mask = 0; mask < (1 << kPatternCells); ++mask) {
    const int walls = std::popcount(static_cast<unsigned>(mask));
    if (!is_pattern_allowed(mask, walls)) {
      continue;
    }

    const double weight =
        settings.wall_weights[static_cast<std::size_t>(walls)];
    if (weight <= 0.0) {
      continue;
    }
    patterns.push_back(Pattern{static_cast<std::uint8_t>(mask), weight});
  }
  return patterns;
}

// compatible[neighbor_pattern][offset] holds every current pattern that can
// overlap that neighbour at the given offset.
std::vector<std::array<std::uint32_t, kOffsetCount>> make_compatibility(
    const std::vector<Pattern>& patterns) {
  std::vector<std::array<std::uint32_t, kOffsetCount>> compatible(
      patterns.size());
  for (std::size_t neighbor = 0; neighbor < patterns.size(); ++neighbor) {
    for (int offset = 0; offset < kOffsetCount; ++offset) {
      std::uint32_t mask = 0;
      for (std::size_t current = 0; current < patterns.size(); ++current) {
        if (patterns_agree(patterns[current], patterns[neighbor],
                           kOffsets[offset].dx, kOffsets[offset].dy)) {
          mask |= 1u << current;
        }
      }
      compatible[neighbor][offset] = mask;
    }
  }
  return compatible;
}

int wrap(int value, int limit) {
  const int wrapped = value % limit;
  return wrapped < 0 ? wrapped + limit : wrapped;
}

bool propagate(
    const std::vector<Pattern>& patterns,
    const std::vector<std::array<std::uint32_t, kOffsetCount>>& compatible,
    int width, int height, std::vector<std::uint32_t>& wave,
    std::vector<std::uint8_t>& pending, std::vector<std::size_t>& queue,
    std::size_t& head) {
  while (head < queue.size()) {
    const std::size_t cell = queue[head++];
    pending[cell] = 0;

    const int x = static_cast<int>(cell % static_cast<std::size_t>(width));
    const int y = static_cast<int>(cell / static_cast<std::size_t>(width));
    const std::uint32_t current = wave[cell];

    for (int offset = 0; offset < kOffsetCount; ++offset) {
      const int neighbor_x = wrap(x + kOffsets[offset].dx, width);
      const int neighbor_y = wrap(y + kOffsets[offset].dy, height);
      const std::size_t neighbor =
          static_cast<std::size_t>(neighbor_y) * width + neighbor_x;

      std::uint32_t kept = wave[neighbor];
      for (std::size_t pattern = 0; pattern < patterns.size(); ++pattern) {
        const std::uint32_t bit = 1u << pattern;
        if ((kept & bit) != 0 && (compatible[pattern][offset] & current) == 0) {
          kept &= ~bit;
        }
      }

      if (kept == 0) {
        return false;
      }
      if (kept != wave[neighbor]) {
        wave[neighbor] = kept;
        if (pending[neighbor] == 0) {
          pending[neighbor] = 1;
          queue.push_back(neighbor);
        }
      }
    }
  }
  return true;
}

bool find_lowest_entropy(const std::vector<Pattern>& patterns,
                         const std::vector<std::uint32_t>& wave,
                         std::mt19937& random,
                         std::uniform_real_distribution<double>& noise,
                         std::size_t& chosen) {
  double minimum = std::numeric_limits<double>::infinity();
  chosen = std::numeric_limits<std::size_t>::max();

  for (std::size_t cell = 0; cell < wave.size(); ++cell) {
    const std::uint32_t options = wave[cell];
    const int count = std::popcount(options);
    if (count <= 1) {
      continue;
    }

    double total_weight = 0.0;
    for (std::size_t pattern = 0; pattern < patterns.size(); ++pattern) {
      if ((options & (1u << pattern)) != 0) {
        total_weight += patterns[pattern].weight;
      }
    }

    double entropy = 0.0;
    for (std::size_t pattern = 0; pattern < patterns.size(); ++pattern) {
      if ((options & (1u << pattern)) != 0) {
        const double probability = patterns[pattern].weight / total_weight;
        entropy -= probability * std::log2(probability);
      }
    }
    entropy += kEntropyTieBreak * noise(random);
    if (entropy < minimum) {
      minimum = entropy;
      chosen = cell;
    }
  }
  return chosen != std::numeric_limits<std::size_t>::max();
}

void collapse_cell(const std::vector<Pattern>& patterns,
                   std::vector<std::uint32_t>& wave, std::size_t cell,
                   std::mt19937& random) {
  std::vector<double> distribution(patterns.size(), 0.0);
  for (std::size_t pattern = 0; pattern < patterns.size(); ++pattern) {
    if ((wave[cell] & (1u << pattern)) != 0) {
      distribution[pattern] = patterns[pattern].weight;
    }
  }
  std::discrete_distribution<std::size_t> pick(distribution.begin(),
                                               distribution.end());
  wave[cell] = 1u << pick(random);
}

std::size_t seed_wall(const std::vector<Pattern>& patterns,
                      std::vector<std::uint32_t>& wave, int width, int height,
                      std::mt19937& random) {
  std::vector<double> distribution(patterns.size(), 0.0);
  for (std::size_t pattern = 0; pattern < patterns.size(); ++pattern) {
    const int walls =
        std::popcount(static_cast<unsigned>(patterns[pattern].cells));
    if (walls == 2 || walls == 3) {
      distribution[pattern] = patterns[pattern].weight;
    }
  }

  std::discrete_distribution<std::size_t> pick(distribution.begin(),
                                               distribution.end());
  const std::size_t pattern = pick(random);
  std::uniform_int_distribution<int> x_distribution(0, width - 1);
  std::uniform_int_distribution<int> y_distribution(0, height - 1);
  const std::size_t cell =
      static_cast<std::size_t>(y_distribution(random)) * width +
      static_cast<std::size_t>(x_distribution(random));
  wave[cell] = 1u << pattern;
  return cell;
}

bool run_wfc(
    const std::vector<Pattern>& patterns,
    const std::vector<std::array<std::uint32_t, kOffsetCount>>& compatible,
    int width, int height, std::mt19937& random, std::vector<float>& cells) {
  const std::size_t cell_count =
      static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
  const std::uint32_t all_patterns =
      (1u << static_cast<unsigned>(patterns.size())) - 1u;

  std::vector<std::uint32_t> wave(cell_count, all_patterns);
  std::vector<std::uint8_t> pending(cell_count, 0);
  std::vector<std::size_t> queue;
  queue.reserve(cell_count);
  std::size_t head = 0;

  auto enqueue = [&](std::size_t cell) {
    if (pending[cell] == 0) {
      pending[cell] = 1;
      queue.push_back(cell);
    }
  };

  const std::size_t seeded = seed_wall(patterns, wave, width, height, random);
  enqueue(seeded);
  if (!propagate(patterns, compatible, width, height, wave, pending, queue,
                 head)) {
    return false;
  }

  std::uniform_real_distribution<double> noise(0.0, 1.0);
  while (true) {
    std::size_t cell = 0;
    if (!find_lowest_entropy(patterns, wave, random, noise, cell)) {
      break;
    }
    collapse_cell(patterns, wave, cell, random);
    enqueue(cell);
    if (!propagate(patterns, compatible, width, height, wave, pending, queue,
                   head)) {
      return false;
    }
  }

  cells.assign(cell_count, TerrainGrid::kGround);
  for (std::size_t cell = 0; cell < cell_count; ++cell) {
    const std::uint32_t options = wave[cell];
    if (options == 0 || std::popcount(options) != 1) {
      return false;
    }
    const std::size_t pattern = std::countr_zero(options);
    if (pattern >= patterns.size()) {
      return false;
    }
    cells[cell] = is_wall(patterns[pattern].cells, 0, 0)
                      ? TerrainGrid::kElevated
                      : TerrainGrid::kGround;
  }
  return true;
}

bool repair_connectivity(std::vector<float>& cells, int width, int height) {
  const std::size_t cell_count =
      static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
  std::vector<std::uint8_t> ground(cell_count, 0);
  std::size_t ground_count = 0;
  for (std::size_t cell = 0; cell < cell_count; ++cell) {
    if (cells[cell] != TerrainGrid::kElevated) {
      ground[cell] = 1;
      ++ground_count;
    }
  }
  if (ground_count == 0) {
    return false;
  }

  std::vector<std::vector<std::size_t>> components;
  std::vector<std::uint8_t> seen(cell_count, 0);
  std::vector<std::size_t> queue;
  queue.reserve(cell_count);

  for (std::size_t start = 0; start < cell_count; ++start) {
    if (ground[start] == 0 || seen[start] != 0) {
      continue;
    }

    std::vector<std::size_t> component;
    queue.clear();
    std::size_t head = 0;
    queue.push_back(start);
    seen[start] = 1;

    while (head < queue.size()) {
      const std::size_t cell = queue[head++];
      component.push_back(cell);
      const int x = static_cast<int>(cell % static_cast<std::size_t>(width));
      const int y = static_cast<int>(cell / static_cast<std::size_t>(width));

      for (int offset = 0; offset < kOffsetCount; ++offset) {
        if (std::abs(kOffsets[offset].dx) + std::abs(kOffsets[offset].dy) !=
            1) {
          continue;
        }
        const int neighbor_x = x + kOffsets[offset].dx;
        const int neighbor_y = y + kOffsets[offset].dy;
        if (neighbor_x < 0 || neighbor_y < 0 || neighbor_x >= width ||
            neighbor_y >= height) {
          continue;
        }
        const std::size_t neighbor =
            static_cast<std::size_t>(neighbor_y) * width + neighbor_x;
        if (ground[neighbor] != 0 && seen[neighbor] == 0) {
          seen[neighbor] = 1;
          queue.push_back(neighbor);
        }
      }
    }
    components.push_back(std::move(component));
  }

  std::size_t main_index = 0;
  for (std::size_t index = 1; index < components.size(); ++index) {
    if (components[index].size() > components[main_index].size()) {
      main_index = index;
    }
  }

  std::vector<std::uint8_t> in_main(cell_count, 0);
  for (const std::size_t cell : components[main_index]) {
    in_main[cell] = 1;
  }

  const std::size_t no_parent = std::numeric_limits<std::size_t>::max();
  for (std::size_t index = 0; index < components.size(); ++index) {
    if (index == main_index) {
      continue;
    }

    bool connected = false;
    for (const std::size_t cell : components[index]) {
      if (in_main[cell] != 0) {
        connected = true;
        break;
      }
    }
    if (connected) {
      for (const std::size_t cell : components[index]) {
        in_main[cell] = 1;
      }
      continue;
    }

    std::vector<std::size_t> parent(cell_count, no_parent);
    std::vector<std::uint8_t> visited(cell_count, 0);
    queue.clear();
    std::size_t head = 0;
    for (const std::size_t cell : components[index]) {
      parent[cell] = cell;
      visited[cell] = 1;
      queue.push_back(cell);
    }

    std::size_t found = no_parent;
    while (head < queue.size() && found == no_parent) {
      const std::size_t cell = queue[head++];
      if (in_main[cell] != 0) {
        found = cell;
        break;
      }

      const int x = static_cast<int>(cell % static_cast<std::size_t>(width));
      const int y = static_cast<int>(cell / static_cast<std::size_t>(width));
      for (int offset = 0; offset < kOffsetCount; ++offset) {
        if (std::abs(kOffsets[offset].dx) + std::abs(kOffsets[offset].dy) !=
            1) {
          continue;
        }
        const int neighbor_x = x + kOffsets[offset].dx;
        const int neighbor_y = y + kOffsets[offset].dy;
        if (neighbor_x < 0 || neighbor_y < 0 || neighbor_x >= width ||
            neighbor_y >= height) {
          continue;
        }
        const std::size_t neighbor =
            static_cast<std::size_t>(neighbor_y) * width + neighbor_x;
        if (visited[neighbor] == 0) {
          visited[neighbor] = 1;
          parent[neighbor] = cell;
          queue.push_back(neighbor);
        }
      }
    }

    if (found != no_parent) {
      std::size_t cell = found;
      while (true) {
        ground[cell] = 1;
        in_main[cell] = 1;
        if (parent[cell] == cell) {
          break;
        }
        cell = parent[cell];
      }
    }
    for (const std::size_t cell : components[index]) {
      in_main[cell] = 1;
    }
  }

  for (std::size_t cell = 0; cell < cell_count; ++cell) {
    cells[cell] =
        ground[cell] != 0 ? TerrainGrid::kGround : TerrainGrid::kElevated;
  }
  return true;
}

void paint_cells(TerrainDraft& draft, const std::vector<float>& cells) {
  for (int y = 0; y < draft.height(); ++y) {
    for (int x = 0; x < draft.width(); ++x) {
      draft.paint(x, y, cells[static_cast<std::size_t>(y) * draft.width() + x]);
    }
  }
}

void paint_fallback(TerrainDraft& draft) {
  for (int y = 0; y < draft.height(); ++y) {
    for (int x = 0; x < draft.width(); ++x) {
      draft.paint(x, y, TerrainGrid::kGround);
    }
  }
  if (draft.width() <= 2 || draft.height() <= 2) {
    return;
  }
  for (int x = 0; x < draft.width(); ++x) {
    draft.paint(x, 0, TerrainGrid::kElevated);
    draft.paint(x, draft.height() - 1, TerrainGrid::kElevated);
  }
  for (int y = 1; y < draft.height() - 1; ++y) {
    draft.paint(0, y, TerrainGrid::kElevated);
    draft.paint(draft.width() - 1, y, TerrainGrid::kElevated);
  }
}

}  // namespace

std::vector<std::uint8_t> wfc_pattern_masks(int wall_count) {
  std::vector<std::uint8_t> masks;
  if (wall_count < 0 || wall_count > kPatternCells) {
    return masks;
  }

  for (int mask = 0; mask < (1 << kPatternCells); ++mask) {
    const int walls = std::popcount(static_cast<unsigned>(mask));
    if (walls == wall_count && is_pattern_allowed(mask, walls)) {
      masks.push_back(static_cast<std::uint8_t>(mask));
    }
  }
  return masks;
}

void generate_wfc(TerrainDraft& draft, std::uint32_t seed,
                  const WfcSettings& settings) {
  const int width = draft.width();
  const int height = draft.height();
  if (width <= 0 || height <= 0) {
    return;
  }

  const std::vector<Pattern> patterns = make_patterns(settings);
  if (patterns.empty()) {
    paint_fallback(draft);
    return;
  }
  const auto compatible = make_compatibility(patterns);

  for (int attempt = 0; attempt < kAttemptCount; ++attempt) {
    std::mt19937 random(seed +
                        static_cast<std::uint32_t>(attempt) * 0x9e3779b9u);
    std::vector<float> cells;
    if (!run_wfc(patterns, compatible, width, height, random, cells)) {
      continue;
    }
    if (!repair_connectivity(cells, width, height)) {
      continue;
    }

    int walls = 0;
    int ground = 0;
    for (const float cell : cells) {
      if (cell == TerrainGrid::kElevated) {
        ++walls;
      } else if (cell == TerrainGrid::kGround) {
        ++ground;
      }
    }
    if (walls == 0 || ground == 0) {
      continue;
    }

    paint_cells(draft, cells);
    return;
  }

  paint_fallback(draft);
}
