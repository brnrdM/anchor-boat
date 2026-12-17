#pragma once

#include <raylib.h>

#include "editor/generation/terrain-generation.hpp"

/**
 * @brief Modal dialog that edits WFC pattern weights before generation.
 *
 * Owns only dialog state. Generation stays a free function over TerrainDraft,
 * so this type is disposable UI, not part of the generator model.
 */
class GenerationDialog {
 public:
  enum class Action { kNone, kGenerate, kCancel };

  /**
   * @brief Show the dialog, keeping the last edited weights.
   */
  void open();

  /**
   * @brief Whether the dialog currently blocks editor input.
   * @return True while open.
   */
  bool is_open() const { return _open; }

  /**
   * @brief Process slider and button input for one frame.
   * @return Button action, or kNone.
   */
  Action update();

  /**
   * @brief Draw the modal over the editor.
   * @param font Loaded UI font.
   */
  void draw(const Font& font) const;

  /**
   * @brief Weights currently selected in the dialog.
   * @return Immutable settings view.
   */
  const WfcSettings& settings() const { return _settings; }

 private:
  Rectangle panel_rect() const;
  Rectangle slider_rect(int index) const;
  Rectangle generate_button_rect() const;
  Rectangle cancel_button_rect() const;
  void set_slider(int index, float mouse_x);
  void close();

  bool _open = false;
  int _dragging_slider = -1;
  WfcSettings _settings;
};
