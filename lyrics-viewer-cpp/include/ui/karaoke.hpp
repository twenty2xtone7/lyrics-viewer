#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "lyrics/model.hpp"
#include "style/motion.hpp"
#include "style/preset.hpp"
#include "text/galley.hpp"

namespace lv {

// imgui's ImRect lives in imgui_internal.h; this is the same box without the include.
struct Rect {
    ImVec2 Min{0, 0}, Max{0, 0};
    [[nodiscard]] float GetWidth() const { return Max.x - Min.x; }
    [[nodiscard]] float GetHeight() const { return Max.y - Min.y; }
    [[nodiscard]] ImVec2 GetCenter() const { return ImVec2((Min.x + Max.x) * 0.5f, (Min.y + Max.y) * 0.5f); }
};

// One timed word, laid out (the analogue of karaoke.rs `Word`, :533-555).
struct Word {
    // Seconds, as the engine's clock counts them (the model keeps milliseconds).
    double start = 0.0;
    double dur = 0.0;
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
    std::string text;
    bool line_synced = false;
    bool bg = false;
    Galley galley;
    bool space_before = false;
    bool long_word = false;   // dur > LONG_WORD: gets the long glow alpha  // a whitespace run preceded this word
};

// A line (or an instrumental break), laid out (karaoke.rs `Block`, :584-603).
struct Block {
    double start = 0.0;
    double dur = 0.0;
    float top = 0.0f;
    float height = 0.0f;
    bool instrumental = false;
    std::string text;
    std::vector<Word> words;
};

// What the viewer is given each frame (karaoke.rs `Frame`, :1244-1270).
struct Frame {
    const Lyrics* lyrics = nullptr;
    uint64_t key = 0;
    double t = 0.0;
    bool playing = false;
    double now = 0.0;
    ImVec2 size{0, 0};
    const LyricStyle* style = nullptr;
    Color32 accent = Color32{255, 48, 72, 255};
    bool centered = false;
    // Settings › Lyrics over the theme's own look (karaoke.rs `Own`, :1272-1294).
    float scale = 1.0f;
    std::optional<float> padding;
    std::optional<float> anchor;
    std::optional<float> size_px;
    ImFont* font = nullptr;
    ImFont* font_bg = nullptr;
    // Sweep in letter-index space (the extension's "letter wave") instead of across the
    // whole word. Off here: the viewer lights one word at a time.
    bool letter_wave = false;
    // Where the pointer clicked this frame, if it did: a line under it is seeked to.
    std::optional<ImVec2> click;
};

// What the viewer reports back (karaoke.rs `Out`, :1302-1312).
struct Out {
    std::optional<double> seek;
    bool animating = false;
    float active_h = 0.0f;
};

// A CSS transition on one value: eases from where it was to the new target, after a
// delay (karaoke.rs `Trans`, :1133-1167).
struct Trans {
    float from = 0.0f, to = 0.0f;
    double start = 0.0, dur = 0.2, delay = 0.0;
    bool init = false;
    Bezier ease = EASE;

    [[nodiscard]] float value(double now) const {
        if (!init) return to;
        const float p = static_cast<float>(std::clamp((now - start - delay) / std::max(1e-3, dur), 0.0, 1.0));
        return from + (to - from) * ease.at(p);
    }
    void set(float target, double now, double d, double del, Bezier e) {
        if (!init) {
            *this = Trans{target, target, now, d, del, true, e};
        } else if (std::fabs(target - to) > 1e-4f) {
            *this = Trans{value(now), target, now, d, del, true, e};
        }
    }
    [[nodiscard]] bool moving(double now) const {
        return init && std::fabs(from - to) > 1e-4f && now < start + delay + dur;
    }
};

// One scroll: every line eases from `delta` above/below its new place
// (karaoke.rs `ScrollAnim`, :1118-1124).
struct ScrollAnim {
    double start = 0.0;
    float delta = 0.0f;
    size_t active = 0;
};

// A line's own state (karaoke.rs `LineState`, :1169-1179).
struct LineState {
    bool selected = false;
    // Wall time the exit animations started (line scale back, lit words fading).
    std::optional<double> exit;
    // Song time at exit: which words had started.
    double exit_t = 0.0;
};

// The lyrics view's state between frames (karaoke.rs `View`, :1183-1221).
float word_glow(const Word& w, double t, const LyricStyle& s, float rem);

class View {
public:
    void reset();
    // Draws into `dl`, filling `rect`.
    Out show(ImDrawList* dl, Rect rect, const Frame& f);
    // The laid-out blocks, for parity dumps and tests.
    [[nodiscard]] const std::vector<Block>& blocks() const { return blocks_; }
    [[nodiscard]] float scroll_top() const { return scroll_top_; }
    [[nodiscard]] int active_index() const { return active_; }
    // The screen y each line was drawn at last frame, and its lit layer's opacity.
    [[nodiscard]] float line_y(size_t i) const { return i < last_y_.size() ? last_y_[i] : 0.0f; }
    [[nodiscard]] float line_lit_alpha(size_t i) const { return i < last_lit_.size() ? last_lit_[i] : 0.0f; }
    [[nodiscard]] size_t scroll_anim_count() const { return scrolls_.size(); }

private:
    void relayout(const Frame& f, float width);
    [[nodiscard]] float line_top(int i) const { return pad_top_ + blocks_[static_cast<size_t>(i)].top; }

    std::vector<Block> blocks_;
    std::vector<LineState> states_;
    std::vector<ScrollAnim> scrolls_;
    std::vector<int> last_scroll_;
    std::vector<float> last_y_;
    std::vector<float> last_lit_;
    uint64_t layout_key_ = 0;
    float layout_width_ = 0.0f;
    float content_h_ = 0.0f;
    float pad_top_ = 0.0f;
    float scroll_top_ = 0.0f;
    float rem_ = 0.0f;   // px per rem, as the layout computed it
    bool scroll_set_ = false;
    int active_ = -1;
    int last_active_ = -1;
    double last_wall_ = 0.0;
    bool last_playing_ = false;
    double exit_secs_ = 0.5;
    double exit_delay_ = 0.0;
    double last_t_ = 0.0;
    double scroll_anim_from_ = 0.0;
    double scroll_anim_at_ = 0.0;
    float scroll_from_ = 0.0f;
};

} // namespace lv
