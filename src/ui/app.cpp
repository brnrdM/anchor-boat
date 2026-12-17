#include "ui/app.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

#ifdef ANCHOR_WEB_MAP
#include <emscripten.h>
#endif

#include "core/terrain.hpp"
#include "core/world.hpp"
#include "frontend/anchor-simulation.hpp"
#include "frontend/search-simulation.hpp"
#include "ui/bars.hpp"
#include "ui/scene.hpp"
#include "ui/sidebar.hpp"
#include "ui/theme.hpp"
#include "ui/view.hpp"

namespace anchor {
namespace {

std::string window_title(const World& world) {
  const TerrainGrid* terrain = world.terrain();
  return terrain->name.empty() ? "anchor" : "anchor - " + terrain->name;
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

}  // namespace

AnchorApp::AnchorApp(std::unique_ptr<World> world, std::string map_path,
                     Mode mode)
    : map_path_(std::move(map_path)),
      window_(ui::kWindowWidth, ui::kWindowHeight, window_title(*world)),
      font_(ui::load_ui_font()),
      mode_(mode),
      selected_(world->units.empty() ? 0 : world->units.begin()->first) {
  if (mode_ == Mode::Simulate) {
    search_ = std::make_unique<SearchSimulation>(std::move(world), map_path_);
  } else {
    playback_ = std::make_unique<AnchorSimulation>(std::move(world));
  }
}

AnchorApp::~AnchorApp() {
  if (font_.texture.id != GetFontDefault().texture.id) {
    UnloadFont(font_);
  }
}

int AnchorApp::run() {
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

bool AnchorApp::handle_controls() {
  if (mode_ == Mode::Simulate) {
    return handle_simulate_controls();
  }
  return handle_playback_controls();
}

bool AnchorApp::handle_playback_controls() {
  const bool complete = playback_->complete();
  const ui::ControlsLayout layout = ui::controls_layout();

  if (ui::clicked(layout.pause, !complete)) {
    ui_.playback =
        ui_.playback == Playback::Paused ? Playback::Running : Playback::Paused;
    ui_.accumulator = 0.0;
  }
  if (ui::clicked(layout.step, !complete)) {
    playback_->step();
    ui_.accumulator = 0.0;
  }
  if (ui::clicked(layout.slower, true)) {
    ui_.change_speed(-1);
  }
  if (ui::clicked(layout.faster, true)) {
    ui_.change_speed(1);
  }
  return ui::clicked(layout.quit, true);
}

bool AnchorApp::handle_simulate_controls() {
  const bool complete = search_->search_complete();
  const ui::SimulateLayout layout = ui::simulate_layout();

  if (ui::clicked(layout.pause, !complete)) {
    ui_.playback =
        ui_.playback == Playback::Paused ? Playback::Running : Playback::Paused;
    ui_.accumulator = 0.0;
  }
  if (ui::clicked(layout.step, !complete)) {
    search_->step();
    ui_.accumulator = 0.0;
  }
  if (ui::clicked(layout.reset, true)) {
    reset_search();
  }
  if (ui::clicked(layout.slower, true)) {
    ui_.change_speed(-1);
  }
  if (ui::clicked(layout.faster, true)) {
    ui_.change_speed(1);
  }
  if (ui::clicked(layout.skip, true)) {
    handoff_to_playback();
    return false;
  }

  for (const auto& [id, rect] : ui::unit_chip_rects(search_->world())) {
    if (ui::clicked(rect, true)) {
      selected_ = id;
      open_scroll_ = 0;
      closed_scroll_ = 0;
    }
  }

  const float wheel = GetMouseWheelMove();
  if (wheel != 0.0f) {
    const SearchSnapshot& view = search_->view(selected_);
    const ui::PanelLayout layout = ui::panel_layout(search_->units());
    const int step = static_cast<int>(wheel * 3.0f);
    const Rectangle open_list = ui::open_list_rect(layout);
    const Rectangle closed_list = ui::closed_list_rect(layout);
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

  return ui::clicked(layout.quit, true);
}

void AnchorApp::reset_search() {
  if (!search_->reset()) {
    std::cerr << "failed to reload '" << map_path_ << "'\n";
    return;
  }
  open_scroll_ = 0;
  closed_scroll_ = 0;
  ui_.accumulator = 0.0;
}

void AnchorApp::handoff_to_playback() {
  std::unique_ptr<World> world = search_->release_world();
  playback_ = std::make_unique<AnchorSimulation>(std::move(world));
  search_.reset();
  mode_ = Mode::Playback;
  ui_.playback = Playback::Paused;
  ui_.accumulator = 0.0;
}

void AnchorApp::draw() const {
  BeginDrawing();
  ClearBackground(ui::kBackground);
  if (mode_ == Mode::Simulate) {
    draw_simulate();
  } else {
    draw_playback();
  }
  EndDrawing();
}

void AnchorApp::draw_playback() const {
  const TerrainGrid* terrain = playback_->world().terrain();
  const ui::View view = ui::compute_view(*terrain, 0);
  ui::draw_terrain(*terrain, view);
  ui::draw_units(playback_->world(), view);
  ui::draw_controls(*playback_, ui_, font_);
}

void AnchorApp::draw_simulate() const {
  const World& world = search_->world();
  const TerrainGrid* terrain = world.terrain();
  const ui::View view = ui::compute_view(*terrain, ui::kPanelWidth);
  ui::draw_terrain(*terrain, view);

  const SearchSnapshot& search = search_->view(selected_);
  const ui::PanelLayout layout = ui::panel_layout(world.units.size());
  const std::pair<int, int> hovered =
      ui::hovered_search_tile(search, layout, open_scroll_, closed_scroll_);
  const auto selected_unit = world.units.find(selected_);
  if (selected_unit != world.units.end()) {
    ui::draw_search_overlay(search, selected_, view, hovered);
  }
  ui::draw_units(world, view);

  if (selected_unit != world.units.end()) {
    const std::pair<int, int> position = selected_unit->second->position();
    DrawCircleLinesV(ui::tile_center(view, position.first, position.second),
                     view.tile * 0.42f, RAYWHITE);
  }

  ui::draw_simulate_controls(*search_, selected_, ui_, font_);
  ui::draw_sidebar(*search_, selected_, open_scroll_, closed_scroll_, font_);
}

}  // namespace anchor
