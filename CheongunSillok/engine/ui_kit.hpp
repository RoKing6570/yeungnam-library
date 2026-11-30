#pragma once

#include "theme.hpp"

#include <string>

namespace cheongun {

namespace UiKit {

bool begin_card(const char* id, const ThemePalette& pal, float width = 0.0f, float height = 0.0f);
void end_card();
void draw_badge(const char* text, const Color4& bg_color, const Color4& text_color);

}  // namespace UiKit

}  // namespace cheongun
