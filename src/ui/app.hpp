#pragma once

#include <memory>
#include <string>

#include <raylib.h>

#include "frontend/anchor-playback.hpp"
#include "ui/window.hpp"

class World;
class AnchorSimulation;
class SearchSimulation;

namespace anchor {

enum class Mode { Simulate, Playback };

class AnchorApp {
 public:
  AnchorApp(std::unique_ptr<World> world, std::string map_path, Mode mode);
  ~AnchorApp();

  AnchorApp(const AnchorApp&) = delete;
  AnchorApp& operator=(const AnchorApp&) = delete;

  int run();

 private:
  bool handle_controls();
  bool handle_playback_controls();
  bool handle_simulate_controls();
  void reset_search();
  void handoff_to_playback();
  void draw() const;
  void draw_playback() const;
  void draw_simulate() const;

  std::string map_path_;
  ui::RaylibWindow window_;
  Font font_;
  Mode mode_;
  int selected_ = 0;
  int open_scroll_ = 0;
  int closed_scroll_ = 0;
  std::unique_ptr<SearchSimulation> search_;
  std::unique_ptr<AnchorSimulation> playback_;
  UiState ui_;
};

}  // namespace anchor
