#pragma once

// Embedded SVG icons rasterized with Qt Svg. `@FILL@` is replaced at draw time
// so the same glyph follows the active palette.

#include <QPixmap>

namespace ccm::ui {

extern const char* const kSvgFoil;
extern const char* const kSvgSigned;
extern const char* const kSvgAltered;
extern const char* const kSvgHolo;
extern const char* const kSvgFirstEdition;

extern const char* const kSvgToolbarAdd;
extern const char* const kSvgToolbarEdit;
extern const char* const kSvgToolbarDelete;

extern const char* const kSvgAlert;
extern const char* const kSvgCheck;

// Rasterize `svg` to `size`x`size`. `fillHex` replaces every `@FILL@`.
QPixmap svgIconPixmap(const char* svg, int size, const char* fillHex = "#000000");

}  // namespace ccm::ui
