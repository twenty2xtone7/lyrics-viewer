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
    // `drop-shadow` radius in px, and the alpha of this word's glow colour.
    float glow = 0.0f;
    float glow_alpha = 0.5f;
};

// `drop-shadow` radius: from -> 0 with `ease`, then gone (karaoke.rs:2513-2518).
float glow_radius(double e, double dur, float from, const Bezier& ease) {
    if (e < 0.0 || e >= dur) return 0.0f;
    return from * (1.0f - ease.at(static_cast<float>(e / dur)));
}

// A glow colour this faint renders nothing and is skipped (karaoke.rs:268).
constexpr float GLOW_INVISIBLE = 0.02f;

WordLook word_look(const Word& w, double t, const LyricStyle& s, const std::pair<float, float>& sweep_end,
                   double line_start, bool live, float rem) {
    const float glow_alpha = w.long_word ? s.long_glow_alpha : s.glow_alpha;
    WordLook none{0.0f, SWIPE_START.first, SWIPE_END.first, 0.0f, glow_alpha};
    WordLook full{1.0f, SWIPE_START.second, SWIPE_END.second, 0.0f, glow_alpha};
    if (!live) return none;
    const Bezier glow_ease = s.glow_ease ? Bezier{(*s.glow_ease)[0], (*s.glow_ease)[1], (*s.glow_ease)[2], (*s.glow_ease)[3]}
                                        : EASE;
    const float glow_rem = glow_alpha < GLOW_INVISIBLE ? 0.0f : s.glow_rem * rem;

    // The whole line lights at once, whatever its words' timing.
    const double e = t - (s.fill == Fill::Line ? line_start : w.start);
    if (e < 0.0) return none;

    switch (s.fill) {
        case Fill::Line:
        case Fill::Word: {
            const double d = (s.fill == Fill::Word) ? 0.18 : static_cast<double>(std::max(0.01f, s.line_fade_secs));
            const float p = EASE.at(static_cast<float>(e / d));
            return WordLook{p, SWIPE_START.second, SWIPE_END.second,
                            glow_radius(e, s.glow_min_secs, glow_rem, glow_ease), glow_alpha};
        }
        case Fill::Sweep:
        default:
            break;
    }
    if (w.line_synced) {
        const float p = EASE.at(static_cast<float>(e / std::max(0.01f, s.line_fade_secs)));
        return WordLook{p, SWIPE_START.second, SWIPE_END.second,
                        glow_radius(e, s.glow_min_secs, glow_rem, glow_ease), glow_alpha};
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
    look.glow = glow_radius(e, std::max(d * s.glow_ratio, static_cast<double>(s.glow_min_secs)), glow_rem, glow_ease);
    look.glow_alpha = glow_alpha;
    return look;
}

// A glyph quad with the lit gradient: 1 left of `xs`, 0 right of `xe` (karaoke.rs `push_quad`, :2687).

// The lit copy's `drop-shadow`: the Rust blurs the line's glyph mask into a texture with
// sigma = radius / 2 and tints it (`Glow::blurred_line`, karaoke.rs:1361-1370, :1930).
// Here the same Gaussian is applied in the draw list: each glyph quad is stamped on rings
// of sigma-spaced offsets with normal weights, which is the same convolution sampled.
void paint_glow(ImDrawList* dl, const Galley& g, ImVec2 at, ImU32 color, float radius, float alpha,
                float line_scale, ImVec2 line_c) {
    if (radius <= 0.5f || alpha <= 0.002f) return;
    const float sigma = radius * 0.5f;
    struct Tap { float dx, dy, w; };
    static const std::vector<Tap> taps = [] {
        std::vector<Tap> t{{0.0f, 0.0f, 0.159f}};
        const int rings[] = {6, 10, 14};
        const float z[] = {0.8f, 1.6f, 2.4f};
        const float rw[] = {0.30f, 0.12f, 0.028f};
        for (int r = 0; r < 3; ++r) {
            for (int k = 0; k < rings[r]; ++k) {
                const float a = 6.2831853f * static_cast<float>(k) / static_cast<float>(rings[r]) + 0.4f * static_cast<float>(r);
                t.push_back({std::cos(a) * z[r], std::sin(a) * z[r], rw[r] / static_cast<float>(rings[r])});
            }
        }
        return t;
    }();

    dl->PushTextureID(ImGui::GetIO().Fonts->TexID);
    for (const Row& row : g.rows) {
        for (const Glyph& gl : row.glyphs) {
            ImVec2 a(at.x + gl.pos.x, at.y + gl.pos.y);
            ImVec2 b(a.x + gl.size.x, a.y + gl.size.y);
            if (line_scale != 1.0f) {
                a = ImVec2(line_c.x + (a.x - line_c.x) * line_scale, line_c.y + (a.y - line_c.y) * line_scale);
                b = ImVec2(line_c.x + (b.x - line_c.x) * line_scale, line_c.y + (b.y - line_c.y) * line_scale);
            }
            const ImU32 base = (color & 0x00FFFFFFu);
            for (const Tap& tp : taps) {
                const float al = alpha * tp.w;
                const int ia = static_cast<int>(std::lround(std::min(1.0f, al) * 255.0f));
                if (ia <= 0) continue;
                const ImU32 col = base | (static_cast<ImU32>(ia) << 24);
                const ImVec2 o(tp.dx * sigma, tp.dy * sigma);
                dl->AddImage(ImGui::GetIO().Fonts->TexID, ImVec2(a.x + o.x, a.y + o.y), ImVec2(b.x + o.x, b.y + o.y),
                             gl.uv0, gl.uv1, col);
            }
        }
    }
    dl->PopTextureID();
}

// A glyph quad with the lit gradient.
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

// Whether a line sits on the side the scroll is coming from (karaoke.rs:2206).
bool is_above(long rel, float delta) {
    const bool up = delta < 0.0f;
    return (rel < 0 && !up) || (rel > 0 && up);
}

// A theme's `scroll_curve`: seconds for a line `rel` lines from the sung one (karaoke.rs:2212).
double curve_duration(long rel, float delta, const std::array<float, 5>& c) {
    const double i = static_cast<double>(std::labs(rel));
    const double log = std::log(i + 1.0);
    const double ms = is_above(rel, delta) ? static_cast<double>(c[0]) + log * static_cast<double>(c[1])
                                           : static_cast<double>(c[2]) + log * static_cast<double>(c[3]) + i * static_cast<double>(c[4]);
    return ms / 1000.0;
}

// The extension's own ramp when a theme names no curve (karaoke.rs:2218).
double scroll_duration(long rel, float delta) {
    const bool above = is_above(rel, delta);
    const double i = static_cast<double>(std::labs(rel));
    if (above) return (750.0 + std::min(i, 6.0) * 20.0) / 1000.0;
    return (750.0 + std::log(i + 2.0) * 80.0 + (i + 1.0) * 20.0) / 1000.0;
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

// Exposed for tests: the glow radius this word gets at `t`.
float word_glow(const Word& w, double t, const LyricStyle& s, float rem) {
    const std::pair<float, float> sweep_end =
        s.sweep_end ? std::pair<float, float>{(*s.sweep_end)[0], (*s.sweep_end)[1]}
                    : std::pair<float, float>{SWIPE_START.second, SWIPE_END.second};
    return word_look(w, t, s, sweep_end, 0.0, true, rem).glow;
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
    rem_ = rem;

    // The lyrics block starts at the inline padding and runs left to right; the original
    // never centres a row (karaoke.rs:401, `text-align: left`).
    const float pad_l = s.padding_inline[0] * (rem / 10.0f);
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
            // A space is its own part in TTML (`p` children), and the original keeps it as a
            // token: `space_w` is added before the next word (karaoke.rs:619-660, :741).
            const float space_w = std::max(f.font->GetCharAdvance(' '), size * 0.25f) + s.word_gap_em * size;
            bool pending_space = false;
            const auto u8_len = [](const std::string& t) {
                size_t c = 0;
                for (unsigned char ch : t) if ((ch & 0xC0) != 0x80) ++c;
                return std::max<size_t>(1, c);
            };
            const auto u8_at = [](const std::string& t, size_t bytes) {
                size_t c = 0;
                for (size_t i = 0; i < bytes && i < t.size(); ++i)
                    if ((static_cast<unsigned char>(t[i]) & 0xC0) != 0x80) ++c;
                return c;
            };
            if (timed) {
                // `splitPartIntoTokens`: every part is split into whitespace and non-space
                // runs, the part's time pro-rated by characters (karaoke.rs:619-660).
                for (const Part& p : line.parts) {
                    const size_t n = u8_len(p.text);
                    const double base = p.start / 1000.0, span = p.dur / 1000.0;
                    for (size_t i = 0; i < p.text.size();) {
                        const bool ws = p.text[i] == ' ' || p.text[i] == '\t' || p.text[i] == '\n' || p.text[i] == '\r';
                        size_t j = i;
                        while (j < p.text.size()) {
                            const char c = p.text[j];
                            const bool w2 = c == ' ' || c == '\t' || c == '\n' || c == '\r';
                            if (w2 != ws) break;
                            ++j;
                        }
                        const size_t c0 = u8_at(p.text, i), c1 = u8_at(p.text, j);
                        const std::string run = p.text.substr(i, j - i);
                        i = j;
                        if (ws) {
                            pending_space = pending_space || !words.empty();
                            continue;
                        }
                        Word w;
                        w.start = base + span * (static_cast<double>(c0) / static_cast<double>(n));
                        w.dur = span * (static_cast<double>(c1 - c0) / static_cast<double>(n));
                        w.text = run;
                        w.bg = p.bg;
                        w.line_synced = p.dur == 0;
                        w.long_word = w.dur > LONG_WORD;
                        w.space_before = pending_space;
                        pending_space = false;
                        w.galley = layout_text(f.font, w.text, spacing, 0.0f, 1, false);
                        w.w = w.galley.width;
                        w.h = w.galley.height;
                        words.push_back(std::move(w));
                    }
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
            const float gap = 0.0f;  // folded into space_w above
            float pen = 0.0f, row_y = 0.0f, row_h = size;
            std::vector<float> row_widths;
            std::vector<size_t> row_start;
            float row_w = 0.0f;
            row_start.push_back(0);
            for (size_t i = 0; i < words.size(); ++i) {
                const bool first_of_row = (row_start.back() == i);
                const float sp = (first_of_row || !words[i].space_before) ? 0.0f : space_w;
                const float adv = words[i].w + sp + gap;
                if (pen > 0.0f && pen + adv > content_w) {
                    row_widths.push_back(pen);
                    row_start.push_back(i);
                    pen = 0.0f;
                    row_h += line_h;
                }
                pen += (row_start.back() == i) ? words[i].w : adv;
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
                const bool first_of_row = (row_start[row] == i);
                const float sp = (first_of_row || !words[i].space_before) ? 0.0f : space_w;
                const float x = pad_l + pen + sp;
                words[i].x = x;
                words[i].y = row_y + (line_h - words[i].h) * 0.5f;
                pen += words[i].w + sp + gap;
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
    // Paused (or just resumed) the wall clock runs on alone: only the song's time says it jumped.
    const double drift = (f.playing && last_playing_) ? t - last_t_ - (f.now - last_wall_) : t - last_t_;
    const bool jumped = std::fabs(drift) > TIME_JUMP || last_wall_ == 0.0;
    last_playing_ = f.playing;
    last_t_ = t;
    last_wall_ = f.now;

    const int lines_n = static_cast<int>(blocks_.size());
    if (states_.size() != blocks_.size()) states_.resize(blocks_.size());

    exit_secs_ = s.exit_fade ? std::max(0.01f, (*s.exit_fade)[0]) : FADE_OUT;
    exit_delay_ = s.exit_fade ? (*s.exit_fade)[1] : 0.0;

    // The line being sung, and the active run for the scroll (karaoke.rs:1432-1500).
    const double early = f.playing ? 2.0 : 0.0;
    std::vector<int> active;
    int active_real = -1;
    for (int i = 0; i < lines_n; ++i) {
        const Block& b = blocks_[static_cast<size_t>(i)];
        const double next = (i + 1 < lines_n) ? blocks_[static_cast<size_t>(i + 1)].start : std::numeric_limits<double>::infinity();
        const double end = std::max<double>(next, b.start + b.dur + 0.05);
        LineState& st = states_[static_cast<size_t>(i)];
        const bool selected = t + early >= b.start && t < end;
        if (selected && !st.selected) {
            st.selected = true;
            st.exit.reset();
        } else if (!selected && st.selected) {
            st.selected = false;
            const double stale = end + FADE_OUT + 0.05;
            st.exit = ((f.playing || jumped) && t <= stale) ? std::optional<double>(f.now) : std::nullopt;
            st.exit_t = t;
        } else if (!selected && jumped) {
            st.exit.reset();
        }
        if (st.exit && f.now - *st.exit > std::max(exit_secs_ + exit_delay_, static_cast<double>(s.scale_secs))) {
            st.exit.reset();
        }
        if (st.exit) out.animating = true;
        if (selected && active_real < 0) active_real = i;
    }

    // The lines the scroll follows: those inside `early_scroll` of the scroll time, the
    // way `tickView` collects them (karaoke.rs:1483-1492). Not just the one being sung —
    // between lines the next one is already here, so the view never falls back to the top.
    const double scroll_time = t + s.scroll_offset;
    active.clear();
    for (int i = 0; i < lines_n; ++i) {
        const Block& b = blocks_[static_cast<size_t>(i)];
        const double next = (i + 1 < lines_n) ? blocks_[static_cast<size_t>(i + 1)].start
                                              : std::numeric_limits<double>::infinity();
        if (scroll_time >= b.start - s.early_scroll && (scroll_time < next || scroll_time < b.start + b.dur)) {
            active.push_back(i);
        }
    }
    if (active.empty()) active.push_back(0);

    // A lyric only scrolls when the sung line changes, or on a seek (karaoke.rs:1478-1500).
    bool new_lyric = jumped;
    for (int i : active) {
        if (scroll_time >= blocks_[static_cast<size_t>(i)].start &&
            std::find(last_scroll_.begin(), last_scroll_.end(), i) == last_scroll_.end()) {
            new_lyric = true;
        }
    }
    bool left_user_scroll = false;
    (void)left_user_scroll;

    active_ = active_real;

    // Scroll target: `computeActiveLinesScrollTop` (karaoke.rs:1551-1589).
    const int last = active.back();
    const float view_h = rect.GetHeight();
    const float offset = view_h * f.anchor.value_or(s.anchor);
    const auto pos_of = [&](int i) { return static_cast<float>(blocks_[static_cast<size_t>(i)].top); };
    const auto h_of = [&](int i) { return blocks_[static_cast<size_t>(i)].height; };

    // Only the lines still being sung count: the last `ENDING_THRESHOLD` of the last one
    // is the hand-over to the next.
    std::vector<int> sung;
    for (size_t k = 0; k < active.size(); ++k) {
        const int i = active[k];
        const Block& b = blocks_[static_cast<size_t>(i)];
        if (scroll_time < b.start + b.dur - ENDING_THRESHOLD || k == active.size() - 1) sung.push_back(i);
    }
    if (sung.empty()) sung = active;

    int anchor_line = sung.back();
    for (auto it = sung.rbegin(); it != sung.rend(); ++it) {
        const Block& b = blocks_[static_cast<size_t>(*it)];
        if (b.start <= scroll_time && scroll_time < b.start + b.dur) { anchor_line = *it; break; }
    }
    if (!(blocks_[static_cast<size_t>(anchor_line)].start <= scroll_time)) {
        anchor_line = sung.front();
        for (auto it = sung.rbegin(); it != sung.rend(); ++it) {
            if (blocks_[static_cast<size_t>(*it)].start <= scroll_time) { anchor_line = *it; break; }
        }
    }

    float centre = 0.0f;
    for (int i : sung) centre += pos_of(i) + h_of(i) / 2.0f;
    centre /= static_cast<float>(sung.size());

    float top = centre - offset;
    top = std::max(top, pos_of(last) + h_of(last) - view_h);
    top = std::min(top, pos_of(last));
    top = std::min(top, pos_of(sung.front()));
    top = std::max(top, pos_of(anchor_line) + h_of(anchor_line) - view_h);
    top = std::min(top, pos_of(anchor_line));
    const float max_scroll = std::max(0.0f, content_h_ - view_h);
    top = std::clamp(top, 0.0f, max_scroll);

    if (!scroll_set_) {
        scroll_top_ = top;
        scroll_set_ = true;
        last_scroll_ = active;
    } else if (new_lyric) {
        // Jump to the new place; every line eases from where it was (karaoke.rs:1593-1597).
        // `last_scroll` is recorded here and nowhere else: a line that entered the active
        // window early must still count as new when it starts, or nothing ever scrolls.
        if (std::fabs(top - scroll_top_) > 2.0f) {
            scrolls_.push_back(ScrollAnim{f.now, top - scroll_top_, static_cast<size_t>(last)});
            scroll_top_ = top;
        }
        last_scroll_ = active;
    }

    // Scroll animations: per line, eased from where it was (karaoke.rs:1639-1645).
    scrolls_.erase(std::remove_if(scrolls_.begin(), scrolls_.end(),
                                  [&](const ScrollAnim& a) { return f.now - a.start >= 2.0; }),
                   scrolls_.end());
    out.animating |= !scrolls_.empty();
    if (f.playing) out.animating = true;

    // Paint. Every line sits at its place plus the scroll animations' eased offset
    // (karaoke.rs:1669-1692).
    last_y_.assign(blocks_.size(), 0.0f);
    last_lit_.assign(blocks_.size(), 0.0f);
    dl->PushClipRect(rect.Min, rect.Max, true);
    const Color32 accent = f.accent;
    const float origin_y = rect.Min.y - scroll_top_ + pad_top_;
    const Bezier scroll_ease{s.scroll_ease[0], s.scroll_ease[1], s.scroll_ease[2], s.scroll_ease[3]};

    for (size_t i = 0; i < blocks_.size(); ++i) {
        const Block& b = blocks_[i];
        float dy = 0.0f;
        for (const ScrollAnim& a : scrolls_) {
            const long rel = static_cast<long>(i) - static_cast<long>(a.active);
            const double d = s.scroll_curve ? curve_duration(rel, a.delta, *s.scroll_curve)
                                            : scroll_duration(rel, a.delta) + s.scroll_secs - 0.75;
            const float p = static_cast<float>(std::clamp((f.now - a.start) / std::max(0.01, d), 0.0, 1.0));
            dy += a.delta * (1.0f - scroll_ease.at(p));
        }
        const float y = origin_y + b.top + dy;
        if (y > rect.Max.y + 40.0f || y + b.height < rect.Min.y - 40.0f) continue;

        const bool is_active = static_cast<int>(i) == active_;
        const LineState& st = states_[i];

        // Line scale: rest_scale at rest, active_scale while sung — entering at its start
        // with `scale_ease`, and leaving from active_scale back to rest with
        // `scale_exit_ease` over the same `scale_secs` (karaoke.rs:1834-1849).
        const Bezier scale_ease = s.scale_ease ? Bezier{(*s.scale_ease)[0], (*s.scale_ease)[1],
                                                       (*s.scale_ease)[2], (*s.scale_ease)[3]}
                                               : EASE;
        const Bezier scale_exit_ease =
            s.scale_exit_ease ? Bezier{(*s.scale_exit_ease)[0], (*s.scale_exit_ease)[1],
                                       (*s.scale_exit_ease)[2], (*s.scale_exit_ease)[3]}
                              : scale_ease;
        float line_scale = s.rest_scale;
        if (st.selected && t >= b.start) {
            const float k = scale_ease.at(static_cast<float>((t - b.start) / std::max(0.001, static_cast<double>(s.scale_secs))));
            line_scale = lerp(s.rest_scale, s.active_scale, k);
            if (t < b.start + static_cast<double>(s.scale_secs)) out.animating = true;
        } else if (st.exit) {
            const float k = scale_exit_ease.at(static_cast<float>((f.now - *st.exit) / std::max(0.001, static_cast<double>(s.scale_secs))));
            line_scale = lerp(s.active_scale, s.rest_scale, k);
            if (f.now < *st.exit + static_cast<double>(s.scale_secs)) out.animating = true;
        }
        const ImVec2 line_c(rect.GetCenter().x, y + b.height * 0.5f);

        // The lit layer's own opacity: full while sung, then eased back to the theme's
        // resting alpha over `exit_fade` after the line ends (karaoke.rs:2430-2444).
        float lit_line = 0.0f;
        if (st.exit) {
            const float end_alpha = s.sung_fade ? (*s.sung_fade)[0] : 0.0f;
            const float p = static_cast<float>(std::clamp((f.now - *st.exit - exit_delay_) / exit_secs_, 0.0, 1.0));
            lit_line = lerp(1.0f, end_alpha, EASE.at(p));
        } else if (is_active) {
            lit_line = 1.0f;
        }

        last_y_[i] = y;
        last_lit_[i] = lit_line;
        // A click on a line jumps to it (karaoke.rs's per-line interact -> `seek`).
        if (f.click && !out.seek && !b.instrumental && f.click->x >= rect.Min.x && f.click->x <= rect.Max.x &&
            f.click->y >= y && f.click->y <= y + b.height) {
            out.seek = b.start;
        }

        if (b.instrumental) {
            // The break: Better Lyrics' note, filling with the break's progress.
            const double p = std::clamp((t - b.start) / std::max(1.0, b.dur), 0.0, 1.0);
            const Color32 c = with_alpha(paint(s.sung_color, accent), s.dim_alpha + (1.0f - s.dim_alpha) * static_cast<float>(p));
            Galley g = layout_text(f.font, "\u266a", 0.0f, 0.0f, 1, false);
            paint_galley(dl, g, ImVec2(rect.GetCenter().x - g.width * 0.5f, y + (b.height - g.height) * 0.5f), c.to_u32());
            continue;
        }

        // Three passes, in the original's order: every glow, then every resting copy, then
        // every lit copy (karaoke.rs paints one blurred line, then the dim layer, then the
        // lit one). Drawing per word instead let each word's halo sit over its neighbour's,
        // which shimmered as the sweep advanced.
        struct PaintWord {
            const Word* w;
            ImVec2 at;
            float lit, start, end, glow, glow_alpha;
        };
        std::vector<PaintWord> pw;
        pw.reserve(b.words.size());
        for (const Word& w : b.words) {
            PaintWord q{&w, ImVec2(rect.Min.x + w.x, y + w.y), 0.0f, SWIPE_START.second, SWIPE_END.second, 0.0f,
                        w.long_word ? s.long_glow_alpha : s.glow_alpha};
            const double e = t - w.start;
            if (st.exit) {
                // Words that had started when the line left keep their light, fading.
                if (st.exit_t < w.start) continue;
                q.lit = lit_line;
                // The glow runs out over its own tail instead of stopping with the line
                // (karaoke.rs:2438-2442).
                if (s.glow_fade_secs > 0.0f && q.glow_alpha >= GLOW_INVISIBLE) {
                    const double since = f.now - *st.exit;
                    const double gone = (st.exit_t - w.start) + since;
                    const double dur = std::min(std::max(w.dur * s.glow_ratio, static_cast<double>(s.glow_min_secs)),
                                                static_cast<double>(s.glow_fade_secs) + (st.exit_t - w.start));
                    const Bezier ge = s.glow_ease ? Bezier{(*s.glow_ease)[0], (*s.glow_ease)[1], (*s.glow_ease)[2], (*s.glow_ease)[3]} : EASE;
                    q.glow = glow_radius(gone, dur, s.glow_rem * rem_, ge);
                }
            } else if (is_active) {
                // The theme's sweep_end, else (SWIPE_START.1, SWIPE_END.1) = (1.4, 1.5):
                // the 0.1-word soft edge travels the whole word (karaoke.rs:456).
                const std::pair<float, float> sweep_end =
                    s.sweep_end ? std::pair<float, float>{(*s.sweep_end)[0], (*s.sweep_end)[1]}
                                : std::pair<float, float>{SWIPE_START.second, SWIPE_END.second};
                const WordLook look = word_look(w, t, s, sweep_end, b.start, true, rem_);
                q.lit = look.opacity;
                q.start = look.start;
                q.end = look.end;
                q.glow = look.glow;
                q.glow_alpha = look.glow_alpha;
                // Sung words settling to their resting alpha (karaoke.rs `word_look`'s `rest`).
                if (s.sung_fade && e > w.dur) {
                    const float pp = static_cast<float>(std::clamp((e - w.dur) / std::max(0.01f, (*s.sung_fade)[1]), 0.0, 1.0));
                    q.lit = lerp(q.lit, (*s.sung_fade)[0], EASE.at(pp));
                }
            } else {
                continue;
            }
            pw.push_back(q);
        }

        // 1. the glow of every lit word, under everything.
        const ImU32 glow_col = paint(s.glow_color, accent).to_u32();
        for (const PaintWord& q : pw) {
            if (q.lit > 0.001f && q.glow > 0.5f) {
                paint_glow(dl, q.w->galley, q.at, glow_col, q.glow, q.glow_alpha * q.lit, line_scale, line_c);
            }
        }
        // 2. the resting copy of every word, sung or not.
        {
            const Color32 dim = with_alpha(paint(s.sung_color, accent), s.dim_alpha);
            for (const Word& w : b.words)
                paint_galley_scaled(dl, w.galley, ImVec2(rect.Min.x + w.x, y + w.y), dim.to_u32(), line_scale, line_c);
        }
        // 3. the lit copy, as the sweep reaches each word.
        for (const PaintWord& q : pw) {
            if (q.lit <= 0.001f) continue;
            const Word& w = *q.w;
            const ImVec2 at = q.at;
            const float word_lit = q.lit, look_start = q.start, look_end = q.end;
            const double e = t - w.start;
            const Color32 lit = with_alpha(paint(s.sung_color, accent), s.active_alpha * word_lit);

            const bool exiting = st.exit.has_value();
            const bool by_letter = f.letter_wave && s.letter_wave.on && !w.line_synced && !exiting;
            const size_t letters = w.galley.rows.empty() ? 1 : w.galley.rows[0].glyphs.size();
            const auto waves = by_letter ? letter_waves(letters, std::max(0.0, w.dur), s.letter_wave.secs)
                                         : std::vector<std::pair<double, double>>{};
            const bool long_word = w.dur > LONG_WORD;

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
                    if (s.wobble && !by_letter && !exiting && e >= 0.0) {
                        auto [tx, sx] = wobble(e, s.wobble_secs);
                        const float cx = a.x + gl.size.x * 0.5f;
                        a.x = cx + (a.x - cx) * sx + tx * gl.size.y;
                        bb.x = cx + (bb.x - cx) * sx + tx * gl.size.y;
                    }
                    float xs, xe;
                    if (by_letter) {
                        const float n = static_cast<float>(std::max<size_t>(1, letters));
                        const float i_ = static_cast<float>(idx);
                        const float wpx = std::max(1e-6f, bb.x - a.x);
                        xs = a.x + (look_start * n - i_) * wpx;
                        xe = a.x + (look_end * n - i_) * wpx;
                    } else {
                        const float wx0 = at.x + w.x * line_scale;
                        const float wx1 = wx0 + w.w * line_scale;
                        xs = wx0 + (wx1 - wx0) * look_start;
                        xe = wx0 + (wx1 - wx0) * look_end;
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
