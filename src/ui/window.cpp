#include "ui/window.hpp"

#include <utility>

#include <raylib.h>

namespace anchor::ui {

RaylibWindow::RaylibWindow(int width, int height, std::string title)
    : title_(std::move(title)) {
  InitWindow(width, height, title_.c_str());
  SetTargetFPS(60);
}

RaylibWindow::~RaylibWindow() {
  CloseWindow();
}

bool RaylibWindow::should_close() const {
  return WindowShouldClose();
}

}  // namespace anchor::ui
