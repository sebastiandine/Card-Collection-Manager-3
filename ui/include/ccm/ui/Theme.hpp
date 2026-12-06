#pragma once

#include "ccm/domain/Enums.hpp"

class QString;

namespace ccm::ui {

// Fusion palette plus the Qt 6.5 color-scheme hint (Windows title bar included).
void applyTheme(Theme theme);

// Current palette text / highlighted-text as #RRGGBB, for SVG `@FILL@`.
[[nodiscard]] QString paletteTextHex();
[[nodiscard]] QString paletteHighlightedTextHex();

}  // namespace ccm::ui
