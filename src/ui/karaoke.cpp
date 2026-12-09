#include "ui/karaoke.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "style/color.hpp"
#include "style/motion.hpp"

namespace lv {
namespace {

// The extension's clock offsets (src/ui/karaoke.rs:96-125).
constexpr double RICHSYNC_OFFSET = 0.150;
constexpr double LINE_OFFSET = 0.115;
constexpr double ENDING_THRESHOLD = 0.5;
constexpr double TIME_JUMP = 0.5;
// The swipe: `blyrics-swipe-lead-ratio`, `-duration-ratio`, and its ramp.
constexpr double SWIPE_LEAD = 0.1;
constexpr double SWIPE_DURATION = 1.6;
constexpr std::pair<float, float> SWIPE_START{-0.2f, 1.4f};
constexpr std::pair<float, float> SWIPE_END{-0.1f, 1.5f};
constexpr double GLOW_RATIO = 1.2;
constexpr double GLOW_MIN = 1.2;
constexpr double FADE_OUT = 0.5;
constexpr float LETTER_WAVE_CREST = 0.4f;
constexpr double LONG_WORD = 1.5;

float lerp(float a, float b, float t) { return a + (b - a) * t; }

// planLetterWave on the default swipe ramp: (delay, duration) per letter (karaoke.rs:2549).
std::vector<std::pair<double, double>> letter_waves(size_t n, double d, double float_secs) {
    std::vector<std::pair<double, double>> out;
    out.reserve(n);
    const double sd = d * SWIPE_DURATION;
    const double lead = d * SWIPE_LEAD;
    const double rise = float_secs * LETTER_WAVE_CREST;
    for (size_t i = 0; i < n; ++i) {
        if (sd <= 0.0) { out.emplace_back(0.0, float_secs); continue; }
        const double sf = SWIPE_START.first, st = SWIPE_START.second;
        const double ef = SWIPE_END.first, et = SWIPE_END.second;
        const double begin = std::clamp(sd * (static_cast<double>(i) / static_cast<double>(n) - ef) / (et - ef), 0.0, sd);
        const double finish = std::clamp(sd * (static_cast<double>(i + 1) / static_cast<double>(n) - sf) / (st - sf), 0.0, sd);
        const double dur = std::max(0.001, finish - begin);
        const double touched = begin - lead;
        const double lit = touched + dur;
        if (lit - rise > touched) out.emplace_back(touched, (lit - touched) / LETTER_WAVE_CREST);
        else out.emplace_back(lit - rise, float_secs);
    }
    return out;
}

// A letter's float this frame: (lift in em, scale) (karaoke.rs:2571).
std::pair<float, float> letter_float(double e, std::pair<double, double> wave, bool long_word, const LetterWave& lw) {
    const double p = (e - wave.first) / wave.second;
    if (p < 0.0) return {0.0f, lw.rest_scale};
    const float t = static_cast<float>(std::min(1.0, p));
    const float peak = long_word ? lw.emphasis : 1.0f;
    if (t < LETTER_WAVE_CREST) {
        const float k = ease_in_out(t / LETTER_WAVE_CREST);
        return {lw.crest * k, lerp(lw.rest_scale, peak, k)};
    }
    const float k = ease_out((t - LETTER_WAVE_CREST) / (1.0f - LETTER_WAVE_CREST));
    return {lerp(lw.crest, lw.settle, k), lerp(peak, 1.0f, k)};
}

// The group's sideways pop: (translateX in em, scaleX) (karaoke.rs:2588).
std::pair<float, float> wobble(double e, double secs) {
    if (!(e >= 0.0 && e < secs)) return {0.0f, 1.0f};
    const float p = EASE.at(static_cast<float>(e / secs));
    constexpr float peak_x = 0.05f, peak_s = 1.025f;
    if (p < 0.125f) {
        const float k = p / 0.125f;
        return {peak_x * k, lerp(1.0f, peak_s, k)};
    }
    if (p < 0.75f) {
        const float k = ease_in_out((p - 0.125f) / 0.625f);
        return {lerp(peak_x, 0.0f, k), lerp(peak_s, 1.0f, k)};
    }
    return {0.0f, 1.0f};
}

// What a word looks like this frame (karaoke.rs `WordLook`, :2413-2424, `word_look`, :2426).
struct WordLook {
    float opacity = 0.0f;
    float start = SWIPE_START.first;
    float end = SWIPE_END.first;
};

WordLook word_look(const Word& w, double t, const LyricStyle& s, const std::pair<float, float>& sweep_end,
                   double line_start, bool live) {
    WordLook none{0.0f, SWIPE_START.first, SWIPE_END.first};
    WordLook full{1.0f, SWIPE_START.second, SWIPE_END.second};
    if (!live) return none;

    // The whole line lights at once, whatever its words' timing.
    const double e = t - (s.fill == Fill::Line ? line_start : w.start);
    if (e < 0.0) return none;

    switch (s.fill) {
        case Fill::Line:
        case Fill::Word: {
            const double d = (s.fill == Fill::Word) ? 0.18 : static_cast<double>(std::max(0.01f, s.line_fade_secs));
            const float p = EASE.at(static_cast<float>(e / d));
            return WordLook{p, SWIPE_START.second, SWIPE_END.second};
        }
        case Fill::Sweep:
        default:
            break;
    }
    if (w.line_synced) {
        const float p = EASE.at(static_cast<float>(e / std::max(0.01f, s.line_fade_secs)));
        return WordLook{p, SWIPE_START.second, SWIPE_END.second};
    }
    const double d = std::max(0.0, w.dur);
    const double sd = d * std::max(0.01f, s.sweep_ratio);
    const float p = sd <= 0.0 ? 1.0f : static_cast<float>(std::clamp((e + d * std::max(0.0f, s.sweep_lead)) / sd, 0.0, 1.0));
    WordLook look;
    look.opacity = 1.0f;
    look.start = lerp(SWIPE_START.first, sweep_end.first, p);
    look.end = (s.sweep_soft && *s.sweep_soft > 0.0f)
                   ? look.start + *s.sweep_soft
                   : lerp(SWIPE_END.first, sweep_end.second, p);
    return look;
}

// A glyph quad with the lit gradient: 1 left of `xs`, 0 right of `xe` (karaoke.rs `push_quad`, :2687).
void push_gradient_quad(ImDrawList* dl, ImVec2 a, ImVec2 b, ImVec2 uv0, ImVec2 uv1, ImU32 col, float xs, float xe) {
    const float cuts[2] = {xs, xe};
    float x[4];
    int n = 0;
    x[n++] = a.x;
    for (float c : cuts) {
        if (c > a.x && c < b.x) x[n++] = c;
    }
    x[n++] = b.x;

    const auto alpha_at = [&](float px) {
        if (px <= xs) return 1.0f;
        if (px >= xe) return 0.0f;
        return 1.0f - (px - xs) / std::max(1e-6f, xe - xs);
    };
    // `col` is the fully lit colour; the vertices carry the gradient's alpha.
    const ImU32 r = (col & 0xFF), g = (col >> 8) & 0xFF, bl = (col >> 16) & 0xFF;
    const float base_a = static_cast<float>((col >> 24) & 0xFF);

    for (int i = 0; i + 1 < n; ++i) {
        const float x0 = x[i], x1 = x[i + 1];
        if (x1 - x0 <= 0.0f) continue;
        const float a0 = alpha_at(x0), a1 = alpha_at(x1);
        if (a0 <= 0.0f && a1 <= 0.0f) continue;

        const float u0 = uv0.x + (x0 - a.x) / std::max(1e-6f, b.x - a.x) * (uv1.x - uv0.x);
        const float u1 = uv0.x + (x1 - a.x) / std::max(1e-6f, b.x - a.x) * (uv1.x - uv0.x);
        const ImU32 c0 = IM_COL32(r, g, bl, static_cast<int>(base_a * a0));
        const ImU32 c1 = IM_COL32(r, g, bl, static_cast<int>(base_a * a1));

        dl->PrimReserve(6, 4);
        const unsigned int idx = dl->_VtxCurrentIdx;
        dl->PrimWriteIdx(static_cast<ImDrawIdx>(idx + 0));
        dl->PrimWriteIdx(static_cast<ImDrawIdx>(idx + 1));
        dl->PrimWriteIdx(static_cast<ImDrawIdx>(idx + 2));
        dl->PrimWriteIdx(static_cast<ImDrawIdx>(idx + 0));
        dl->PrimWriteIdx(static_cast<ImDrawIdx>(idx + 2));
        dl->PrimWriteIdx(static_cast<ImDrawIdx>(idx + 3));
        dl->PrimWriteVtx(ImVec2(x0, a.y), ImVec2(u0, uv0.y), c0);
        dl->PrimWriteVtx(ImVec2(x1, a.y), ImVec2(u1, uv0.y), c1);
        dl->PrimWriteVtx(ImVec2(x1, b.y), ImVec2(u1, uv1.y), c1);
        dl->PrimWriteVtx(ImVec2(x0, b.y), ImVec2(u0, uv1.y), c0);
    }
}

// A line's opacity and blur by distance from the active one (karaoke.rs `Cfg::look`).
std::pair<float, float> line_look(const LyricStyle& s, int distance, bool past, bool line_synced) {
    const std::vector<std::array<float, 2>>& table =
        past ? (line_synced && !s.past_line_synced.empty() ? s.past_line_synced : s.past)
             : (line_synced && !s.upcoming_line_synced.empty() ? s.upcoming_line_synced : s.upcoming);
    if (table.empty()) return {past ? 1.0f : 1.0f, 0.0f};
    const size_t i = std::min(static_cast<size_t>(std::max(0, distance)), table.size() - 1);
    return {table[i][0], table[i][1]};
}

} // namespace

void View::reset() {
    blocks_.clear();
    layout_key_ = 0;
    layout_width_ = 0.0f;
    content_h_ = 0.0f;
    pad_top_ = 0.0f;
    scroll_top_ = 0.0f;
    scroll_set_ = false;
    active_ = -1;
    last_active_ = -1;
    last_t_ = 0.0;
}

void View::relayout(const Frame& f, float width) {
    blocks_.clear();
    const LyricStyle& s = *f.style;

    float size = f.size_px.value_or(s.rem * (s.font_rem.empty() ? 3.0f : s.font_rem.front()[1]));
    if (f.size_px) size = *f.size_px;
    size = std::max(1.0f, std::round(size * f.scale));
    const float rem = s.rem * (size / std::max(1.0f, s.rem * (s.font_rem.empty() ? 3.0f : s.font_rem.front()[1])));
    const float padding = f.padding.value_or(rem * s.line_padding_rem);
    const float spacing = s.letter_spacing_em * size;
    const float line_h = size * s.line_height;

    float content_w = std::max(40.0f, width - (s.padding_inline[0] + s.padding_inline[1]) * (rem / 10.0f));

    float top = 0.0f;
    for (const Line& line : f.lyrics->lines) {
        Block b;
        b.start = line.start / 1000.0;
        b.dur = line.dur / 1000.0;
        b.instrumental = line.instrumental;
        b.top = top;
        b.text = line.text;

        if (line.instrumental) {
            b.height = size * 1.2f + padding;
        } else {
            // Words from the parts when the line is word-timed, else its text as one word.
            std::vector<Word> words;
            const bool timed = !line.parts.empty();
            if (timed) {
                for (const Part& p : line.parts) {
                    Word w;
                    w.start = p.start / 1000.0;
                    w.dur = p.dur / 1000.0;
                    w.text = p.text;
                    w.bg = p.bg;
                    w.line_synced = p.dur == 0;
                    if (w.text.find_first_not_of(" \t\n\r") == std::string::npos) continue;
                    w.galley = layout_text(f.font, w.text, spacing, 0.0f, 1, false);
                    w.w = w.galley.width;
                    w.h = w.galley.height;
                    words.push_back(std::move(w));
                }
            } else {
                Word w;
                w.start = line.start / 1000.0;
                w.dur = line.dur / 1000.0;
                w.text = line.text;
                w.line_synced = true;
                w.galley = layout_text(f.font, w.text, spacing, content_w, 8, true);
                w.w = w.galley.width;
                w.h = w.galley.height;
                words.push_back(std::move(w));
            }

            // Flow the words into rows, centred.
            const float gap = s.word_gap_em * size;
            float pen = 0.0f, row_y = 0.0f, row_h = size;
            std::vector<float> row_widths;
            std::vector<size_t> row_start;
            float row_w = 0.0f;
            row_start.push_back(0);
            for (size_t i = 0; i < words.size(); ++i) {
                const float adv = words[i].w + (i > 0 ? gap : 0.0f);
                if (pen > 0.0f && pen + adv > content_w) {
                    row_widths.push_back(pen);
                    row_start.push_back(i);
                    pen = 0.0f;
                    row_h += line_h;
                }
                pen += adv;
            }
            row_widths.push_back(pen);
            if (row_widths.size() > 1) row_h += line_h;
            const float block_h = std::max(line_h, row_h);
            b.height = block_h + padding * 2.0f;

            // Place them: each row centred in the content width.
            size_t row = 0;
            pen = 0.0f;
            row_y = (block_h - static_cast<float>(row_widths.size()) * line_h) * 0.5f;
            for (size_t i = 0; i < words.size(); ++i) {
                if (row + 1 < row_start.size() && i >= row_start[row + 1]) {
                    row++;
                    pen = 0.0f;
                    row_y += line_h;
                }
                const float x = (content_w - row_widths[row]) * 0.5f + pen;
                words[i].x = x;
                words[i].y = row_y + (line_h - words[i].h) * 0.5f;
                pen += words[i].w + gap;
            }
            b.words = std::move(words);
        }

        top += b.height;
        blocks_.push_back(std::move(b));
    }
    content_h_ = top;
    pad_top_ = 0.0f;
    layout_key_ = f.key;
    layout_width_ = width;
}

Out View::show(ImDrawList* dl, Rect rect, const Frame& f) {
    Out out;
    const LyricStyle& s = *f.style;

    const float width = rect.GetWidth();
    if (blocks_.empty() || layout_key_ != f.key || std::fabs(layout_width_ - width) > 0.5f) {
        relayout(f, width);
        scroll_set_ = false;
    }
    if (blocks_.empty()) return out;

    const bool richsync = f.lyrics->sync == Sync::Word;
    const double t = f.t + (richsync ? RICHSYNC_OFFSET : LINE_OFFSET);
    const bool jumped = std::fabs(t - last_t_) > TIME_JUMP;
    last_t_ = t;

    // Selection: the line being sung (karaoke.rs:1432-1457).
    const double early = f.playing ? 2.0 : 0.0;
    int active = -1;
    for (size_t i = 0; i < blocks_.size(); ++i) {
        const Block& b = blocks_[i];
        double next = std::numeric_limits<double>::infinity();
        for (size_t k = i + 1; k < blocks_.size(); ++k) { next = blocks_[k].start; break; }
        const double end = std::max<double>(next, b.start + static_cast<double>(b.dur) + 0.05);
        if (t + early >= b.start && t < end) { active = static_cast<int>(i); break; }
    }
    active_ = active;
    if (active >= 0 && blocks_[static_cast<size_t>(active)].height > rect.GetHeight()) out.active_h = blocks_[static_cast<size_t>(active)].height;

    // Scroll: the current line's top, eased (karaoke.rs's scroll_secs / scroll_ease).
    const double scroll_time = t + s.scroll_offset;
    int target = 0;
    for (size_t i = 0; i < blocks_.size(); ++i) {
        if (scroll_time >= blocks_[i].start) target = static_cast<int>(i);
    }
    if (jumped || !scroll_set_) {
        scroll_top_ = line_top(target) - rect.GetHeight() * f.anchor.value_or(s.anchor);
        scroll_set_ = true;
        scroll_from_ = scroll_top_;
        scroll_anim_at_ = f.now;
    }
    const double target_top = line_top(target) - rect.GetHeight() * f.anchor.value_or(s.anchor);
    const double elapsed = f.now - scroll_anim_at_;
    const float k = EASE_OUT.at(static_cast<float>(std::clamp(elapsed / std::max(0.01, static_cast<double>(s.scroll_secs)), 0.0, 1.0)));
    scroll_top_ = lerp(scroll_from_, static_cast<float>(target_top), k);
    const float max_scroll = std::max(0.0f, content_h_ - rect.GetHeight());
    scroll_top_ = std::clamp(scroll_top_, 0.0f, max_scroll);

    if (k < 1.0f) out.animating = true;
    if (f.playing) out.animating = true;

    // Paint.
    dl->PushClipRect(rect.Min, rect.Max, true);
    const Color32 accent = f.accent;
    const float spacing = s.letter_spacing_em * std::max(1.0f, s.rem * (s.font_rem.empty() ? 3.0f : s.font_rem.front()[1]) * f.scale);

    for (size_t i = 0; i < blocks_.size(); ++i) {
        const Block& b = blocks_[i];
        const float y = rect.Min.y + line_top(static_cast<int>(i)) - scroll_top_;
        if (y > rect.Max.y + b.height || y + b.height < rect.Min.y) continue;

        const bool is_active = static_cast<int>(i) == active;
        // Lines grow from rest_scale to active_scale as they start (karaoke.rs scale_secs).
        const double since = t - b.start;
        const float sk = EASE.at(static_cast<float>(std::clamp(since / std::max(0.001, static_cast<double>(s.scale_secs)), 0.0, 1.0)));
        const float line_scale = is_active ? lerp(s.rest_scale, s.active_scale, sk) : s.rest_scale;
        const ImVec2 line_c(rect.GetCenter().x, y + b.height * 0.5f);
        const int distance = active < 0 ? 0 : std::abs(static_cast<int>(i) - active);
        auto [opacity, blur] = line_look(s, distance, static_cast<int>(i) < active, !richsync);
        (void)blur;
        if (is_active) opacity = 1.0f;

        if (b.instrumental) {
            // The break: Better Lyrics' note, filling with the break's progress.
            const double p = std::clamp((scroll_time - b.start) / std::max(1.0, static_cast<double>(b.dur)), 0.0, 1.0);
            const Color32 c = with_alpha(paint(s.sung_color, accent), s.dim_alpha + (1.0f - s.dim_alpha) * static_cast<float>(p));
            const std::string note = "\u266a";
            Galley g = layout_text(f.font, note, 0.0f, 0.0f, 1, false);
            paint_galley(dl, g, ImVec2(rect.GetCenter().x - g.width * 0.5f, y + (b.height - g.height) * 0.5f), c.to_u32());
            continue;
        }

        for (const Word& w : b.words) {
            const ImVec2 at(rect.Min.x + w.x, y + w.y);
            const Color32 dim = with_alpha(paint(s.sung_color, accent), s.dim_alpha * opacity);
            paint_galley(dl, w.galley, at, dim.to_u32());

            if (!is_active) continue;

            const WordLook look = word_look(w, t, s, {s.sweep_end ? (*s.sweep_end)[0] : SWIPE_END.first,
                                                       s.sweep_end ? (*s.sweep_end)[1] : SWIPE_END.second},
                                            static_cast<double>(b.start), true);
            if (look.opacity <= 0.0f) continue;

            const Color32 lit = with_alpha(paint(s.sung_color, accent), s.active_alpha * opacity * look.opacity);
            const bool by_letter = f.letter_wave && s.letter_wave.on && !w.line_synced;
            const size_t letters = w.galley.rows.empty() ? 1 : w.galley.rows[0].glyphs.size();
            const auto waves = by_letter ? letter_waves(letters, std::max(0.0, w.dur), s.letter_wave.secs) : std::vector<std::pair<double, double>>{};
            const bool long_word = w.dur > LONG_WORD;
            const double e = t - w.start;

            dl->PushTextureID(ImGui::GetIO().Fonts->TexID);
            size_t idx = 0;
            for (const Row& row : w.galley.rows) {
                for (const Glyph& gl : row.glyphs) {
                    ImVec2 a(at.x + gl.pos.x, at.y + gl.pos.y);
                    ImVec2 bb(a.x + gl.size.x, a.y + gl.size.y);

                    if (by_letter && idx < waves.size()) {
                        auto [lift, sc] = letter_float(e, waves[idx], long_word, s.letter_wave);
                        const ImVec2 c(a.x + gl.size.x * 0.5f, a.y + gl.size.y * 0.5f);
                        a = ImVec2(c.x + (a.x - c.x) * sc, c.y + (a.y - c.y) * sc - lift * gl.size.y);
                        bb = ImVec2(c.x + (bb.x - c.x) * sc, c.y + (bb.y - c.y) * sc - lift * gl.size.y);
                    }
                    // The line's own scale, about its centre, applied last (karaoke.rs `xf`).
                    if (line_scale != 1.0f) {
                        a = ImVec2(line_c.x + (a.x - line_c.x) * line_scale, line_c.y + (a.y - line_c.y) * line_scale);
                        bb = ImVec2(line_c.x + (bb.x - line_c.x) * line_scale, line_c.y + (bb.y - line_c.y) * line_scale);
                    }
                    if (s.wobble && !by_letter && e >= 0.0) {
                        auto [tx, sx] = wobble(e, s.wobble_secs);
                        const float cx = a.x + gl.size.x * 0.5f;
                        a.x = cx + (a.x - cx) * sx + tx * gl.size.y;
                        bb.x = cx + (bb.x - cx) * sx + tx * gl.size.y;
                    }
                    float xs, xe;
                    if (by_letter) {
                        // Index space: X = letter + (x - left) / width (karaoke.rs lit_gradient).
                        const float n = static_cast<float>(std::max<size_t>(1, letters));
                        const float i_ = static_cast<float>(idx);
                        const float wpx = std::max(1e-6f, bb.x - a.x);
                        xs = a.x + (look.start * n - i_) * wpx;
                        xe = a.x + (look.end * n - i_) * wpx;
                    } else {
                        // One gradient across the word's whole box: a smooth wipe.
                        const float wx0 = at.x + w.x * line_scale;
                        const float wx1 = wx0 + w.w * line_scale;
                        xs = wx0 + (wx1 - wx0) * look.start;
                        xe = wx0 + (wx1 - wx0) * look.end;
                    }
                    push_gradient_quad(dl, a, bb, gl.uv0, gl.uv1, lit.to_u32(), xs, xe);
                    ++idx;
                }
            }
            dl->PopTextureID();
        }
    }
    dl->PopClipRect();
    return out;
}

} // namespace lv
