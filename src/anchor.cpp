#include <getopt.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

#include <raylib.h>

#ifdef ANCHOR_WEB_MAP
#include <emscripten.h>
#endif

#include "core/world.hpp"
#include "frontend/anchor-playback.hpp"
#include "frontend/anchor-simulation.hpp"

namespace {

constexpr int kWindowWidth = 960;
constexpr int kWindowHeight = 960;
constexpr int kBarHeight = 48;
// Right edge of the bottom-left buttons, so status text does not overlap them.
constexpr int kControlsRight = 469;
constexpr int kUiFontSize = 19;
constexpr int kFontBakeSize = 32;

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
constexpr Color kGroundColor{28, 31, 38, 255};
constexpr Color kElevatedColor{78, 82, 94, 255};
constexpr Color kGridColor{18, 20, 24, 255};
constexpr Color kStartColor{80, 210, 110, 255};
constexpr Color kTargetColor{230, 80, 70, 255};
constexpr Color kFailedColor{130, 130, 130, 255};
constexpr Color kUnitColors[] = {
    {230, 90, 70, 255},  {70, 150, 230, 255},  {90, 200, 110, 255},
    {230, 190, 70, 255}, {170, 110, 230, 255}, {70, 210, 200, 255},
};
constexpr int kUnitColorCount = sizeof(kUnitColors) / sizeof(kUnitColors[0]);

struct Options {
  std::string input_file;
};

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

View compute_view(const TerrainGrid& terrain) {
  const int usable_height = GetScreenHeight() - kBarHeight;
  const int tile = std::max(1, std::min(GetScreenWidth() / terrain.tile_width,
                                        usable_height / terrain.tile_height));
  return {tile, (GetScreenWidth() - tile * terrain.tile_width) / 2,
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

Color unit_color(int id, BattleUnit::State state) {
  if (state == BattleUnit::State::Failed) {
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
    const Color color = unit_color(id, unit.state());
    const auto& path = unit.history();
    for (std::size_t i = 1; i < path.size(); ++i) {
      DrawLineEx(tile_center(view, path[i - 1].first, path[i - 1].second),
                 tile_center(view, path[i].first, path[i].second), line_width,
                 Fade(color, 0.35f));
    }
  }

  for (const auto& [id, unit] : world.units) {
    const Color color = unit_color(id, unit.state());
    const Vector2 position =
        tile_center(view, unit.position().first, unit.position().second);
    const float radius = view.tile * 0.3f;
    DrawCircleV(position, radius, color);
    DrawCircleLinesV(position, radius, kBackground);
    if (unit.state() == BattleUnit::State::Finished) {
      DrawCircleLinesV(position, radius + 2.0f, RAYWHITE);
    }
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

bool clicked(Rectangle rect, bool enabled) {
  return enabled && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
         CheckCollisionPointRec(GetMousePosition(), rect);
}

void draw_button(Rectangle rect, const char* label, bool enabled,
                 const Font& font) {
  const bool hovered =
      enabled && CheckCollisionPointRec(GetMousePosition(), rect);
  DrawRectangleRec(rect, enabled ? (hovered ? Color{70, 74, 84, 255}
                                            : Color{44, 48, 56, 255})
                                 : Color{30, 32, 38, 255});
  DrawRectangleLinesEx(rect, 1.0f,
                       hovered ? RAYWHITE : Color{90, 94, 104, 255});
  const float width = MeasureTextEx(font, label, kUiFontSize, 0).x;
  DrawTextEx(font, label,
             Vector2{rect.x + (rect.width - width) / 2,
                     rect.y + (rect.height - kUiFontSize) / 2},
             kUiFontSize, 0, enabled ? RAYWHITE : GRAY);
}

void draw_speed_group(const ControlsLayout& layout, const UiState& ui,
                      const Font& font) {
  const bool hovered = CheckCollisionPointRec(GetMousePosition(), layout.speed);
  DrawRectangleRec(layout.speed, Color{26, 28, 34, 255});
  DrawRectangleLinesEx(layout.speed, 1.0f,
                       hovered ? RAYWHITE : Color{90, 94, 104, 255});

  const float text_y = layout.speed.y + (layout.speed.height - kUiFontSize) / 2;
  DrawTextEx(font, "Speed", Vector2{layout.speed.x + 8, text_y}, kUiFontSize, 0,
             LIGHTGRAY);

  char rate[16];
  std::snprintf(rate, sizeof rate, "%d/s", ui.ticks_per_second);
  const float label_width = MeasureTextEx(font, "Speed", kUiFontSize, 0).x;
  DrawTextEx(font, rate, Vector2{layout.speed.x + 8 + label_width + 8, text_y},
             kUiFontSize, 0, RAYWHITE);

  draw_button(layout.slower, "-", true, font);
  draw_button(layout.faster, "+", true, font);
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
  draw_speed_group(layout, ui, font);
  draw_button(layout.quit, "Quit", true, font);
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
  explicit AnchorApp(std::unique_ptr<World> world)
      : simulation_(std::move(world)),
        window_(kWindowWidth, kWindowHeight, window_title(simulation_.world())),
        font_(load_ui_font()) {}

  ~AnchorApp() {
    if (font_.texture.id != GetFontDefault().texture.id) {
      UnloadFont(font_);
    }
  }

  int run() {
    while (!window_.should_close()) {
      const bool quit = handle_controls();
      advance_playback(simulation_, ui_, GetFrameTime());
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
    const bool complete = simulation_.complete();
    const ControlsLayout layout = controls_layout();

    if (clicked(layout.pause, !complete)) {
      ui_.playback = ui_.playback == Playback::Paused ? Playback::Running
                                                      : Playback::Paused;
      ui_.accumulator = 0.0;
    }
    if (clicked(layout.step, !complete)) {
      simulation_.step();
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

  void draw() const {
    BeginDrawing();
    ClearBackground(kBackground);
    const TerrainGrid* terrain = simulation_.world().terrain();
    const View view = compute_view(*terrain);
    draw_terrain(*terrain, view);
    draw_units(simulation_.world(), view);
    draw_controls(simulation_, ui_, font_);
    draw_status(simulation_, ui_, font_);
    EndDrawing();
  }

  AnchorSimulation simulation_;
  RaylibWindow window_;
  UiState ui_;
  Font font_;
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
#endif
  AnchorApp app(std::move(world));
  return app.run();
}
