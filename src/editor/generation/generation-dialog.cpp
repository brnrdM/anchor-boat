#include "editor/generation/generation-dialog.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace {

constexpr int kPanelWidth = 600;
constexpr int kPanelHeight = 430;
constexpr int kPanelPadding = 24;
constexpr int kTitleSize = 28;
constexpr int kTextSize = 18;
constexpr int kRowHeight = 48;
constexpr int kButtonWidth = 140;
constexpr int kButtonHeight = 36;
constexpr int kButtonGap = 12;
constexpr float kMaxWeight = 12.0f;
constexpr int kSliderCount = 5;
constexpr float kDiagramCell = 8.0f;
constexpr float kDiagramStride = 9.0f;
constexpr float kDiagramGap = 3.0f;
constexpr float kDiagramSize = 17.0f;
constexpr float kDiagramX = 96.0f;

constexpr Color kPanelFill{40, 42, 46, 255};
constexpr Color kPanelBorder{64, 67, 72, 255};
constexpr Color kButtonFill{58, 61, 66, 255};
constexpr Color kButtonHover{78, 82, 88, 255};
constexpr Color kTrack{78, 82, 88, 255};
constexpr Color kSliderFill{214, 168, 74, 255};

constexpr const char* kSliderLabels[] = {
    "0 walls", "1 wall", "2 walls", "3 walls", "4 walls",
};

void draw_text(const Font& font, const char* text, float x, float y,
               Color color, int size = kTextSize) {
  DrawTextEx(font, text, Vector2{x, y}, static_cast<float>(size), 0, color);
}

void draw_button(const Font& font, Rectangle rect, const char* label) {
  const bool hovered = CheckCollisionPointRec(GetMousePosition(), rect);
  DrawRectangleRec(rect, hovered ? kButtonHover : kButtonFill);
  DrawRectangleLinesEx(rect, 1.0f, hovered ? RAYWHITE : kPanelBorder);
  draw_text(font, label, rect.x + 18.0f,
            rect.y + (rect.height - kTextSize) / 2.0f, RAYWHITE);
}

const std::array<std::vector<std::uint8_t>, kSliderCount>& pattern_diagrams() {
  static const auto diagrams = [] {
    std::array<std::vector<std::uint8_t>, kSliderCount> result;
    for (int walls = 0; walls < kSliderCount; ++walls) {
      result[walls] = wfc_pattern_masks(walls);
    }
    return result;
  }();
  return diagrams;
}

void draw_pattern(std::uint8_t mask, float x, float y, bool enabled) {
  const Color ground =
      enabled ? Color{30, 32, 36, 255} : Color{30, 32, 36, 120};
  const Color wall = enabled ? Color{78, 82, 88, 255} : Color{78, 82, 88, 90};
  for (int py = 0; py < 2; ++py) {
    for (int px = 0; px < 2; ++px) {
      const bool is_wall = ((mask >> (py * 2 + px)) & 1u) != 0;
      DrawRectangleRec(
          Rectangle{x + px * kDiagramStride, y + py * kDiagramStride,
                    kDiagramCell, kDiagramCell},
          is_wall ? wall : ground);
    }
  }
}

}  // namespace

void GenerationDialog::open() {
  _open = true;
  _dragging_slider = -1;
}

GenerationDialog::Action GenerationDialog::update() {
  if (!_open) {
    return Action::kNone;
  }
  if (IsKeyPressed(KEY_ESCAPE)) {
    close();
    return Action::kCancel;
  }

  const Vector2 mouse = GetMousePosition();
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    if (CheckCollisionPointRec(mouse, generate_button_rect())) {
      close();
      return Action::kGenerate;
    }
    if (CheckCollisionPointRec(mouse, cancel_button_rect())) {
      close();
      return Action::kCancel;
    }
    for (int index = 0; index < kSliderCount; ++index) {
      if (CheckCollisionPointRec(mouse, slider_rect(index))) {
        _dragging_slider = index;
        set_slider(index, mouse.x);
        break;
      }
    }
  }

  if (_dragging_slider >= 0) {
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
      set_slider(_dragging_slider, mouse.x);
    } else {
      _dragging_slider = -1;
    }
  }
  return Action::kNone;
}

void GenerationDialog::draw(const Font& font) const {
  if (!_open) {
    return;
  }

  DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.65f));
  const Rectangle panel = panel_rect();
  DrawRectangleRec(panel, kPanelFill);
  DrawRectangleLinesEx(panel, 1.0f, kPanelBorder);

  draw_text(font, "Generate via WFC", panel.x + kPanelPadding, panel.y + 20.0f,
            RAYWHITE, kTitleSize);
  draw_text(font, "Higher weights favor a pattern class; zero removes it.",
            panel.x + kPanelPadding, panel.y + 58.0f, LIGHTGRAY);
  draw_text(font, "Each row shows its allowed 2x2 tiling patterns.",
            panel.x + kPanelPadding, panel.y + 82.0f, LIGHTGRAY);

  for (int index = 0; index < kSliderCount; ++index) {
    const Rectangle slider = slider_rect(index);
    const float center_y = slider.y + slider.height / 2.0f;
    const double weight =
        _settings.wall_weights[static_cast<std::size_t>(index)];
    const float fraction = static_cast<float>(weight / kMaxWeight);

    draw_text(font, kSliderLabels[index], panel.x + kPanelPadding, slider.y,
              RAYWHITE);
    const auto& diagrams = pattern_diagrams()[index];
    for (std::size_t diagram = 0; diagram < diagrams.size(); ++diagram) {
      const float x =
          panel.x + kDiagramX + diagram * (kDiagramSize + kDiagramGap);
      draw_pattern(diagrams[diagram], x, slider.y + 0.5f, weight > 0.0);
    }
    DrawRectangleRec(Rectangle{slider.x, center_y - 2.0f, slider.width, 4.0f},
                     kTrack);
    DrawRectangleRec(
        Rectangle{slider.x, center_y - 2.0f, slider.width * fraction, 4.0f},
        kSliderFill);
    DrawCircleV(Vector2{slider.x + slider.width * fraction, center_y}, 7.0f,
                RAYWHITE);
    draw_text(font, TextFormat("%.1f", weight), panel.x + panel.width - 70.0f,
              slider.y, LIGHTGRAY);
  }

  draw_button(font, generate_button_rect(), "Generate");
  draw_button(font, cancel_button_rect(), "Cancel");
}

Rectangle GenerationDialog::panel_rect() const {
  return Rectangle{(GetScreenWidth() - kPanelWidth) / 2.0f,
                   (GetScreenHeight() - kPanelHeight) / 2.0f,
                   static_cast<float>(kPanelWidth),
                   static_cast<float>(kPanelHeight)};
}

Rectangle GenerationDialog::slider_rect(int index) const {
  const Rectangle panel = panel_rect();
  return Rectangle{panel.x + 196.0f,
                   panel.y + 104.0f + index * static_cast<float>(kRowHeight),
                   panel.width - 284.0f, 18.0f};
}

Rectangle GenerationDialog::generate_button_rect() const {
  const Rectangle cancel = cancel_button_rect();
  return Rectangle{cancel.x - kButtonGap - kButtonWidth, cancel.y,
                   static_cast<float>(kButtonWidth),
                   static_cast<float>(kButtonHeight)};
}

Rectangle GenerationDialog::cancel_button_rect() const {
  const Rectangle panel = panel_rect();
  return Rectangle{panel.x + panel.width - kPanelPadding - kButtonWidth,
                   panel.y + panel.height - kPanelPadding - kButtonHeight,
                   static_cast<float>(kButtonWidth),
                   static_cast<float>(kButtonHeight)};
}

void GenerationDialog::set_slider(int index, float mouse_x) {
  const Rectangle slider = slider_rect(index);
  const float fraction =
      std::clamp((mouse_x - slider.x) / slider.width, 0.0f, 1.0f);
  const double value =
      std::round(static_cast<double>(fraction) * kMaxWeight * 10.0) / 10.0;
  _settings.wall_weights[static_cast<std::size_t>(index)] = value;
}

void GenerationDialog::close() {
  _open = false;
  _dragging_slider = -1;
}
