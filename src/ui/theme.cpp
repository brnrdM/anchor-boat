#include "ui/theme.hpp"

namespace anchor::ui {
namespace {

#ifdef ANCHOR_FONT_PATH
constexpr const char* kFontPath = ANCHOR_FONT_PATH;
#else
constexpr const char* kFontPath = "assets/NotoSans-Regular.ttf";
#endif
constexpr int kFontBakeSize = 32;
constexpr Color kUnitColors[] = {
    {230, 90, 70, 255},  {70, 150, 230, 255},  {90, 200, 110, 255},
    {230, 190, 70, 255}, {170, 110, 230, 255}, {70, 210, 200, 255},
};
constexpr int kUnitColorCount =
    static_cast<int>(sizeof(kUnitColors) / sizeof(kUnitColors[0]));

}  // namespace

Font load_ui_font() {
  Font font = LoadFontEx(kFontPath, kFontBakeSize, nullptr, 0);
  if (font.texture.id == 0 || font.glyphCount == 0) {
    return GetFontDefault();
  }
  SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
  return font;
}

Color unit_color(int id, AbstractUnit::State state) {
  if (state == AbstractUnit::State::Failed) {
    return kFailedColor;
  }
  return kUnitColors[(id - 1) % kUnitColorCount];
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

}  // namespace anchor::ui
