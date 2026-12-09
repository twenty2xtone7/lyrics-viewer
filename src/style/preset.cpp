#include "style/preset.hpp"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>

#include <nlohmann/json.hpp>

namespace lv {
using nlohmann::json;

namespace {

std::atomic<size_t> g_active{0};


AgentAlign agent_align_of(const std::string& s) {
    if (s == "same") return AgentAlign::Same;
    if (s == "only_v1_left") return AgentAlign::OnlyV1Left;
    return AgentAlign::Stock;
}
Weight weight_of(const std::string& s) {
    if (s == "light") return Weight::Light;
    if (s == "regular") return Weight::Regular;
    if (s == "medium") return Weight::Medium;
    if (s == "semibold") return Weight::Semibold;
    if (s == "extra_bold") return Weight::ExtraBold;
    return Weight::Bold;
}
Fill fill_of(const std::string& s) {
    if (s == "word") return Fill::Word;
    if (s == "line") return Fill::Line;
    return Fill::Sweep;
}
Instrumental instrumental_of(const std::string& s) {
    if (s == "dots") return Instrumental::Dots;
    if (s == "ring") return Instrumental::Ring;
    if (s == "glyph") return Instrumental::Glyph;
    if (s == "hidden") return Instrumental::Hidden;
    return Instrumental::Note;
}

Timing timing_of(const json& o, Timing d) {
    if (!o.is_object()) return d;
    d.frac = o.value("frac", d.frac);
    d.secs = o.value("secs", d.secs);
    d.delay = o.value("delay", d.delay);
    return d;
}

LetterWave wave_of(const json& o, LetterWave d) {
    if (!o.is_object()) return d;
    d.on = o.value("on", d.on);
    d.crest = o.value("crest", d.crest);
    d.settle = o.value("settle", d.settle);
    d.secs = o.value("secs", d.secs);
    d.emphasis = o.value("emphasis", d.emphasis);
    d.long_secs = o.value("long_secs", d.long_secs);
    d.min_secs = o.value("min_secs", d.min_secs);
    d.max_letters = o.value("max_letters", d.max_letters);
    d.rest_scale = o.value("rest_scale", d.rest_scale);
    d.glow_rem = o.value("glow_rem", d.glow_rem);
    return d;
}

WordBounce bounce_of(const json& o) {
    WordBounce b;
    b.lift = o.value("lift", b.lift);
    b.scale = o.value("scale", b.scale);
    b.secs = o.value("secs", b.secs);
    b.settle = o.value("settle", b.settle);
    b.spring = o.value("spring", b.spring);
    b.dur_ratio = o.value("dur_ratio", b.dur_ratio);
    b.side_em = o.value("side_em", b.side_em);
    b.from_alpha = o.value("from_alpha", b.from_alpha);
    return b;
}

// nlohmann has no std::optional support compiled in, so the two overloads cover both
// the plain and the optional tokens (an explicit null clears the option).
template <class T>
void put(T& dst, const json& v) {
    dst = v.get<T>();
}
template <class T>
void put(std::optional<T>& dst, const json& v) {
    if (v.is_null()) dst.reset();
    else dst = v.get<T>();
}

LyricStyle style_from(const json& j, LyricStyle s) {
    // One line per token, the same names as src/preset.rs.
#define S(f) do { if (j.contains(#f)) { put(s.f, j[#f]); } } while (0)
    if (j.contains("agent_align")) s.agent_align = agent_align_of(j["agent_align"].get<std::string>());
    if (j.contains("weight")) s.weight = weight_of(j["weight"].get<std::string>());
    S(font); S(rem); S(font_rem); S(font_vw); S(fullscreen_scale); S(line_height);
    S(letter_spacing_em); S(line_padding_rem); S(padding_inline); S(anchor);
    if (j.contains("fill")) s.fill = fill_of(j["fill"].get<std::string>());
    S(dim_alpha); S(sung_color); S(agent_colors); S(dim_from_agent);
    S(past); S(upcoming); S(past_line_synced); S(upcoming_line_synced);
    S(past_dim_alpha); S(past_color);
    if (j.contains("opacity_transition")) s.opacity_transition = timing_of(j["opacity_transition"], s.opacity_transition);
    if (j.contains("blur_transition")) s.blur_transition = timing_of(j["blur_transition"], s.blur_transition);
    S(line_ease);
    if (j.contains("past_opacity_transition")) s.past_opacity_transition = timing_of(j["past_opacity_transition"], s.opacity_transition);
    if (j.contains("past_blur_transition")) s.past_blur_transition = timing_of(j["past_blur_transition"], s.blur_transition);
    if (j.contains("active_opacity_transition")) s.active_opacity_transition = timing_of(j["active_opacity_transition"], s.opacity_transition);
    if (j.contains("active_blur_transition")) s.active_blur_transition = timing_of(j["active_blur_transition"], s.blur_transition);
    S(pre_sharp_secs); S(active_opacity_line_synced); S(scroll_opacity); S(scroll_scale);
    S(hover_opacity); S(hover_box); S(reveal_dim_alpha); S(line_fade_secs); S(hover_reveal);
    S(hover_scale); S(rest_scale); S(active_scale); S(scale_secs); S(scale_ease); S(scale_exit_ease);
    S(line_enter);
    if (j.contains("letter_wave")) s.letter_wave = wave_of(j["letter_wave"], s.letter_wave);
    S(wobble); S(wobble_secs);
    if (j.contains("word_bounce") && j["word_bounce"].is_object()) s.word_bounce = bounce_of(j["word_bounce"]);
    S(word_rise_px); S(word_rise_secs); S(word_rest_scale); S(word_gap_em); S(word_shadow);
    S(active_alpha); S(sweep_lead); S(sweep_ratio); S(glow_ratio); S(glow_min_secs); S(sung_fade);
    S(glow_color); S(glow_alpha); S(long_glow_alpha); S(glow_rem); S(sweep_band); S(sweep_band_width);
    S(stroke_em); S(stroke_color); S(background_em); S(background_alpha);
    if (j.contains("background_weight")) s.background_weight = weight_of(j["background_weight"].get<std::string>());
    if (j.contains("instrumental")) s.instrumental = instrumental_of(j["instrumental"].get<std::string>());
    S(instrumental_rem); S(instrumental_breathe); S(instrumental_chip); S(credits_alpha);
    S(edge_fade); S(balance); S(font_vw_steps); S(fullscreen_padding_rem); S(aura); S(marker_px);
    S(line_exit); S(exit_fade); S(agent_glow); S(aura_colors); S(marker_colors); S(active_glow);
    S(active_glow_colors); S(hover_glow); S(rest_saturate); S(scroll_curve); S(line_stagger);
    S(hide_instrumental_only); S(sweep_soft); S(sweep_end); S(hover_dim_alpha); S(hover_box_line);
    S(hover_box_pop); S(marker_hover); S(glow_ease); S(glow_fade_secs); S(background_gap_em);
    S(background_sung_alpha); S(word_shadow_blur); S(word_shadow_unsung); S(padding_vw);
    S(line_padding_vh); S(padding_top); S(fullscreen_inline); S(font_vw_full); S(credits_center);
    if (j.contains("credits_weight")) s.credits_weight = weight_of(j["credits_weight"].get<std::string>());
    S(credits_margin_rem); S(instrumental_glow); S(dot_em); S(ring_wave); S(resume_look);
    if (j.contains("scroll_transition")) s.scroll_transition = timing_of(j["scroll_transition"], s.opacity_transition);
    if (j.contains("scroll_opacity_transition")) s.scroll_opacity_transition = timing_of(j["scroll_opacity_transition"], s.opacity_transition);
    S(word_rise_ratio); S(word_rest_em); S(hover_unsung_alpha); S(hover_glow_sung_only);
    S(panel_reveal); S(background_lit_alpha); S(line_exit_by_side); S(active_blur_from);
    S(marker_colors_alt); S(rest_saturate_far); S(resume_height); S(resume_text_px); S(resume_black);
    S(resume_shadow); S(resume_fullscreen); S(scroll_secs); S(scroll_ease); S(scroll_offset);
    S(early_scroll);
#undef S
    if (j.contains("column_overlays") && j["column_overlays"].is_array()) {
        std::vector<Overlay> v;
        for (const auto& o : j["column_overlays"]) {
            Overlay ov;
            ov.color = o.value("color", ov.color);
            ov.alpha = o.value("alpha", ov.alpha);
            ov.x = o.value("x", ov.x);
            ov.y = o.value("y", ov.y);
            ov.rx = o.value("rx", ov.rx);
            ov.ry = o.value("ry", ov.ry);
            v.push_back(ov);
        }
        s.column_overlays = std::move(v);
    }
    return s;
}

std::string assets_dir() {
    if (const char* env = std::getenv("LV_ASSETS_DIR")) return env;
    return "assets/themes/presets";
}

} // namespace

Preset parse_preset(const std::string& text) {
    Preset p;
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return p;
    p.id = j.value("id", p.id);
    p.name = j.value("name", p.name);
    p.creators = j.value("creators", p.creators);
    p.blurb = j.value("blurb", p.blurb);
    p.source = j.value("source", p.source);
    p.accent = j.value("accent", p.accent);
    if (j.contains("lyrics")) p.lyrics = style_from(j["lyrics"], p.lyrics);
    return p;
}

const std::vector<Preset>& all() {
    static std::once_flag once;
    static std::vector<Preset> presets;
    std::call_once(once, [] {
        const std::string dir = assets_dir();
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
            if (!e.is_regular_file() || e.path().extension() != ".json") continue;
            std::ifstream f(e.path());
            std::stringstream ss;
            ss << f.rdbuf();
            Preset p = parse_preset(ss.str());
            if (p.id.empty()) p.id = e.path().stem().string();
            presets.push_back(std::move(p));
        }
        const auto rank = [](const Preset& p) { return p.id == DEFAULT_ID ? 0 : 1; };
        std::sort(presets.begin(), presets.end(), [&](const Preset& a, const Preset& b) {
            if (rank(a) != rank(b)) return rank(a) < rank(b);
            return a.name < b.name;
        });
        if (presets.empty()) {
            Preset d;
            d.id = DEFAULT_ID;
            d.name = "Classic";
            presets.push_back(std::move(d));
        }
    });
    return presets;
}

const Preset& get(const std::string& id) {
    for (const auto& p : all()) {
        if (p.id == id) return p;
    }
    return all().front();
}

void set_active(const std::string& id) {
    const auto& v = all();
    size_t i = 0;
    for (size_t k = 0; k < v.size(); ++k) {
        if (v[k].id == id) { i = k; break; }
    }
    g_active = i;
}

const Preset& active() {
    const auto& v = all();
    return v[std::min(g_active.load(), v.size() - 1)];
}

} // namespace lv
