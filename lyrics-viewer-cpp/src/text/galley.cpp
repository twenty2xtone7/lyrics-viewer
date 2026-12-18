#include "text/galley.hpp"

#include <algorithm>
#include <cstring>

namespace lv {
namespace {

// ImGui's own decoder lives in imgui_internal.h; this is the same walk without the include.
unsigned int next_cp(const char*& s) {
    const unsigned char c = static_cast<unsigned char>(*s);
    if (c < 0x80) { ++s; return c; }
    const int n = (c >= 0xF0) ? 4 : (c >= 0xE0 ? 3 : 2);
    unsigned int cp = c & (0x7Fu >> n);
    ++s;
    for (int i = 1; i < n && *s; ++i) {
        cp = (cp << 6) | (static_cast<unsigned char>(*s) & 0x3Fu);
        ++s;
    }
    return cp;
}

} // namespace

Galley layout_text(ImFont* font, const std::string& text, float letter_spacing, float max_width, int max_rows,
                   bool wrap) {
    Galley out;
    if (!font || text.empty()) {
        out.height = font ? font->FontSize : 0.0f;
        return out;
    }

    const float line_h = font->FontSize;
    Row row;
    float pen = 0.0f;
    int rows = 1;

    const char* s = text.c_str();
    while (*s) {
        const unsigned int cp = next_cp(s);

        const ImFontGlyph* g = font->FindGlyph(static_cast<ImWchar>(cp));
        if (!g) continue;

        // Wrapping: start a new row when the next glyph would run past max_width.
        if (wrap && max_width > 0.0f && pen > 0.0f && pen + g->AdvanceX > max_width && rows < max_rows) {
            row.width = pen;
            out.width = std::max(out.width, pen);
            out.rows.push_back(std::move(row));
            row = Row{};
            pen = 0.0f;
            ++rows;
        }

        Glyph gl;
        gl.pos = ImVec2(pen + g->X0, g->Y0);
        gl.size = ImVec2(g->X1 - g->X0, g->Y1 - g->Y0);
        gl.uv0 = ImVec2(g->U0, g->V0);
        gl.uv1 = ImVec2(g->U1, g->V1);
        gl.advance = g->AdvanceX + letter_spacing;
        gl.cp = cp;
        if (gl.size.x > 0.0f && gl.size.y > 0.0f) row.glyphs.push_back(gl);
        pen += g->AdvanceX + letter_spacing;
    }

    row.width = pen;
    out.width = std::max(out.width, pen);
    out.rows.push_back(std::move(row));
    out.height = line_h * static_cast<float>(out.rows.size());
    return out;
}

float text_width(ImFont* font, const std::string& text, float letter_spacing) {
    if (!font) return 0.0f;
    float w = 0.0f;
    const char* s = text.c_str();
    while (*s) {
        const unsigned int cp = next_cp(s);
        if (const ImFontGlyph* g = font->FindGlyph(static_cast<ImWchar>(cp))) w += g->AdvanceX + letter_spacing;
    }
    return w;
}

void paint_galley(ImDrawList* dl, const Galley& g, ImVec2 at, ImU32 color) {
    if (!dl) return;
    dl->PushTextureID(ImGui::GetIO().Fonts->TexID);
    for (size_t r = 0; r < g.rows.size(); ++r) {
        const float dy = static_cast<float>(r) * (g.height / static_cast<float>(std::max<size_t>(1, g.rows.size())));
        for (const Glyph& gl : g.rows[r].glyphs) {
            dl->AddImage(ImGui::GetIO().Fonts->TexID, ImVec2(at.x + gl.pos.x, at.y + gl.pos.y + dy),
                         ImVec2(at.x + gl.pos.x + gl.size.x, at.y + gl.pos.y + dy + gl.size.y), gl.uv0, gl.uv1,
                         color);
        }
    }
    dl->PopTextureID();
}

void paint_galley_scaled(ImDrawList* dl, const Galley& g, ImVec2 at, ImU32 color, float scale, ImVec2 centre) {
    if (!dl) return;
    dl->PushTextureID(ImGui::GetIO().Fonts->TexID);
    for (size_t r = 0; r < g.rows.size(); ++r) {
        const float dy = static_cast<float>(r) * (g.height / static_cast<float>(std::max<size_t>(1, g.rows.size())));
        for (const Glyph& gl : g.rows[r].glyphs) {
            ImVec2 a(at.x + gl.pos.x, at.y + gl.pos.y + dy);
            ImVec2 b(a.x + gl.size.x, a.y + gl.size.y);
            if (scale != 1.0f) {
                a = ImVec2(centre.x + (a.x - centre.x) * scale, centre.y + (a.y - centre.y) * scale);
                b = ImVec2(centre.x + (b.x - centre.x) * scale, centre.y + (b.y - centre.y) * scale);
            }
            dl->AddImage(ImGui::GetIO().Fonts->TexID, a, b, gl.uv0, gl.uv1, color);
        }
    }
    dl->PopTextureID();
}

} // namespace lv
