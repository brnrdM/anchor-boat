#include <getopt.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>

#include <raylib.h>

#ifdef ANCHOR_EDITOR_WEB
#include <emscripten.h>
#endif

#include "core/terrain.hpp"
#include "editor/terrain-draft.hpp"
#include "ui/theme.hpp"

namespace {

constexpr int kMenuBarHeight = 28;
constexpr int kStatusBarHeight = 26;
constexpr int kPaletteWidth = 132;
constexpr int kToolHeight = 44;
constexpr int kToolGap = 6;
constexpr int kTextSize = 16;
constexpr int kMenuTextSize = 26;
constexpr int kPaletteTextSize = 22;
constexpr int kMenuItemHeight = 26;
constexpr int kFileMenuWidth = 64;
constexpr int kDropdownWidth = 140;
#ifdef ANCHOR_EDITOR_WEB
constexpr int kMenuItemCount = 4;
constexpr int kSimulateItem = 2;
#else
constexpr int kMenuItemCount = 3;
#endif
constexpr int kQuitItem = kMenuItemCount - 1;

const Color kBackground{18, 18, 20, 255};
const Color kChrome{40, 42, 46, 255};
const Color kChromeHighlight{58, 61, 66, 255};
const Color kChromeBorder{64, 67, 72, 255};
const Color kGridLine{48, 50, 55, 255};

struct Tool {
  const char* label;
  float value;
};

constexpr Tool kTools[] = {
    {"Ground", TerrainGrid::kGround},
    {"Wall", TerrainGrid::kElevated},
    {"Start", TerrainGrid::kStart},
    {"Target", TerrainGrid::kTarget},
};
constexpr int kToolCount = sizeof(kTools) / sizeof(kTools[0]);

struct Options {
  std::string input_file;
  std::string output_file;
  int new_side = 0;
};

struct Layout {
  int cell;
  int origin_x;
  int origin_y;
};

void print_usage(const char* program) {
  std::cout << "Usage: " << program << " <file.json>\n"
            << "       " << program << " --new <side> [--output <file>]\n\n"
            << "  -n, --new <side>     Create an all-ground square map (min "
               "32)\n"
            << "  -o, --output <file>  Output path for a new map (default: "
               "map-<month>-<day>-<hour>-<minute>-<second>.json)\n"
            << "  -h, --help           Show this help\n";
}

std::string default_new_file_name() {
  char stamp[32] = "map";
  const std::time_t now = std::time(nullptr);
  const std::tm* local = std::localtime(&now);
  if (local != nullptr) {
    std::strftime(stamp, sizeof stamp, "map-%m-%d-%H-%M-%S", local);
  }
  return std::string(stamp) + ".json";
}

[[noreturn]] void fail_usage(const char* program, const std::string& message) {
  std::cerr << message << '\n';
  print_usage(program);
  std::exit(EXIT_FAILURE);
}

Options parse_args(int argc, char* argv[]) {
  static const option long_options[] = {
      {"new", required_argument, nullptr, 'n'},
      {"output", required_argument, nullptr, 'o'},
      {"help", no_argument, nullptr, 'h'},
      {nullptr, 0, nullptr, 0},
  };

  Options options;
  int opt;
  while ((opt = getopt_long(argc, argv, "n:o:h", long_options, nullptr)) !=
         -1) {
    switch (opt) {
      case 'n': {
        char* end = nullptr;
        const long side = std::strtol(optarg, &end, 10);
        if (end == optarg || *end != '\0' || side < 0) {
          fail_usage(argv[0],
                     "invalid --new side '" + std::string(optarg) + "'");
        }
        options.new_side = static_cast<int>(side);
        break;
      }
      case 'o':
        options.output_file = optarg;
        break;
      case 'h':
        print_usage(argv[0]);
        std::exit(EXIT_SUCCESS);
      default:
        print_usage(argv[0]);
        std::exit(EXIT_FAILURE);
    }
  }

  if (optind < argc) {
    options.input_file = argv[optind++];
  }
  if (optind < argc) {
    fail_usage(argv[0],
               "unexpected argument '" + std::string(argv[optind]) + "'");
  }
  if (options.new_side > 0) {
    if (!options.input_file.empty()) {
      fail_usage(argv[0], "--new cannot be combined with an input file");
    }
    if (options.new_side < TerrainGrid::tile_min_width) {
      fail_usage(argv[0], "--new side must be at least " +
                              std::to_string(TerrainGrid::tile_min_width));
    }
  } else if (options.input_file.empty()) {
    fail_usage(argv[0], "missing input file");
  }
  return options;
}

Layout compute_layout(const TerrainDraft& draft) {
  const int available_width = GetScreenWidth() - kPaletteWidth;
  const int available_height =
      GetScreenHeight() - kMenuBarHeight - kStatusBarHeight;
  int cell = std::min(available_width / draft.width(),
                      available_height / draft.height());
  cell = std::max(cell, 8);

  Layout layout{cell, 0, 0};
  layout.origin_x =
      kPaletteWidth + (available_width - cell * draft.width()) / 2;
  layout.origin_y =
      kMenuBarHeight + (available_height - cell * draft.height()) / 2;
  return layout;
}

Rectangle cell_rect(const Layout& layout, int x, int y) {
  return Rectangle{static_cast<float>(layout.origin_x + x * layout.cell),
                   static_cast<float>(layout.origin_y + y * layout.cell),
                   static_cast<float>(layout.cell),
                   static_cast<float>(layout.cell)};
}

bool hovered_cell(const TerrainDraft& draft, const Layout& layout,
                  Vector2 mouse, int& x, int& y) {
  const Rectangle grid{static_cast<float>(layout.origin_x),
                       static_cast<float>(layout.origin_y),
                       static_cast<float>(layout.cell * draft.width()),
                       static_cast<float>(layout.cell * draft.height())};
  if (!CheckCollisionPointRec(mouse, grid)) {
    return false;
  }
  x = static_cast<int>((mouse.x - grid.x) / layout.cell);
  y = static_cast<int>((mouse.y - grid.y) / layout.cell);
  return x >= 0 && y >= 0 && x < draft.width() && y < draft.height();
}

Rectangle file_button_rect() {
  return Rectangle{0.0f, 0.0f, static_cast<float>(kFileMenuWidth),
                   static_cast<float>(kMenuBarHeight)};
}

Rectangle menu_item_rect(int index) {
  return Rectangle{
      0.0f, static_cast<float>(kMenuBarHeight + index * kMenuItemHeight),
      static_cast<float>(kDropdownWidth), static_cast<float>(kMenuItemHeight)};
}

Rectangle palette_rect() {
  return Rectangle{0.0f, static_cast<float>(kMenuBarHeight),
                   static_cast<float>(kPaletteWidth),
                   static_cast<float>(GetScreenHeight() - kMenuBarHeight -
                                      kStatusBarHeight)};
}

Rectangle tool_rect(int index) {
  return Rectangle{
      8.0f,
      static_cast<float>(kMenuBarHeight + 8 + index * (kToolHeight + kToolGap)),
      static_cast<float>(kPaletteWidth) - 16.0f,
      static_cast<float>(kToolHeight)};
}

Color tile_color(float value) {
  if (value == TerrainGrid::kElevated) {
    return Color{78, 82, 88, 255};
  }
  if (value == TerrainGrid::kStart) {
    return Color{74, 156, 94, 255};
  }
  if (value == TerrainGrid::kTarget) {
    return Color{214, 168, 74, 255};
  }
  if (value == TerrainGrid::kGround) {
    return Color{30, 32, 36, 255};
  }
  return Color{128, 128, 128, 255};
}

const char* tile_name(float value) {
  for (const Tool& tool : kTools) {
    if (tool.value == value) {
      return tool.label;
    }
  }
  return "unknown";
}

void draw_label(const Font& font, const char* text, float x, float y,
                Color color, int size = kTextSize) {
  DrawTextEx(font, text, Vector2{x, y}, static_cast<float>(size), 0, color);
}

void draw_menu(bool menu_open, int hovered_item, const Font& font) {
  DrawRectangle(0, 0, GetScreenWidth(), kMenuBarHeight, kChrome);
  const Rectangle file_button = file_button_rect();
  const bool file_hovered =
      CheckCollisionPointRec(GetMousePosition(), file_button);
  if (menu_open || file_hovered) {
    DrawRectangleRec(file_button, kChromeHighlight);
  }
  draw_label(font, "File", file_button.x + 12.0f,
             file_button.y + (kMenuBarHeight - kMenuTextSize) / 2.0f, RAYWHITE,
             kMenuTextSize);

  if (!menu_open) {
    return;
  }

  const Rectangle save_item = menu_item_rect(0);
  const Rectangle validate_item = menu_item_rect(1);
#ifdef ANCHOR_EDITOR_WEB
  const Rectangle simulate_item = menu_item_rect(kSimulateItem);
#endif
  const Rectangle quit_item = menu_item_rect(kQuitItem);
  DrawRectangle(0, kMenuBarHeight, kDropdownWidth,
                kMenuItemHeight * kMenuItemCount, kChrome);
  DrawRectangleLinesEx(
      Rectangle{0.0f, static_cast<float>(kMenuBarHeight),
                static_cast<float>(kDropdownWidth),
                static_cast<float>(kMenuItemHeight * kMenuItemCount)},
      1.0f, kChromeBorder);
  if (hovered_item == 0) {
    DrawRectangleRec(save_item, kChromeHighlight);
  }
  if (hovered_item == 1) {
    DrawRectangleRec(validate_item, kChromeHighlight);
  }
#ifdef ANCHOR_EDITOR_WEB
  if (hovered_item == kSimulateItem) {
    DrawRectangleRec(simulate_item, kChromeHighlight);
  }
#endif
  if (hovered_item == kQuitItem) {
    DrawRectangleRec(quit_item, kChromeHighlight);
  }
  draw_label(font, "Save", save_item.x + 12.0f,
             save_item.y + (kMenuItemHeight - kTextSize) / 2.0f, RAYWHITE);
  draw_label(font, "Validate", validate_item.x + 12.0f,
             validate_item.y + (kMenuItemHeight - kTextSize) / 2.0f, RAYWHITE);
#ifdef ANCHOR_EDITOR_WEB
  draw_label(font, "Simulate", simulate_item.x + 12.0f,
             simulate_item.y + (kMenuItemHeight - kTextSize) / 2.0f, RAYWHITE);
#endif
  draw_label(font, "Quit", quit_item.x + 12.0f,
             quit_item.y + (kMenuItemHeight - kTextSize) / 2.0f, RAYWHITE);
}

void draw_palette(int selected, const Font& font) {
  DrawRectangleRec(palette_rect(), kChrome);
  DrawLine(kPaletteWidth - 1, kMenuBarHeight, kPaletteWidth - 1,
           GetScreenHeight() - kStatusBarHeight, kChromeBorder);
  for (int index = 0; index < kToolCount; ++index) {
    const Rectangle rect = tool_rect(index);
    const bool hovered = CheckCollisionPointRec(GetMousePosition(), rect);
    DrawRectangleRec(
        rect, index == selected ? kChromeHighlight : Color{32, 34, 38, 255});
    DrawRectangleLinesEx(rect, 1.0f,
                         index == selected ? RAYWHITE : kChromeBorder);
    DrawRectangle(static_cast<int>(rect.x) + 10,
                  static_cast<int>(rect.y) + (kToolHeight - 12) / 2, 12, 12,
                  tile_color(kTools[index].value));
    draw_label(font, kTools[index].label, rect.x + 30.0f,
               rect.y + (rect.height - kPaletteTextSize) / 2.0f, RAYWHITE,
               kPaletteTextSize);
    if (hovered) {
      DrawRectangleLinesEx(rect, 1.0f, RAYWHITE);
    }
  }
}

void draw_grid(const TerrainDraft& draft, const Layout& layout, int hover_x,
               int hover_y) {
  for (int y = 0; y < draft.height(); ++y) {
    for (int x = 0; x < draft.width(); ++x) {
      DrawRectangleRec(cell_rect(layout, x, y), tile_color(draft.at(x, y)));
    }
  }

  const int left = layout.origin_x;
  const int top = layout.origin_y;
  const int right = left + layout.cell * draft.width();
  const int bottom = top + layout.cell * draft.height();
  for (int x = 0; x <= draft.width(); ++x) {
    DrawLine(left + x * layout.cell, top, left + x * layout.cell, bottom,
             kGridLine);
  }
  for (int y = 0; y <= draft.height(); ++y) {
    DrawLine(left, top + y * layout.cell, right, top + y * layout.cell,
             kGridLine);
  }

  if (hover_x >= 0 && hover_y >= 0) {
    DrawRectangleLinesEx(cell_rect(layout, hover_x, hover_y), 1.0f, RAYWHITE);
  }
}

void paint_line(TerrainDraft& draft, std::pair<int, int>& last, int x, int y,
                float value) {
  const int from_x = last.first;
  const int from_y = last.second;
  if (from_x < 0) {
    draft.paint(x, y, value);
    last = {x, y};
    return;
  }

  const int delta_x = x - from_x;
  const int delta_y = y - from_y;
  const int steps = std::max(std::abs(delta_x), std::abs(delta_y));
  if (steps == 0) {
    return;
  }
  for (int step = 0; step <= steps; ++step) {
    draft.paint(from_x + delta_x * step / steps,
                from_y + delta_y * step / steps, value);
  }
  last = {x, y};
}

void draw_status(const TerrainDraft& draft, const std::string& path,
                 const std::string& message, int hover_x, int hover_y,
                 const Font& font) {
  DrawRectangle(0, GetScreenHeight() - kStatusBarHeight, GetScreenWidth(),
                kStatusBarHeight, kChrome);

  int starts = 0;
  int targets = 0;
  for (int y = 0; y < draft.height(); ++y) {
    for (int x = 0; x < draft.width(); ++x) {
      const float value = draft.at(x, y);
      starts += value == TerrainGrid::kStart ? 1 : 0;
      targets += value == TerrainGrid::kTarget ? 1 : 0;
    }
  }

  std::string text;
  if (hover_x >= 0 && hover_y >= 0) {
    text = std::to_string(hover_x) + "," + std::to_string(hover_y) + " " +
           tile_name(draft.at(hover_x, hover_y)) + "  |  ";
  }
  text += "starts " + std::to_string(starts) + "  targets " +
          std::to_string(targets) + "  |  ";
  text += message.empty() ? path : message;

  const float y = static_cast<float>(GetScreenHeight() - kStatusBarHeight) +
                  (kStatusBarHeight - kTextSize) / 2.0f;
  draw_label(font, text.c_str(), 10.0f, y, LIGHTGRAY);
}

int run(TerrainDraft& draft, const std::string& path) {
  InitWindow(anchor::ui::kWindowWidth, anchor::ui::kWindowHeight,
             "anchor-boat editor");
  SetTargetFPS(60);
  Font font = anchor::ui::load_ui_font();
#ifdef ANCHOR_EDITOR_WEB
  EM_ASM({
    if (window.anchorStarted)
      window.anchorStarted();
  });
#endif

  const Layout layout = compute_layout(draft);
  int selected = 1;
  bool menu_open = false;
  bool stroking = false;
  std::pair<int, int> last_painted{-1, -1};
  std::string message;
  double message_until = 0.0;

  bool running = true;
  auto quit = [&running]() {
    running = false;
#ifdef ANCHOR_EDITOR_WEB
    emscripten_run_script("window.location.reload()");
#endif
  };
  while (running && !WindowShouldClose()) {
    const Vector2 mouse = GetMousePosition();
    const bool left_pressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    int hover_x = -1;
    int hover_y = -1;
    const bool over_grid = hovered_cell(draft, layout, mouse, hover_x, hover_y);

    const Rectangle save_item = menu_item_rect(0);
    const Rectangle validate_item = menu_item_rect(1);
#ifdef ANCHOR_EDITOR_WEB
    const Rectangle simulate_item = menu_item_rect(kSimulateItem);
#endif
    const Rectangle quit_item = menu_item_rect(kQuitItem);
    int hovered_item = -1;
    if (menu_open) {
      if (CheckCollisionPointRec(mouse, save_item)) {
        hovered_item = 0;
      } else if (CheckCollisionPointRec(mouse, validate_item)) {
        hovered_item = 1;
#ifdef ANCHOR_EDITOR_WEB
      } else if (CheckCollisionPointRec(mouse, simulate_item)) {
        hovered_item = kSimulateItem;
#endif
      } else if (CheckCollisionPointRec(mouse, quit_item)) {
        hovered_item = kQuitItem;
      }
    }

    bool ui_click = false;
    if (left_pressed) {
      if (menu_open) {
        ui_click = true;
        if (CheckCollisionPointRec(mouse, save_item)) {
          std::string error;
          if (draft.save(path, error)) {
            message = "saved " + path;
#ifdef ANCHOR_EDITOR_WEB
            const std::string download_name =
                draft.name().empty() ? "map.json" : draft.name() + ".json";
            EM_ASM(
                {
                  if (window.anchorDownload)
                    window.anchorDownload(UTF8ToString($0), UTF8ToString($1));
                },
                path.c_str(), download_name.c_str());
#endif
          } else {
            message = "error: " + error;
          }
          message_until = GetTime() + 2.0;
        } else if (CheckCollisionPointRec(mouse, validate_item)) {
          const std::optional<std::string> reason = draft.validation_error();
          message = reason ? "cannot load: " + *reason : "map can be loaded";
          message_until = GetTime() + 4.0;
#ifdef ANCHOR_EDITOR_WEB
        } else if (CheckCollisionPointRec(mouse, simulate_item)) {
          std::string error;
          if (draft.save(path, error)) {
            EM_ASM(
                {
                  if (window.anchorSimulate)
                    window.anchorSimulate(UTF8ToString($0));
                },
                path.c_str());
          } else {
            message = "error: " + error;
            message_until = GetTime() + 2.0;
          }
#endif
        } else if (CheckCollisionPointRec(mouse, quit_item)) {
          quit();
        }
        menu_open = false;
      } else if (CheckCollisionPointRec(mouse, file_button_rect())) {
        menu_open = true;
        ui_click = true;
      } else if (CheckCollisionPointRec(mouse, palette_rect())) {
        ui_click = true;
        for (int index = 0; index < kToolCount; ++index) {
          if (CheckCollisionPointRec(mouse, tool_rect(index))) {
            selected = index;
            break;
          }
        }
      }
    }

    if (menu_open && IsKeyPressed(KEY_ESCAPE)) {
      menu_open = false;
    } else if (!menu_open && IsKeyPressed(KEY_ESCAPE)) {
      quit();
    }

    if (IsKeyPressed(KEY_ZERO)) {
      selected = 0;
    } else if (IsKeyPressed(KEY_ONE)) {
      selected = 1;
    } else if (IsKeyPressed(KEY_TWO)) {
      selected = 2;
    } else if (IsKeyPressed(KEY_THREE)) {
      selected = 3;
    }

    if (!menu_open) {
      if (left_pressed && over_grid && !ui_click) {
        stroking = true;
        last_painted = {-1, -1};
        paint_line(draft, last_painted, hover_x, hover_y,
                   kTools[selected].value);
      } else if (stroking && IsMouseButtonDown(MOUSE_BUTTON_LEFT) &&
                 over_grid) {
        paint_line(draft, last_painted, hover_x, hover_y,
                   kTools[selected].value);
      }
    }
    if (IsMouseButtonUp(MOUSE_BUTTON_LEFT) || menu_open) {
      stroking = false;
      last_painted = {-1, -1};
    }

    if (GetTime() >= message_until) {
      message.clear();
    }

    BeginDrawing();
    ClearBackground(kBackground);
    draw_grid(draft, layout, hover_x, hover_y);
    draw_palette(selected, font);
    draw_menu(menu_open, hovered_item, font);
    draw_status(draft, path, message, hover_x, hover_y, font);
    EndDrawing();
  }

  if (font.texture.id != GetFontDefault().texture.id) {
    UnloadFont(font);
  }
  CloseWindow();
  return 0;
}

}  // namespace

int main(int argc, char* argv[]) {
  const Options options = parse_args(argc, argv);

  std::optional<TerrainDraft> draft;
  std::string path;
  std::string error;
  if (options.new_side > 0) {
    path = options.output_file.empty() ? default_new_file_name()
                                       : options.output_file;
    const std::string name = std::filesystem::path(path).stem().string();
    draft = TerrainDraft::make_new(options.new_side, name);
  } else {
    path = options.input_file;
    draft = TerrainDraft::load(path, error);
  }
  if (!draft) {
    std::cerr << "cannot open '" << path << "': " << error << '\n';
#ifdef ANCHOR_EDITOR_WEB
    EM_ASM(
        {
          if (window.anchorEditorError)
            window.anchorEditorError(UTF8ToString($0));
        },
        error.c_str());
#endif
    return EXIT_FAILURE;
  }
  return run(*draft, path);
}
