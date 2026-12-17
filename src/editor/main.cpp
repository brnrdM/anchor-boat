#include <getopt.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <optional>
#include <random>
#include <string>

#include <raylib.h>

#ifdef ANCHOR_EDITOR_WEB
#include <emscripten.h>
#endif

#include "core/terrain.hpp"
#include "editor/generation/generation-dialog.hpp"
#include "editor/generation/terrain-generation.hpp"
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
constexpr int kMenuButtonWidth = 72;
constexpr int kFileMenuWidth = 140;
constexpr int kEditMenuWidth = 200;

enum class Menu { kNone, kFile, kEdit };

#ifdef ANCHOR_EDITOR_WEB
constexpr int kLoadItem = 0;
constexpr int kSaveItem = 1;
constexpr int kValidateItem = 2;
constexpr int kSimulateItem = 3;
constexpr int kQuitItem = 4;
constexpr int kFileMenuItemCount = 5;
#else
constexpr int kSaveItem = 0;
constexpr int kValidateItem = 1;
constexpr int kQuitItem = 2;
constexpr int kFileMenuItemCount = 3;
#endif
constexpr int kGenerateItem = 0;
constexpr int kEditMenuItemCount = 1;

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

float menu_x(Menu menu) {
  return menu == Menu::kEdit ? static_cast<float>(kMenuButtonWidth) : 0.0f;
}

int menu_width(Menu menu) {
  return menu == Menu::kEdit ? kEditMenuWidth : kFileMenuWidth;
}

int menu_item_count(Menu menu) {
  return menu == Menu::kEdit ? kEditMenuItemCount : kFileMenuItemCount;
}

Rectangle menu_button_rect(Menu menu) {
  return Rectangle{menu_x(menu), 0.0f, static_cast<float>(kMenuButtonWidth),
                   static_cast<float>(kMenuBarHeight)};
}

Rectangle menu_item_rect(Menu menu, int index) {
  return Rectangle{menu_x(menu),
                   static_cast<float>(kMenuBarHeight + index * kMenuItemHeight),
                   static_cast<float>(menu_width(menu)),
                   static_cast<float>(kMenuItemHeight)};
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

void draw_menu(Menu open_menu, int hovered_item, const Font& font) {
  DrawRectangle(0, 0, GetScreenWidth(), kMenuBarHeight, kChrome);
  for (const Menu menu : {Menu::kFile, Menu::kEdit}) {
    const Rectangle button = menu_button_rect(menu);
    const bool hovered = CheckCollisionPointRec(GetMousePosition(), button);
    if (open_menu == menu || hovered) {
      DrawRectangleRec(button, kChromeHighlight);
    }
    draw_label(font, menu == Menu::kFile ? "File" : "Edit", button.x + 12.0f,
               button.y + (kMenuBarHeight - kMenuTextSize) / 2.0f, RAYWHITE,
               kMenuTextSize);
  }

  if (open_menu == Menu::kNone) {
    return;
  }

  const Rectangle dropdown{
      menu_x(open_menu), static_cast<float>(kMenuBarHeight),
      static_cast<float>(menu_width(open_menu)),
      static_cast<float>(kMenuItemHeight * menu_item_count(open_menu))};
  DrawRectangleRec(dropdown, kChrome);
  DrawRectangleLinesEx(dropdown, 1.0f, kChromeBorder);

  const char* file_labels[] = {
#ifdef ANCHOR_EDITOR_WEB
      "Load",
#endif
      "Save",     "Validate",
#ifdef ANCHOR_EDITOR_WEB
      "Simulate",
#endif
      "Quit",
  };
  const char* edit_labels[] = {"Generate via WFC"};
  const char* const* labels =
      open_menu == Menu::kFile ? file_labels : edit_labels;
  for (int index = 0; index < menu_item_count(open_menu); ++index) {
    const Rectangle item = menu_item_rect(open_menu, index);
    if (hovered_item == index) {
      DrawRectangleRec(item, kChromeHighlight);
    }
    draw_label(font, labels[index], item.x + 12.0f,
               item.y + (kMenuItemHeight - kTextSize) / 2.0f, RAYWHITE);
  }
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
  Menu open_menu = Menu::kNone;
  GenerationDialog generation_dialog;
  std::uint32_t generation_seed =
      static_cast<std::uint32_t>(std::random_device{}());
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
    const bool dialog_was_open = generation_dialog.is_open();
    GenerationDialog::Action dialog_action = GenerationDialog::Action::kNone;
    if (dialog_was_open) {
      dialog_action = generation_dialog.update();
    }
    if (dialog_action == GenerationDialog::Action::kGenerate) {
      generate_wfc(draft, generation_seed++, generation_dialog.settings());
      message = "generated; place Start and Target";
      message_until = GetTime() + 4.0;
    }

    const Vector2 mouse = GetMousePosition();
    const bool left_pressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    int hover_x = -1;
    int hover_y = -1;
    const bool over_grid = hovered_cell(draft, layout, mouse, hover_x, hover_y);

    int hovered_item = -1;
    if (!dialog_was_open && open_menu != Menu::kNone) {
      for (int index = 0; index < menu_item_count(open_menu); ++index) {
        if (CheckCollisionPointRec(mouse, menu_item_rect(open_menu, index))) {
          hovered_item = index;
          break;
        }
      }
    }

    bool ui_click = false;
    if (left_pressed && !dialog_was_open) {
      Menu clicked_menu = Menu::kNone;
      if (CheckCollisionPointRec(mouse, menu_button_rect(Menu::kFile))) {
        clicked_menu = Menu::kFile;
      } else if (CheckCollisionPointRec(mouse, menu_button_rect(Menu::kEdit))) {
        clicked_menu = Menu::kEdit;
      }

      if (clicked_menu != Menu::kNone) {
        ui_click = true;
        open_menu = open_menu == clicked_menu ? Menu::kNone : clicked_menu;
      } else if (open_menu != Menu::kNone) {
        ui_click = true;
        const Menu menu = open_menu;
        open_menu = Menu::kNone;

        int item = -1;
        for (int index = 0; index < menu_item_count(menu); ++index) {
          if (CheckCollisionPointRec(mouse, menu_item_rect(menu, index))) {
            item = index;
            break;
          }
        }

        if (menu == Menu::kFile) {
#ifdef ANCHOR_EDITOR_WEB
          if (item == kLoadItem) {
            EM_ASM({
              if (window.anchorLoad)
                window.anchorLoad();
            });
          } else if (item == kSaveItem) {
#else
          if (item == kSaveItem) {
#endif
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
          } else if (item == kValidateItem) {
            const std::optional<std::string> reason = draft.validation_error();
            message = reason ? "cannot load: " + *reason : "map can be loaded";
            message_until = GetTime() + 4.0;
#ifdef ANCHOR_EDITOR_WEB
          } else if (item == kSimulateItem) {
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
          } else if (item == kQuitItem) {
            quit();
          }
        } else if (menu == Menu::kEdit && item == kGenerateItem) {
          generation_dialog.open();
        }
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

    if (!dialog_was_open) {
      if (open_menu != Menu::kNone && IsKeyPressed(KEY_ESCAPE)) {
        open_menu = Menu::kNone;
      } else if (IsKeyPressed(KEY_ESCAPE)) {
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
    }

    if (!dialog_was_open && open_menu == Menu::kNone) {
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
    if (IsMouseButtonUp(MOUSE_BUTTON_LEFT) || open_menu != Menu::kNone ||
        dialog_was_open) {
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
    draw_menu(open_menu, hovered_item, font);
    draw_status(draft, path, message, hover_x, hover_y, font);
    generation_dialog.draw(font);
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
