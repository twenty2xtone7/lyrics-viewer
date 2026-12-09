#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "style/color.hpp"

namespace lv {

// src/preset.rs:191-202.
enum class AgentAlign { Stock, Same, OnlyV1Left };
// src/preset.rs:204-218.
enum class Weight { Regular, Semibold, Bold, Medium, Light, ExtraBold };
// src/preset.rs:241-251.
enum class Fill { Sweep, Word, Line };
// src/preset.rs:253-267.
enum class Instrumental { Note, Dots, Ring, Glyph, Hidden };

// src/preset.rs:269-282.
struct Timing {
    float frac = 0.0f;
    float secs = 0.2f;
    float delay = 0.0f;
};

// src/preset.rs:284-303.
struct WordBounce {
    float lift = 0.0f;
    float scale = 0.0f;
    float secs = 0.0f;
    float settle = 0.0f;
    bool spring = false;
    float dur_ratio = 0.0f;
    float side_em = 0.0f;
    float from_alpha = 0.0f;
};

// src/preset.rs:305-331.
struct LetterWave {
    bool on = true;
    float crest = 0.05f;
    float settle = 0.02f;
    float secs = 0.9f;
    float emphasis = 1.11f;
    float long_secs = 1.5f;
    float min_secs = 0.0f;
    size_t max_letters = 0;
    float rest_scale = 1.0f;
    float glow_rem = 0.0f;
};

// src/preset.rs:49-65.
struct Overlay {
    std::string color = "white";
    float alpha = 0.1f;
    float x = 0.5f;
    float y = 0.5f;
    float rx = 0.5f;
    float ry = 0.5f;
};

// The lyric look: every token a theme can set (src/preset.rs:333-576), with the
// defaults of src/preset.rs:579-725.
struct LyricStyle {
    AgentAlign agent_align = AgentAlign::Stock;
    Weight weight = Weight::Bold;
    std::string font = "inter";
    float rem = 10.0f;
    std::vector<std::array<float, 2>> font_rem{{0.0f, 3.0f}};
    std::optional<std::array<float, 3>> font_vw;
    float fullscreen_scale = 1.0f;
    float line_height = 1.333f;
    float letter_spacing_em = 0.0f;
    float line_padding_rem = 2.0f;
    std::array<float, 2> padding_inline{0.0f, 0.0f};
    float anchor = 0.37f;
    Fill fill = Fill::Sweep;
    float dim_alpha = 0.3f;
    std::string sung_color = "white";
    std::vector<std::string> agent_colors;
    bool dim_from_agent = false;
    std::vector<std::array<float, 2>> past;
    std::vector<std::array<float, 2>> upcoming;
    std::vector<std::array<float, 2>> past_line_synced;
    std::vector<std::array<float, 2>> upcoming_line_synced;
    std::optional<float> past_dim_alpha;
    std::string past_color;
    Timing opacity_transition;
    Timing blur_transition;
    std::optional<std::array<float, 4>> line_ease;
    std::optional<Timing> past_opacity_transition;
    std::optional<Timing> past_blur_transition;
    std::optional<Timing> active_opacity_transition;
    std::optional<Timing> active_blur_transition;
    float pre_sharp_secs = 0.0f;
    std::optional<float> active_opacity_line_synced;
    float scroll_opacity = 1.0f;
    std::optional<float> scroll_scale;
    std::optional<float> hover_opacity;
    std::optional<std::array<float, 2>> hover_box;
    std::optional<float> reveal_dim_alpha;
    float line_fade_secs = 0.33f;
    bool hover_reveal = false;
    std::optional<float> hover_scale;
    float rest_scale = 0.95f;
    float active_scale = 1.0f;
    float scale_secs = 0.166f;
    std::optional<std::array<float, 4>> scale_ease;
    std::optional<std::array<float, 4>> scale_exit_ease;
    std::optional<std::array<float, 2>> line_enter;
    LetterWave letter_wave;
    bool wobble = true;
    float wobble_secs = 1.0f;
    std::optional<WordBounce> word_bounce;
    float word_rise_px = 0.0f;
    float word_rise_secs = 0.4f;
    float word_rest_scale = 1.0f;
    float word_gap_em = 0.0f;
    std::optional<std::array<float, 2>> word_shadow;
    float active_alpha = 1.0f;
    float sweep_lead = 0.1f;
    float sweep_ratio = 1.6f;
    float glow_ratio = 1.2f;
    float glow_min_secs = 1.2f;
    std::optional<std::array<float, 2>> sung_fade;
    std::string glow_color = "white";
    float glow_alpha = 0.5f;
    float long_glow_alpha = 0.5f;
    float glow_rem = 0.8f;
    std::vector<std::string> sweep_band;
    float sweep_band_width = 0.6f;
    float stroke_em = 0.0f;
    std::string stroke_color;
    float background_em = 0.75f;
    float background_alpha = 0.78f;
    Weight background_weight = Weight::Semibold;
    Instrumental instrumental = Instrumental::Note;
    std::optional<float> instrumental_rem;
    std::optional<std::array<float, 3>> instrumental_breathe;
    std::optional<float> instrumental_chip;
    std::array<float, 2> credits_alpha{0.2f, 0.85f};
    std::array<float, 2> edge_fade{0.0f, 0.0f};
    bool balance = false;
    std::vector<std::array<float, 4>> font_vw_steps;
    std::optional<float> fullscreen_padding_rem;
    std::optional<std::array<float, 2>> aura;
    std::optional<std::array<float, 4>> marker_px;
    std::optional<std::array<float, 2>> line_exit;
    std::optional<std::array<float, 2>> exit_fade;
    std::vector<std::string> agent_glow;
    std::vector<std::string> aura_colors;
    std::vector<std::string> marker_colors;
    std::optional<std::array<float, 2>> active_glow;
    std::vector<std::string> active_glow_colors;
    std::optional<std::array<float, 2>> hover_glow;
    std::vector<Overlay> column_overlays;
    float rest_saturate = 1.0f;
    std::optional<std::array<float, 5>> scroll_curve;
    float line_stagger = 0.05f;
    bool hide_instrumental_only = false;
    std::optional<float> sweep_soft;
    std::optional<std::array<float, 2>> sweep_end;
    std::optional<float> hover_dim_alpha;
    float hover_box_line = 0.0f;
    std::optional<std::array<float, 2>> hover_box_pop;
    float marker_hover = 0.0f;
    std::optional<std::array<float, 4>> glow_ease;
    float glow_fade_secs = 0.0f;
    float background_gap_em = 0.1f;
    std::optional<float> background_sung_alpha;
    float word_shadow_blur = 1.0f;
    bool word_shadow_unsung = false;
    std::optional<std::array<float, 3>> padding_vw;
    std::optional<std::array<float, 3>> line_padding_vh;
    float padding_top = 0.0f;
    std::optional<std::array<float, 2>> fullscreen_inline;
    std::optional<std::array<float, 3>> font_vw_full;
    bool credits_center = false;
    Weight credits_weight = Weight::Regular;
    float credits_margin_rem = 0.0f;
    float instrumental_glow = 0.0f;
    std::optional<std::array<float, 2>> dot_em;
    bool ring_wave = false;
    std::array<float, 3> resume_look{10.0f, 0.10f, 0.2f};
    std::optional<Timing> scroll_transition;
    std::optional<Timing> scroll_opacity_transition;
    float word_rise_ratio = 0.0f;
    float word_rest_em = 0.0f;
    std::optional<float> hover_unsung_alpha;
    bool hover_glow_sung_only = false;
    bool panel_reveal = false;
    std::optional<float> background_lit_alpha;
    bool line_exit_by_side = false;
    std::optional<float> active_blur_from;
    std::vector<std::string> marker_colors_alt;
    std::optional<float> rest_saturate_far;
    std::optional<float> resume_height;
    std::optional<float> resume_text_px;
    bool resume_black = false;
    std::optional<std::array<float, 3>> resume_shadow;
    std::optional<std::array<float, 2>> resume_fullscreen;
    float scroll_secs = 0.75f;
    std::array<float, 4> scroll_ease{0.86f, 0.0f, 0.2f, 1.0f};
    float scroll_offset = 0.5f;
    float early_scroll = 0.54f;

    // src/preset.rs:727-732: the size of unsynced lyrics, a little under the synced ones.
    [[nodiscard]] float plain_size() const {
        const float first = font_rem.empty() ? 3.0f : font_rem.front()[1];
        return first * rem * 0.66f;
    }
};

// src/preset.rs:1985-2003.
struct Preset {
    std::string id;
    std::string name;
    std::vector<std::string> creators;
    std::string blurb;
    std::string source;
    std::string accent = "#ff0033";
    LyricStyle lyrics;
};

inline constexpr const char* DEFAULT_ID = "classic";

// Every theme, the app's own first.
const std::vector<Preset>& all();
// One by id, or the first.
const Preset& get(const std::string& id);
// The one widgets read without an app handle.
void set_active(const std::string& id);
const Preset& active();
// Parses one preset document (a theme JSON file).
Preset parse_preset(const std::string& json_text);

} // namespace lv
