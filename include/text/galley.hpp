#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include <imgui.h>

namespace lv {

// One laid-out glyph: where it draws, which part of the atlas it uses, and how far
// the pen moved. The analogue of an epaint `Glyph` (src/ui/karaoke.rs:2632-2683).
struct Glyph {
    ImVec2 pos;      // top-left, in the line's own coordinates
    ImVec2 size;
    ImVec2 uv0, uv1; // 0..1, as ImFontGlyph gives them
    float advance = 0.0f;
    uint32_t cp = 0;
};

struct Row {
    std::vector<Glyph> glyphs;
    float width = 0.0f;
};

// The analogue of epaint's `Galley`: rows of glyphs with their pixel rects.
struct Galley {
    std::vector<Row> rows;
    float width = 0.0f;
    float height = 0.0f;
};

// Lays `text` out with `font`, `letter_spacing` extra points between letters.
// `max_width <= 0` or `wrap == false`: one row, however long.
Galley layout_text(ImFont* font, const std::string& text, float letter_spacing, float max_width, int max_rows,
                   bool wrap);

// The width of `text` on one row.
float text_width(ImFont* font, const std::string& text, float letter_spacing);

// Draws a galley at `at`, tinted `color`.
void paint_galley(ImDrawList* dl, const Galley& g, ImVec2 at, ImU32 color);

// Draws it scaled about `centre` — the same transform the lit copy gets, so the two
// layers stay on top of each other (karaoke.rs draws both through one `Xf`).
void paint_galley_scaled(ImDrawList* dl, const Galley& g, ImVec2 at, ImU32 color, float scale, ImVec2 centre);

} // namespace lv
