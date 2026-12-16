#include <getopt.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#ifdef ANCHOR_WEB_MAP
#include <emscripten.h>
#endif

#include "core/world.hpp"
#include "frontend/anchor-playback.hpp"
#include "frontend/anchor-simulation.hpp"
#include "frontend/search-simulation.hpp"

namespace {

constexpr int kWindowWidth = 1280;
constexpr int kWindowHeight = 960;
constexpr int kBarHeight = 48;
constexpr int kPanelWidth = 340;
constexpr int kPanelPadding = 12;
constexpr int kTableFontSize = 13;
constexpr int kRowHeight = 20;
// Right edges of the bottom-left buttons, so status text does not overlap them.
constexpr int kControlsRight = 469;
constexpr int kSimControlsRight = 720;
constexpr int kUiFontSize = 19;
constexpr int kFontBakeSize = 32;

struct GridAlgorithmPresentation {
  const char* name;
  bool show_cost;
  bool show_estimate;
  bool show_priority;
  bool show_next_priority;
  const char* cost_label;
  const char* next_label;
};

constexpr GridAlgorithmPresentation grid_algorithm_presentation(
    GridAlgorithm algorithm) {
  switch (algorithm) {
    case GridAlgorithm::AStar:
      return {"A*", true, true, true, true, "g", "next f"};
    case GridAlgorithm::Dijkstra:
      return {"Dijkstra", true, false, false, true, "g", "next g"};
    case GridAlgorithm::Bfs:
      return {"BFS", false, false, false, false, "depth", "front"};
    case GridAlgorithm::Dfs:
      return {"DFS", false, false, false, false, "depth", "top"};
  }
  return {"unknown", false, false, false, false, "cost", ""};
}

#ifdef ANCHOR_FONT_PATH
constexpr const char* kFontPath = ANCHOR_FONT_PATH;
#else
constexpr const char* kFontPath = "assets/NotoSans-Regular.ttf";
#endif

Font load_ui_font() {
  Font font = LoadFontEx(kFontPath, kFontBakeSize, nullptr, 0);
  if (font.texture.id == 0 || font.glyphCount == 0) {
    return GetFontDefault();
  }
  SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
  return font;
}

constexpr Color kBackground{14, 16, 20, 255};
constexpr Color kPanelBackground{18, 20, 25, 255};
constexpr Color kPanelBorder{40, 44, 52, 255};
constexpr Color kGroundColor{28, 31, 38, 255};
constexpr Color kElevatedColor{78, 82, 94, 255};
constexpr Color kGridColor{18, 20, 24, 255};
constexpr Color kStartColor{80, 210, 110, 255};
constexpr Color kTargetColor{230, 80, 70, 255};
constexpr Color kFailedColor{130, 130, 130, 255};
constexpr Color kButtonFill{44, 48, 56, 255};
constexpr Color kButtonHover{70, 74, 84, 255};
constexpr Color kButtonBorder{90, 94, 104, 255};
constexpr Color kUnitColors[] = {
    {230, 90, 70, 255},  {70, 150, 230, 255},  {90, 200, 110, 255},
    {230, 190, 70, 255}, {170, 110, 230, 255}, {70, 210, 200, 255},
};
constexpr int kUnitColorCount =
    static_cast<int>(sizeof(kUnitColors) / sizeof(kUnitColors[0]));

struct Options {
  std::string input_file;
};

enum class Mode { Simulate, Playback };

void print_usage(const char* program) {
  std::cout << "Usage: " << program << " --json <file>\n\n"
            << "  -j, --json <file>  Input JSON map file\n"
            << "  -h, --help         Show this help\n";
}

Options parse_args(int argc, char* argv[]) {
  static const option long_options[] = {
      {"json", required_argument, nullptr, 'j'},
      {"help", no_argument, nullptr, 'h'},
      {nullptr, 0, nullptr, 0},
  };

  std::string input_file;

  int opt;
  while ((opt = getopt_long(argc, argv, "j:h", long_options, nullptr)) != -1) {
    switch (opt) {
      case 'j':
        input_file = optarg;
        break;
      case 'h':
        print_usage(argv[0]);
        std::exit(EXIT_SUCCESS);
      default:
        print_usage(argv[0]);
        std::exit(EXIT_FAILURE);
    }
  }

  return {input_file};
}

void print_loaded(const World& world) {
  const TerrainGrid* terrain = world.terrain();
  const auto& starts = terrain->starts();
  const auto& targets = terrain->targets();
  std::cout << "loaded " << terrain->name << " (" << terrain->tile_width << "x"
            << terrain->tile_height << ") starts=" << starts.size()
            << " targets=" << targets.size() << " units=" << world.units.size();
  if (targets.size() == 1) {
    std::cout << " target=(" << targets.front().first << ','
              << targets.front().second << ')';
  }
  std::cout << '\n';
}

std::string window_title(const World& world) {
  const TerrainGrid* terrain = world.terrain();
  return terrain->name.empty() ? "anchor" : "anchor - " + terrain->name;
}

struct View {
  int tile;
  int left;
  int top;
};

View compute_view(const TerrainGrid& terrain, int right_inset) {
  const int usable_width = GetScreenWidth() - right_inset;
  const int usable_height = GetScreenHeight() - kBarHeight;
  const int tile = std::max(1, std::min(usable_width / terrain.tile_width,
                                        usable_height / terrain.tile_height));
  return {tile, (usable_width - tile * terrain.tile_width) / 2,
          (usable_height - tile * terrain.tile_height) / 2};
}

Rectangle tile_rect(const View& view, int x, int y) {
  return {static_cast<float>(view.left + x * view.tile),
          static_cast<float>(view.top + y * view.tile),
          static_cast<float>(view.tile), static_cast<float>(view.tile)};
}

Vector2 tile_center(const View& view, int x, int y) {
  return {view.left + (x + 0.5f) * view.tile,
          view.top + (y + 0.5f) * view.tile};
}

Color tile_color(float value) {
  return value == TerrainGrid::kElevated ? kElevatedColor : kGroundColor;
}

Color unit_color(int id, AbstractUnit::State state) {
  if (state == AbstractUnit::State::Failed) {
    return kFailedColor;
  }
  return kUnitColors[(id - 1) % kUnitColorCount];
}

void draw_terrain(const TerrainGrid& terrain, const View& view) {
  for (int y = 0; y < terrain.tile_height; ++y) {
    for (int x = 0; x < terrain.tile_width; ++x) {
      DrawRectangleRec(tile_rect(view, x, y), tile_color(terrain.data[y][x]));
      DrawRectangleLinesEx(tile_rect(view, x, y), 1.0f, kGridColor);
    }
  }

  const float inset = std::max(1.0f, view.tile * 0.2f);
  for (const auto& [x, y] : terrain.starts()) {
    Rectangle start = tile_rect(view, x, y);
    start.x += inset;
    start.y += inset;
    start.width -= 2 * inset;
    start.height -= 2 * inset;
    DrawRectangleLinesEx(start, std::max(1.0f, view.tile * 0.1f), kStartColor);
  }
  for (const auto& [x, y] : terrain.targets()) {
    const Vector2 center = tile_center(view, x, y);
    DrawCircleV(center, view.tile * 0.36f, Fade(kTargetColor, 0.3f));
    DrawCircleLinesV(center, view.tile * 0.36f, kTargetColor);
  }
}

void draw_units(const World& world, const View& view) {
  const float line_width = std::max(1.0f, view.tile * 0.06f);
  for (const auto& [id, unit] : world.units) {
    const Color color = unit_color(id, unit->state());
    const auto& path = unit->history();
    for (std::size_t i = 1; i < path.size(); ++i) {
      DrawLineEx(tile_center(view, path[i - 1].first, path[i - 1].second),
                 tile_center(view, path[i].first, path[i].second), line_width,
                 Fade(color, 0.35f));
    }
  }

  for (const auto& [id, unit] : world.units) {
    const Color color = unit_color(id, unit->state());
    const Vector2 position =
        tile_center(view, unit->position().first, unit->position().second);
    const float radius = view.tile * 0.3f;
    DrawCircleV(position, radius, color);
    DrawCircleLinesV(position, radius, kBackground);
    if (unit->state() == AbstractUnit::State::Finished) {
      DrawCircleLinesV(position, radius + 2.0f, RAYWHITE);
    }
  }
}

const char* search_state_label(AbstractUnit::State state) {
  switch (state) {
    case AbstractUnit::State::Ready:
      return "ready";
    case AbstractUnit::State::Searching:
      return "searching";
    case AbstractUnit::State::Moving:
    case AbstractUnit::State::Finished:
      return "found";
    case AbstractUnit::State::Failed:
      return "failed";
  }
  return "unknown";
}

void draw_search_overlay(const SearchSnapshot& search, int unit_id,
                         const View& view, std::pair<int, int> hovered) {
  const Color color = unit_color(unit_id, search.state);

  for (const SearchClosedEntry& entry : search.closed) {
    DrawRectangleRec(tile_rect(view, entry.x, entry.y), Fade(color, 0.22f));
  }
  const float parent_width = std::max(1.0f, view.tile * 0.05f);
  for (const SearchClosedEntry& entry : search.closed) {
    if (entry.parent_x < 0 || entry.parent_y < 0) {
      continue;
    }
    DrawLineEx(tile_center(view, entry.x, entry.y),
               tile_center(view, entry.parent_x, entry.parent_y), parent_width,
               Fade(color, 0.5f));
  }

  const float inset = std::max(2.0f, view.tile * 0.1f);
  for (const SearchFrontierEntry& entry : search.open) {
    Rectangle rect = tile_rect(view, entry.x, entry.y);
    rect.x += inset;
    rect.y += inset;
    rect.width -= 2 * inset;
    rect.height -= 2 * inset;
    DrawRectangleLinesEx(rect, 2.0f, Fade(color, 0.95f));
  }

  if (search.expanded.first >= 0) {
    std::map<std::pair<int, int>, std::pair<int, int>> parents;
    for (const SearchClosedEntry& entry : search.closed) {
      if (entry.parent_x >= 0 && entry.parent_y >= 0) {
        parents.emplace(std::pair<int, int>{entry.x, entry.y},
                        std::pair<int, int>{entry.parent_x, entry.parent_y});
      }
    }

    std::vector<std::pair<int, int>> path;
    std::pair<int, int> current = search.expanded;
    std::size_t guard = 0;
    while (current.first >= 0 && guard++ < search.closed.size() + 1) {
      path.push_back(current);
      const auto parent = parents.find(current);
      if (parent == parents.end()) {
        break;
      }
      current = parent->second;
    }
    const float path_width = std::max(2.0f, view.tile * 0.08f);
    for (std::size_t i = 1; i < path.size(); ++i) {
      DrawLineEx(tile_center(view, path[i - 1].first, path[i - 1].second),
                 tile_center(view, path[i].first, path[i].second), path_width,
                 Fade(color, 0.95f));
    }
    const Vector2 center =
        tile_center(view, search.expanded.first, search.expanded.second);
    DrawCircleV(center, view.tile * 0.16f, RAYWHITE);
    DrawCircleLinesV(center, view.tile * 0.24f, color);
  }

  if (hovered.first >= 0 && hovered.second >= 0) {
    DrawRectangleLinesEx(tile_rect(view, hovered.first, hovered.second), 2.0f,
                         RAYWHITE);
  }
}

void draw_status(const AnchorSimulation& simulation, const UiState& ui,
                 const Font& font) {
  const char* label =
      status_label(simulation.complete(), ui.playback == Playback::Paused);

  char status[256];
  std::snprintf(status, sizeof status, "tick %d  units %zu  finished %zu%s%s",
                simulation.ticks(), simulation.world().units.size(),
                simulation.finished(), label[0] ? "  " : "", label);

  const int x = std::max(
      kControlsRight + 10,
      GetScreenWidth() -
          static_cast<int>(MeasureTextEx(font, status, kUiFontSize, 0).x) - 10);
  const int y = GetScreenHeight() - (kBarHeight + kUiFontSize) / 2;
  DrawTextEx(font, status,
             Vector2{static_cast<float>(x), static_cast<float>(y)}, kUiFontSize,
             0, RAYWHITE);
}

struct ControlsLayout {
  Rectangle pause;
  Rectangle step;
  Rectangle speed;
  Rectangle slower;
  Rectangle faster;
  Rectangle quit;
};

ControlsLayout controls_layout() {
  const float y = GetScreenHeight() - kBarHeight + 8;
  const float height = kBarHeight - 16;
  Rectangle pause{10, y, 100, height};
  Rectangle step{pause.x + pause.width + 8, y, 70, height};
  Rectangle speed{step.x + step.width + 8, y, 195, height};
  Rectangle faster{speed.x + speed.width - 8 - 30, speed.y + 3, 30,
                   speed.height - 6};
  Rectangle slower{faster.x - 4 - 30, speed.y + 3, 30, speed.height - 6};
  Rectangle quit{speed.x + speed.width + 8, y, 70, height};
  return {pause, step, speed, slower, faster, quit};
}

struct SimulateLayout {
  Rectangle skip;
  Rectangle pause;
  Rectangle step;
  Rectangle reset;
  Rectangle speed;
  Rectangle slower;
  Rectangle faster;
  Rectangle quit;
};

SimulateLayout simulate_layout() {
  const float y = GetScreenHeight() - kBarHeight + 8;
  const float height = kBarHeight - 16;
  Rectangle skip{10, y, 165, height};
  Rectangle pause{skip.x + skip.width + 8, y, 100, height};
  Rectangle step{pause.x + pause.width + 8, y, 70, height};
  Rectangle reset{step.x + step.width + 8, y, 70, height};
  Rectangle speed{reset.x + reset.width + 8, y, 195, height};
  Rectangle faster{speed.x + speed.width - 8 - 30, speed.y + 3, 30,
                   speed.height - 6};
  Rectangle slower{faster.x - 4 - 30, speed.y + 3, 30, speed.height - 6};
  Rectangle quit{speed.x + speed.width + 8, y, 70, height};
  return {skip, pause, step, reset, speed, slower, faster, quit};
}

bool clicked(Rectangle rect, bool enabled) {
  return enabled && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
         CheckCollisionPointRec(GetMousePosition(), rect);
}

void draw_button(Rectangle rect, const char* label, bool enabled,
                 const Font& font) {
  const bool hovered =
      enabled && CheckCollisionPointRec(GetMousePosition(), rect);
  DrawRectangleRec(rect, enabled ? (hovered ? kButtonHover : kButtonFill)
                                 : Color{30, 32, 38, 255});
  DrawRectangleLinesEx(rect, 1.0f, hovered ? RAYWHITE : kButtonBorder);
  const float width = MeasureTextEx(font, label, kUiFontSize, 0).x;
  DrawTextEx(font, label,
             Vector2{rect.x + (rect.width - width) / 2,
                     rect.y + (rect.height - kUiFontSize) / 2},
             kUiFontSize, 0, enabled ? RAYWHITE : GRAY);
}

void draw_speed_group(Rectangle group, Rectangle slower, Rectangle faster,
                      const UiState& ui, const Font& font) {
  const bool hovered = CheckCollisionPointRec(GetMousePosition(), group);
  DrawRectangleRec(group, Color{26, 28, 34, 255});
  DrawRectangleLinesEx(group, 1.0f, hovered ? RAYWHITE : kButtonBorder);

  const float text_y = group.y + (group.height - kUiFontSize) / 2;
  DrawTextEx(font, "Speed", Vector2{group.x + 8, text_y}, kUiFontSize, 0,
             LIGHTGRAY);

  char rate[16];
  std::snprintf(rate, sizeof rate, "%d/s", ui.ticks_per_second);
  const float label_width = MeasureTextEx(font, "Speed", kUiFontSize, 0).x;
  DrawTextEx(font, rate, Vector2{group.x + 8 + label_width + 8, text_y},
             kUiFontSize, 0, RAYWHITE);

  draw_button(slower, "-", true, font);
  draw_button(faster, "+", true, font);
}

void draw_controls(const AnchorSimulation& simulation, const UiState& ui,
                   const Font& font) {
  const bool complete = simulation.complete();
  const ControlsLayout layout = controls_layout();

  DrawRectangle(0, GetScreenHeight() - kBarHeight, GetScreenWidth(), kBarHeight,
                Color{0, 0, 0, 170});
  draw_button(layout.pause, ui.playback == Playback::Running ? "Pause" : "Run",
              !complete, font);
  draw_button(layout.step, "Step", !complete, font);
  draw_speed_group(layout.speed, layout.slower, layout.faster, ui, font);
  draw_button(layout.quit, "Quit", true, font);
}

Rectangle panel_rect() {
  return {static_cast<float>(GetScreenWidth() - kPanelWidth), 0,
          static_cast<float>(kPanelWidth),
          static_cast<float>(GetScreenHeight() - kBarHeight)};
}

struct PanelLayout {
  float metrics_y;
  float divider1_y;
  float open_header_y;
  float open_top;
  int open_rows;
  float divider2_y;
  float closed_header_y;
  float closed_top;
  int closed_rows;
};

// Chips wrap six per row, so the sections below them move with unit count.
PanelLayout panel_layout(std::size_t unit_count) {
  const int chip_rows = std::max(1, static_cast<int>((unit_count + 5) / 6));
  PanelLayout layout{};
  layout.metrics_y = 42.0f + chip_rows * 32.0f + 8.0f;
  layout.divider1_y = layout.metrics_y + 66.0f;
  layout.open_header_y = layout.divider1_y + 8.0f;
  layout.open_top = layout.open_header_y + 22.0f;
  layout.open_rows = 11;
  layout.divider2_y = layout.open_top + layout.open_rows * kRowHeight + 10.0f;
  layout.closed_header_y = layout.divider2_y + 6.0f;
  layout.closed_top = layout.closed_header_y + 22.0f;
  const float legend_y =
      static_cast<float>(GetScreenHeight() - kBarHeight) - 24.0f;
  layout.closed_rows = std::max(
      1, static_cast<int>((legend_y - 8.0f - layout.closed_top) / kRowHeight));
  return layout;
}

Rectangle open_list_rect(const PanelLayout& layout) {
  const Rectangle panel = panel_rect();
  return {panel.x + kPanelPadding, layout.open_top,
          panel.width - 2 * kPanelPadding,
          layout.open_rows * static_cast<float>(kRowHeight)};
}

Rectangle closed_list_rect(const PanelLayout& layout) {
  const Rectangle panel = panel_rect();
  return {panel.x + kPanelPadding, layout.closed_top,
          panel.width - 2 * kPanelPadding,
          layout.closed_rows * static_cast<float>(kRowHeight)};
}

std::vector<std::pair<int, Rectangle>> unit_chip_rects(const World& world) {
  std::vector<std::pair<int, Rectangle>> chips;
  const Rectangle panel = panel_rect();
  int index = 0;
  for (const auto& [id, unit] : world.units) {
    const float x =
        panel.x + kPanelPadding + static_cast<float>((index % 6) * 40);
    const float y = 42.0f + static_cast<float>((index / 6) * 32);
    chips.emplace_back(id, Rectangle{x, y, 34, 26});
    ++index;
  }
  return chips;
}

int hovered_row(Rectangle list, int scroll, std::size_t count) {
  if (!CheckCollisionPointRec(GetMousePosition(), list)) {
    return -1;
  }
  const int row =
      static_cast<int>((GetMousePosition().y - list.y) / kRowHeight) + scroll;
  return row >= 0 && static_cast<std::size_t>(row) < count ? row : -1;
}

std::pair<int, int> hovered_search_tile(const SearchSnapshot& search,
                                        const PanelLayout& layout,
                                        int open_scroll, int closed_scroll) {
  const int open_row =
      hovered_row(open_list_rect(layout), open_scroll, search.open.size());
  if (open_row >= 0) {
    return {search.open[static_cast<std::size_t>(open_row)].x,
            search.open[static_cast<std::size_t>(open_row)].y};
  }

  const int closed_row = hovered_row(closed_list_rect(layout), closed_scroll,
                                     search.closed.size());
  if (closed_row >= 0) {
    const std::size_t index =
        search.closed.size() - 1 -
        static_cast<std::size_t>(closed_scroll + closed_row);
    return {search.closed[index].x, search.closed[index].y};
  }
  return {-1, -1};
}

void draw_unit_chips(const World& world, int selected, const Font& font) {
  for (const auto& [id, rect] : unit_chip_rects(world)) {
    const auto unit = world.units.find(id);
    if (unit == world.units.end()) {
      continue;
    }
    const Color color = unit_color(id, unit->second->state());
    const bool is_selected = id == selected;
    DrawRectangleRec(rect,
                     is_selected ? Fade(color, 0.9f) : Color{30, 32, 38, 255});
    DrawRectangleLinesEx(rect, 1.0f,
                         is_selected ? RAYWHITE : Fade(color, 0.6f));
    char label[8];
    std::snprintf(label, sizeof label, "%d", id);
    const float width = MeasureTextEx(font, label, kTableFontSize, 0).x;
    DrawTextEx(font, label,
               Vector2{rect.x + (rect.width - width) / 2,
                       rect.y + (rect.height - kTableFontSize) / 2},
               kTableFontSize, 0, RAYWHITE);
  }
}

void draw_sidebar(const SearchSimulation& simulation, int selected,
                  int open_scroll, int closed_scroll, const Font& font) {
  const Rectangle panel = panel_rect();
  DrawRectangleRec(panel, kPanelBackground);
  DrawRectangleLinesEx(panel, 1.0f, kPanelBorder);

  const float left = panel.x + kPanelPadding;
  DrawTextEx(font, "Simulate", Vector2{left, 10.0f}, kUiFontSize, 0, RAYWHITE);
  draw_unit_chips(simulation.world(), selected, font);

  const SearchSnapshot& search = simulation.view(selected);
  const GridAlgorithmPresentation presentation =
      grid_algorithm_presentation(search.algorithm);
  const PanelLayout layout = panel_layout(simulation.world().units.size());
  char line[160];

  std::snprintf(line, sizeof line, "tick %d  %s", simulation.ticks(),
                search_state_label(search.state));
  DrawTextEx(font, line, Vector2{left, layout.metrics_y}, kTableFontSize, 0,
             LIGHTGRAY);

  std::snprintf(line, sizeof line, "open %zu  visited %zu", search.open.size(),
                search.closed.size());
  DrawTextEx(font, line, Vector2{left, layout.metrics_y + 20.0f},
             kTableFontSize, 0, LIGHTGRAY);

  const bool has_path = search.state == AbstractUnit::State::Moving ||
                        search.state == AbstractUnit::State::Finished;
  if (has_path) {
    std::snprintf(line, sizeof line, "path %zu",
                  simulation.world().units.at(selected)->history().size());
  } else {
    std::snprintf(line, sizeof line, "path -");
  }
  DrawTextEx(font, line, Vector2{left, layout.metrics_y + 40.0f},
             kTableFontSize, 0, LIGHTGRAY);

  DrawLineEx(Vector2{left, layout.divider1_y},
             Vector2{panel.x + panel.width - kPanelPadding, layout.divider1_y},
             1.0f, kPanelBorder);

  std::snprintf(line, sizeof line, "Open (%zu)", search.open.size());
  DrawTextEx(font, line, Vector2{left, layout.open_header_y},
             kTableFontSize + 2, 0, RAYWHITE);
  if (!search.open.empty() && presentation.show_next_priority) {
    std::snprintf(line, sizeof line, "%s %d", presentation.next_label,
                  search.open.front().priority);
    const float width = MeasureTextEx(font, line, kTableFontSize, 0).x;
    DrawTextEx(font, line,
               Vector2{panel.x + panel.width - kPanelPadding - width,
                       layout.open_header_y + 2.0f},
               kTableFontSize, 0, LIGHTGRAY);
  }

  const Rectangle open_list = open_list_rect(layout);
  BeginScissorMode(static_cast<int>(open_list.x), static_cast<int>(open_list.y),
                   static_cast<int>(open_list.width),
                   static_cast<int>(open_list.height));
  const int open_visible =
      std::min(layout.open_rows, static_cast<int>(search.open.size()));
  const int open_hover =
      hovered_row(open_list, open_scroll, search.open.size());
  for (int row = 0; row < open_visible; ++row) {
    const int index = open_scroll + row;
    if (index >= static_cast<int>(search.open.size())) {
      break;
    }
    const SearchFrontierEntry& entry =
        search.open[static_cast<std::size_t>(index)];
    Rectangle rect{open_list.x, open_list.y + row * kRowHeight, open_list.width,
                   static_cast<float>(kRowHeight)};
    if (index == 0) {
      DrawRectangleRec(rect, Fade(RAYWHITE, 0.08f));
    } else if (index == open_hover) {
      DrawRectangleRec(rect, Fade(RAYWHITE, 0.05f));
    }
    if (presentation.show_estimate && presentation.show_priority) {
      std::snprintf(line, sizeof line, "%d,%d  %s %d  h %d  f %d", entry.x,
                    entry.y, presentation.cost_label, entry.cost,
                    entry.estimate, entry.priority);
    } else {
      std::snprintf(line, sizeof line, "%d,%d  %s %d", entry.x, entry.y,
                    presentation.cost_label, entry.cost);
    }
    DrawTextEx(font, line, Vector2{rect.x + 4, rect.y + 3.0f}, kTableFontSize,
               0, index == 0 ? RAYWHITE : LIGHTGRAY);
  }
  EndScissorMode();

  DrawLineEx(Vector2{left, layout.divider2_y},
             Vector2{panel.x + panel.width - kPanelPadding, layout.divider2_y},
             1.0f, kPanelBorder);

  std::snprintf(line, sizeof line, "Closed (%zu)", search.closed.size());
  DrawTextEx(font, line, Vector2{left, layout.closed_header_y},
             kTableFontSize + 2, 0, RAYWHITE);

  const Rectangle closed_list = closed_list_rect(layout);
  BeginScissorMode(static_cast<int>(closed_list.x),
                   static_cast<int>(closed_list.y),
                   static_cast<int>(closed_list.width),
                   static_cast<int>(closed_list.height));
  const int closed_visible =
      std::min(layout.closed_rows, static_cast<int>(search.closed.size()));
  const int closed_hover =
      hovered_row(closed_list, closed_scroll, search.closed.size());
  for (int row = 0; row < closed_visible; ++row) {
    const int display = closed_scroll + row;
    if (display >= static_cast<int>(search.closed.size())) {
      break;
    }
    const std::size_t index =
        search.closed.size() - 1 - static_cast<std::size_t>(display);
    const SearchClosedEntry& entry = search.closed[index];
    Rectangle rect{closed_list.x, closed_list.y + row * kRowHeight,
                   closed_list.width, static_cast<float>(kRowHeight)};
    if (display == closed_hover) {
      DrawRectangleRec(rect, Fade(RAYWHITE, 0.05f));
    }
    if (entry.parent_x >= 0) {
      std::snprintf(line, sizeof line, "%d,%d  %s %d  from %d,%d", entry.x,
                    entry.y, presentation.cost_label, entry.cost,
                    entry.parent_x, entry.parent_y);
    } else {
      std::snprintf(line, sizeof line, "%d,%d  %s %d  start", entry.x, entry.y,
                    presentation.cost_label, entry.cost);
    }
    DrawTextEx(font, line, Vector2{rect.x + 4, rect.y + 3.0f}, kTableFontSize,
               0, display == 0 ? RAYWHITE : LIGHTGRAY);
  }
  EndScissorMode();

  const auto unit = simulation.world().units.find(selected);
  const Color legend_color = unit == simulation.world().units.end()
                                 ? RAYWHITE
                                 : unit_color(selected, unit->second->state());
  const float legend_y = panel.y + panel.height - 24.0f;
  float x = left;
  DrawRectangleRec(Rectangle{x, legend_y + 3.0f, 10.0f, 10.0f},
                   Fade(legend_color, 0.3f));
  x += 14.0f;
  DrawTextEx(font, "visited", Vector2{x, legend_y}, kTableFontSize, 0,
             LIGHTGRAY);
  x += MeasureTextEx(font, "visited", kTableFontSize, 0).x + 10.0f;

  DrawRectangleLinesEx(Rectangle{x, legend_y + 2.0f, 10.0f, 10.0f}, 1.0f,
                       Fade(legend_color, 0.95f));
  x += 14.0f;
  DrawTextEx(font, "frontier", Vector2{x, legend_y}, kTableFontSize, 0,
             LIGHTGRAY);
  x += MeasureTextEx(font, "frontier", kTableFontSize, 0).x + 10.0f;

  DrawCircleV(Vector2{x + 5.0f, legend_y + 7.0f}, 4.0f, legend_color);
  x += 12.0f;
  DrawTextEx(font, "expanded", Vector2{x, legend_y}, kTableFontSize, 0,
             LIGHTGRAY);
}

void draw_search_status(const SearchSimulation& simulation, int selected,
                        const Font& font) {
  const SearchSnapshot& search = simulation.view(selected);
  const GridAlgorithmPresentation presentation =
      grid_algorithm_presentation(search.algorithm);
  const int last_cost = search.closed.empty() ? -1 : search.closed.back().cost;

  char status[256];
  if (presentation.show_cost) {
    std::snprintf(status, sizeof status,
                  "tick %d  expand %zu  open %zu  node (%d,%d)  g %d  %s",
                  simulation.ticks(), search.closed.size(), search.open.size(),
                  search.expanded.first, search.expanded.second, last_cost,
                  search_state_label(search.state));
  } else {
    std::snprintf(status, sizeof status,
                  "tick %d  expand %zu  open %zu  node (%d,%d)  %s",
                  simulation.ticks(), search.closed.size(), search.open.size(),
                  search.expanded.first, search.expanded.second,
                  search_state_label(search.state));
  }

  const int x = std::max(
      kSimControlsRight + 10,
      GetScreenWidth() -
          static_cast<int>(MeasureTextEx(font, status, kUiFontSize, 0).x) - 10);
  const int y = GetScreenHeight() - (kBarHeight + kUiFontSize) / 2;
  DrawTextEx(font, status,
             Vector2{static_cast<float>(x), static_cast<float>(y)}, kUiFontSize,
             0, RAYWHITE);
}

void draw_simulate_controls(const SearchSimulation& simulation, int selected,
                            const UiState& ui, const Font& font) {
  const bool complete = simulation.search_complete();
  const SimulateLayout layout = simulate_layout();

  DrawRectangle(0, GetScreenHeight() - kBarHeight, GetScreenWidth(), kBarHeight,
                Color{0, 0, 0, 170});
  draw_button(layout.skip, "Skip to playback", true, font);
  draw_button(layout.pause, ui.playback == Playback::Running ? "Pause" : "Run",
              !complete, font);
  draw_button(layout.step, "Step", !complete, font);
  draw_button(layout.reset, "Reset", true, font);
  draw_speed_group(layout.speed, layout.slower, layout.faster, ui, font);
  draw_button(layout.quit, "Quit", true, font);
  draw_search_status(simulation, selected, font);
}

void advance_search(SearchSimulation& simulation, UiState& ui,
                    double frame_seconds) {
  if (ui.playback != Playback::Running || simulation.search_complete()) {
    return;
  }

  ui.accumulator += frame_seconds;
  const double period = 1.0 / ui.ticks_per_second;
  int stepped = 0;
  while (!simulation.search_complete() && ui.accumulator >= period &&
         stepped < kMaxCatchUpTicks) {
    simulation.step();
    ui.accumulator -= period;
    ++stepped;
  }
  if (stepped == kMaxCatchUpTicks) {
    ui.accumulator = 0.0;  // drop backlog after a stall
  }
}

class RaylibWindow {
 public:
  RaylibWindow(int width, int height, std::string title)
      : title_(std::move(title)) {
    InitWindow(width, height, title_.c_str());
    SetTargetFPS(60);
  }
  ~RaylibWindow() { CloseWindow(); }

  RaylibWindow(const RaylibWindow&) = delete;
  RaylibWindow& operator=(const RaylibWindow&) = delete;

  bool should_close() const { return WindowShouldClose(); }

 private:
  std::string title_;
};

class AnchorApp {
 public:
  AnchorApp(std::unique_ptr<World> world, std::string map_path, Mode mode)
      : map_path_(std::move(map_path)),
        window_(kWindowWidth, kWindowHeight, window_title(*world)),
        font_(load_ui_font()),
        mode_(mode),
        selected_(world->units.empty() ? 0 : world->units.begin()->first) {
    if (mode_ == Mode::Simulate) {
      search_ = std::make_unique<SearchSimulation>(std::move(world), map_path_);
    } else {
      playback_ = std::make_unique<AnchorSimulation>(std::move(world));
    }
  }

  ~AnchorApp() {
    if (font_.texture.id != GetFontDefault().texture.id) {
      UnloadFont(font_);
    }
  }

  int run() {
    while (!window_.should_close()) {
      const bool quit = handle_controls();
      if (mode_ == Mode::Simulate) {
        advance_search(*search_, ui_, GetFrameTime());
      } else {
        advance_playback(*playback_, ui_, GetFrameTime());
      }
      draw();
      if (quit) {
#ifdef ANCHOR_WEB_MAP
        emscripten_run_script("window.location.reload()");
#endif
        break;
      }
    }
    return EXIT_SUCCESS;
  }

 private:
  bool handle_controls() {
    if (mode_ == Mode::Simulate) {
      return handle_simulate_controls();
    }
    return handle_playback_controls();
  }

  bool handle_playback_controls() {
    const bool complete = playback_->complete();
    const ControlsLayout layout = controls_layout();

    if (clicked(layout.pause, !complete)) {
      ui_.playback = ui_.playback == Playback::Paused ? Playback::Running
                                                      : Playback::Paused;
      ui_.accumulator = 0.0;
    }
    if (clicked(layout.step, !complete)) {
      playback_->step();
      ui_.accumulator = 0.0;
    }
    if (clicked(layout.slower, true)) {
      ui_.change_speed(-1);
    }
    if (clicked(layout.faster, true)) {
      ui_.change_speed(1);
    }
    return clicked(layout.quit, true);
  }

  bool handle_simulate_controls() {
    const bool complete = search_->search_complete();
    const SimulateLayout layout = simulate_layout();

    if (clicked(layout.skip, true)) {
      handoff_to_playback();
      return false;
    }
    if (clicked(layout.pause, !complete)) {
      ui_.playback = ui_.playback == Playback::Paused ? Playback::Running
                                                      : Playback::Paused;
      ui_.accumulator = 0.0;
    }
    if (clicked(layout.step, !complete)) {
      search_->step();
      ui_.accumulator = 0.0;
    }
    if (clicked(layout.reset, true)) {
      reset_search();
    }
    if (clicked(layout.slower, true)) {
      ui_.change_speed(-1);
    }
    if (clicked(layout.faster, true)) {
      ui_.change_speed(1);
    }

    for (const auto& [id, rect] : unit_chip_rects(search_->world())) {
      if (clicked(rect, true)) {
        selected_ = id;
        open_scroll_ = 0;
        closed_scroll_ = 0;
      }
    }

    const float wheel = GetMouseWheelMove();
    if (wheel != 0.0f) {
      const SearchSnapshot& view = search_->view(selected_);
      const PanelLayout layout = panel_layout(search_->units());
      const int step = static_cast<int>(wheel * 3.0f);
      const Rectangle open_list = open_list_rect(layout);
      const Rectangle closed_list = closed_list_rect(layout);
      if (CheckCollisionPointRec(GetMousePosition(), open_list)) {
        const int max_scroll =
            std::max(0, static_cast<int>(view.open.size()) - layout.open_rows);
        open_scroll_ = std::clamp(open_scroll_ - step, 0, max_scroll);
      } else if (CheckCollisionPointRec(GetMousePosition(), closed_list)) {
        const int max_scroll = std::max(
            0, static_cast<int>(view.closed.size()) - layout.closed_rows);
        closed_scroll_ = std::clamp(closed_scroll_ - step, 0, max_scroll);
      }
    }

    return clicked(layout.quit, true);
  }

  void reset_search() {
    if (!search_->reset()) {
      std::cerr << "failed to reload '" << map_path_ << "'\n";
      return;
    }
    open_scroll_ = 0;
    closed_scroll_ = 0;
    ui_.accumulator = 0.0;
  }

  void handoff_to_playback() {
    std::unique_ptr<World> world = search_->release_world();
    playback_ = std::make_unique<AnchorSimulation>(std::move(world));
    search_.reset();
    mode_ = Mode::Playback;
    ui_.playback = Playback::Paused;
    ui_.accumulator = 0.0;
  }

  void draw() const {
    BeginDrawing();
    ClearBackground(kBackground);
    if (mode_ == Mode::Simulate) {
      draw_simulate();
    } else {
      draw_playback();
    }
    EndDrawing();
  }

  void draw_playback() const {
    const TerrainGrid* terrain = playback_->world().terrain();
    const View view = compute_view(*terrain, 0);
    draw_terrain(*terrain, view);
    draw_units(playback_->world(), view);
    draw_controls(*playback_, ui_, font_);
    draw_status(*playback_, ui_, font_);
  }

  void draw_simulate() const {
    const World& world = search_->world();
    const TerrainGrid* terrain = world.terrain();
    const View view = compute_view(*terrain, kPanelWidth);
    draw_terrain(*terrain, view);

    const SearchSnapshot& search = search_->view(selected_);
    const PanelLayout layout = panel_layout(world.units.size());
    const std::pair<int, int> hovered =
        hovered_search_tile(search, layout, open_scroll_, closed_scroll_);
    draw_search_overlay(search, selected_, view, hovered);
    draw_units(world, view);

    const auto selected_unit = world.units.find(selected_);
    if (selected_unit != world.units.end()) {
      const std::pair<int, int> position = selected_unit->second->position();
      DrawCircleLinesV(tile_center(view, position.first, position.second),
                       view.tile * 0.42f, RAYWHITE);
    }

    draw_simulate_controls(*search_, selected_, ui_, font_);
    draw_sidebar(*search_, selected_, open_scroll_, closed_scroll_, font_);
  }

  std::string map_path_;
  RaylibWindow window_;
  Font font_;
  Mode mode_;
  int selected_ = 0;
  int open_scroll_ = 0;
  int closed_scroll_ = 0;
  std::unique_ptr<SearchSimulation> search_;
  std::unique_ptr<AnchorSimulation> playback_;
  UiState ui_;
};

}  // namespace

int main(int argc, char* argv[]) {
  const Options opts = parse_args(argc, argv);
  std::string input_file = opts.input_file;
#ifdef ANCHOR_WEB_MAP
  if (input_file.empty()) {
    input_file = ANCHOR_WEB_MAP;
  }
#endif
  if (input_file.empty()) {
    std::cerr << "missing required --json <file>\n";
    print_usage(argv[0]);
    return EXIT_FAILURE;
  }

  std::stringstream error;
  std::unique_ptr<World> world(WorldFactory::createWorld(input_file, error));
  if (!world) {
    std::cerr << "failed to load '" << input_file << "': " << error.str()
              << '\n';
#ifdef ANCHOR_WEB_MAP
    EM_ASM(
        {
          if (window.anchorError)
            window.anchorError(UTF8ToString($0));
        },
        error.str().c_str());
#endif
    return EXIT_FAILURE;
  }

  print_loaded(*world);
#ifdef ANCHOR_WEB_MAP
  EM_ASM({
    if (window.anchorStarted)
      window.anchorStarted();
  });
  constexpr Mode kInitialMode = Mode::Simulate;
#else
  constexpr Mode kInitialMode = Mode::Playback;
#endif
  AnchorApp app(std::move(world), input_file, kInitialMode);
  return app.run();
}
