#pragma once

#include <string>

namespace anchor::ui {

class RaylibWindow {
 public:
  RaylibWindow(int width, int height, std::string title);
  ~RaylibWindow();

  RaylibWindow(const RaylibWindow&) = delete;
  RaylibWindow& operator=(const RaylibWindow&) = delete;

  bool should_close() const;

 private:
  std::string title_;
};

}  // namespace anchor::ui
