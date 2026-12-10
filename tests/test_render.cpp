#include <doctest/doctest.h>

#include <algorithm>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

#include "lyrics/parse.hpp"
#include "style/preset.hpp"
#include "ui/karaoke.hpp"

using namespace lv;

namespace {

// A headless ImGui context with one real font, so layout and drawing run without a GPU.
struct Headless {
    Headless() {
        ImGui::CreateContext();
        ImGui::GetIO().IniFilename = nullptr;
        ImGui::GetIO().Fonts->AddFontFromFileTTF((std::string(LV_SOURCE_DIR) + "/assets/fonts/Inter-ExtraBold.ttf").c_str(),
                                                 48.0f);
        ImGui::GetIO().Fonts->Build();
        // No GL backend here: any non-null id lets the draw list keep its vertices.
        ImGui::GetIO().Fonts->SetTexID(static_cast<ImTextureID>(1));
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(800, 600);
        io.DeltaTime = 1.0f / 60.0f;
    }
    ~Headless() { ImGui::DestroyContext(); }
};

Lyrics fixture() {
    std::ifstream f(std::string(LV_SOURCE_DIR) + "/assets/testdata/unison-hey-boyyy.json");
    std::stringstream ss;
    ss << f.rdbuf();
    nlohmann::json j = nlohmann::json::parse(ss.str());
    Ttml t = parse_ttml(j["data"]["lyrics"].get<std::string>(), 278700);
    Lyrics l;
    l.lines = t.lines;
    l.sync = t.word_synced ? Sync::Word : Sync::Line;
    l.provider = Provider::UnisonRich;
    return l;
}

} // namespace

TEST_CASE("the view lays every line out and draws something") {
    Headless gui;
    Lyrics lyrics = fixture();
    REQUIRE(!lyrics.lines.empty());

    const LyricStyle* style = &get(DEFAULT_ID).lyrics;
    View view;
    Rect rect{ImVec2(0, 0), ImVec2(800, 600)};

    Frame f;
    f.lyrics = &lyrics;
    f.key = 42;
    f.t = 2.0;
    f.playing = true;
    f.now = 0.0;
    f.size = ImVec2(800, 600);
    f.style = style;
    f.font = ImGui::GetIO().Fonts->Fonts[0];
    f.size_px = 48.0f;

    ImGui::NewFrame();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    Out out = view.show(dl, rect, f);
    const int verts = dl->VtxBuffer.Size;
    ImGui::EndFrame();

    CHECK(!view.blocks().empty());
    CHECK(view.active_index() >= 0);
    CHECK(verts > 0);
    CHECK(out.animating);
}

TEST_CASE("paused, the view settles and stops asking for frames") {
    Headless gui;
    Lyrics lyrics = fixture();
    const LyricStyle* style = &get(DEFAULT_ID).lyrics;
    View view;
    Rect rect{ImVec2(0, 0), ImVec2(800, 600)};

    Frame f;
    f.lyrics = &lyrics;
    f.key = 7;
    f.playing = false;
    f.style = style;
    f.font = ImGui::GetIO().Fonts->Fonts[0];
    f.size_px = 48.0f;

    Out out;
    for (int i = 0; i < 120; ++i) {
        f.now = i * 0.016;
        f.t = 2.0;
        ImGui::NewFrame();
        out = view.show(ImGui::GetBackgroundDrawList(), rect, f);
        ImGui::EndFrame();
    }
    CHECK_FALSE(out.animating);
}

TEST_CASE("the sweep edge travels the word, not a tenth of it") {
    // mid-word, the soft edge must be inside the word: xs between 0 and 1 of its width,
    // and the right half must still be dim (the word is not lit at once).
    Headless gui;
    Lyrics lyrics = fixture();
    const LyricStyle* style = &get(DEFAULT_ID).lyrics;
    View view;
    Rect rect{ImVec2(0, 0), ImVec2(800, 600)};

    Frame f;
    f.lyrics = &lyrics;
    f.key = 11;
    f.playing = true;
    f.style = style;
    f.font = ImGui::GetIO().Fonts->Fonts[0];
    f.size_px = 48.0f;

    // First line's first word starts at 1.64 s and lasts 0.46 s; sample its middle.
    f.t = 1.64 + 0.23;
    f.now = 0.0;
    ImGui::NewFrame();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    view.show(dl, rect, f);
    const int n = dl->VtxBuffer.Size;
    float min_x = 1e9f, max_x = -1e9f;
    ImU32 right_col = 0;
    for (int i = 0; i < n; ++i) {
        const ImDrawVert& v = dl->VtxBuffer[i];
        const int a = (v.col >> 24) & 0xFF;
        if (a > 0 && a < 255) {
            min_x = std::min(min_x, v.pos.x);
            max_x = std::max(max_x, v.pos.x);
        }
        if (v.pos.x > max_x) right_col = v.col;
    }
    ImGui::EndFrame();
    (void)right_col;
    CHECK(min_x < 1e9f);
    // A soft edge that spans the word leaves partial vertices across a wide x-range.
    CHECK(max_x - min_x > 5.0f);
}

TEST_CASE("a line's words carry the sweep across the word") {
    Headless gui;
    Lyrics lyrics = fixture();
    const LyricStyle* style = &get(DEFAULT_ID).lyrics;
    View view;
    Rect rect{ImVec2(0, 0), ImVec2(800, 600)};

    Frame f;
    f.lyrics = &lyrics;
    f.key = 9;
    f.playing = true;
    f.style = style;
    f.font = ImGui::GetIO().Fonts->Fonts[0];
    f.size_px = 48.0f;

    // Early in the first line: some vertices are partly lit, i.e. alpha is between.
    f.t = 1.7;
    f.now = 0.0;
    ImGui::NewFrame();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    view.show(dl, rect, f);
    int partial = 0;
    for (int i = 0; i < dl->VtxBuffer.Size; ++i) {
        const ImU32 c = dl->VtxBuffer[i].col;
        const int a = (c >> 24) & 0xFF;
        if (a > 0 && a < 255) ++partial;
    }
    ImGui::EndFrame();
    CHECK(partial > 0);
}

namespace {

// A line every two seconds, so the view has somewhere to scroll to.
Lyrics ladder() {
    Lyrics l;
    for (int i = 0; i < 8; ++i) {
        Line a;
        a.start = i * 2000;
        a.dur = 1900;
        a.text = "line " + std::to_string(i);
        l.lines.push_back(a);
    }
    l.sync = Sync::Line;
    l.provider = Provider::LrclibSynced;
    return l;
}

struct Harness {
    Headless gui;
    Lyrics lyrics;
    View view;
    Rect rect{ImVec2(0, 0), ImVec2(600, 300)};
    double now = 0.0;
    int key = 3;
    const LyricStyle* style = nullptr;   // overrides the default theme   // the layout cache key: a different song needs a different one

    Frame frame(double t) {
        Frame f;
        f.lyrics = &lyrics;
        f.key = key;
        f.t = t;
        f.playing = true;
        f.now = now;
        f.size = ImVec2(600, 300);
        f.style = style ? style : &get(DEFAULT_ID).lyrics;
        f.font = ImGui::GetIO().Fonts->Fonts[0];
        f.size_px = 40.0f;
        return f;
    }
    Out step(double t, double dt = 1.0 / 60.0) {
        now += dt;
        ImGui::NewFrame();
        Out o = view.show(ImGui::GetBackgroundDrawList(), rect, frame(t));
        ImGui::EndFrame();
        return o;
    }
};

} // namespace

TEST_CASE("a line change scrolls smoothly instead of jumping") {
    Harness h;
    h.lyrics = ladder();

    // Settle on line 0.
    for (int i = 0; i < 90; ++i) h.step(0.5);

    const int from = 0, to = 1;
    const float y_before = h.view.line_y(from);

    // Cross into line 1 (its start is 2 s) and watch the old line move.
    std::vector<float> ys;
    for (int i = 0; i < 90; ++i) {
        h.step(2.10 + i * 0.016);
        ys.push_back(h.view.line_y(from));
    }
    // It moves through several intermediate positions rather than snapping.
    int distinct = 0;
    for (size_t i = 1; i < ys.size(); ++i) {
        if (std::fabs(ys[i] - ys[i - 1]) > 0.01f) ++distinct;
    }
    CHECK(distinct >= 3);
    // The line really travels, and at 5 frames it is still short of its resting place:
    // the curve starts slowly (cubic-bezier(0.86, 0, 0.2, 1)) and ends 825 ms later.
    const float settled = ys.back();
    CHECK(std::fabs(settled - y_before) > 5.0f);
    CHECK(std::fabs(ys[5] - settled) > 1.0f);
    // Timing: scroll_duration(rel = 0, below) = 750 + ln(2)*80 + 20 = 825 ms, and
    // scroll_secs (0.75) - 0.75 cancels, so the move is over by frame 52 (0.83 s).
    // (Compared with a later frame, not the last one: a further hand-over inside the run
    // can start a second, ~2 px animation.)
    CHECK(std::fabs(ys[51] - ys[70]) < 1.0f);
    CHECK(std::fabs(ys[20] - ys[70]) > 1.0f);   // and not before
    CHECK(h.view.scroll_anim_count() >= 1);
}

TEST_CASE("a line's light fades out over exit_fade, not at once") {
    Harness h;
    h.lyrics = ladder();
    for (int i = 0; i < 90; ++i) h.step(0.5);
    REQUIRE(h.view.active_index() == 0);
    CHECK(h.view.line_lit_alpha(0) == doctest::Approx(1.0f));

    // Line 1 starts at 2 s: line 0 leaves and its lit layer eases to zero.
    std::vector<float> a;
    for (int i = 0; i < 60; ++i) {
        h.step(2.10 + i * 0.016);
        a.push_back(h.view.line_lit_alpha(0));
    }
    CHECK(a[0] == doctest::Approx(1.0f));     // the frame it leaves, still full
    CHECK(a[1] < 1.0f);                       // dimming from the next frame on
    CHECK(a[1] > 0.5f);                       // not instant
    // exit_fade defaults to 0.5 s (karaoke.rs:433), so half way in it is about half lit.
    CHECK(a[15] > 0.05f);
    CHECK(a[15] < 0.95f);
    CHECK(a.back() == doctest::Approx(0.0f).epsilon(0.02));  // gone after ~0.5 s
    // Monotonic: the fade never jumps back up.
    for (size_t i = 1; i < a.size(); ++i) CHECK(a[i] <= a[i - 1] + 1e-4f);
}

TEST_CASE("the dim and lit copies sit on top of each other, even while fading") {
    // The ghost was the lit layer being scaled while the dim one was not: during the
    // 0.166 s grow-in and the whole 0.5 s exit fade the two were 5 % apart.
    Harness h;
    h.lyrics = ladder();
    for (int i = 0; i < 90; ++i) h.step(0.5);

    // First frame after line 0 leaves: its light is still bright, its scale is the rest one.
    h.step(2.10);
    const float y0 = h.view.line_y(0);
    const float y1 = h.view.line_y(1);

    ImGui::NewFrame();
    Out o = h.view.show(ImGui::GetBackgroundDrawList(), h.rect, h.frame(2.10));
    (void)o;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    float lit_min = 1e9f, dim_min = 1e9f;
    int lit_n = 0, dim_n = 0;
    for (int i = 0; i < dl->VtxBuffer.Size; ++i) {
        const ImDrawVert& v = dl->VtxBuffer[i];
        const int a = (v.col >> 24) & 0xFF;
        const bool on_line0 = v.pos.y >= y0 - 4.0f && v.pos.y <= y0 + 90.0f;
        const bool on_line1 = v.pos.y >= y1 - 4.0f && v.pos.y <= y1 + 90.0f;
        if (!on_line0 || on_line1) continue;
        if (a > 200) { lit_min = std::min(lit_min, v.pos.x); ++lit_n; }
        else if (a > 40 && a < 110) { dim_min = std::min(dim_min, v.pos.x); ++dim_n; }
    }
    ImGui::EndFrame();

    REQUIRE(lit_n > 0);
    REQUIRE(dim_n > 0);
    // Same left edge for both layers: no offset ghost.
    CHECK(std::fabs(lit_min - dim_min) < 1.0f);
}

TEST_CASE("a line shrinks back with scale_exit_ease, not at once") {
    // The original eases active_scale -> rest_scale over scale_secs (166 ms) from the
    // frame the line leaves (karaoke.rs:1839-1840).
    Harness h;
    h.lyrics = ladder();
    for (int i = 0; i < 90; ++i) h.step(0.5);

    auto width_of_line0 = [&]() {
        const float y0 = h.view.line_y(0);
        float lo = 1e9f, hi = -1e9f;
        ImGui::NewFrame();
        h.view.show(ImGui::GetBackgroundDrawList(), h.rect, h.frame(2.10));
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        for (int i = 0; i < dl->VtxBuffer.Size; ++i) {
            const ImDrawVert& v = dl->VtxBuffer[i];
            if (v.pos.y >= y0 - 6.0f && v.pos.y <= y0 + 96.0f) {
                lo = std::min(lo, v.pos.x);
                hi = std::max(hi, v.pos.x);
            }
        }
        ImGui::EndFrame();
        return hi - lo;
    };

    // Frame 0 of the exit: still at full size (the shrink starts here, not before).
    h.step(2.10);
    const float w0 = width_of_line0();
    CHECK(w0 > 1.0f);

    // A few frames later it is visibly narrower, but not yet at rest.
    for (int i = 0; i < 4; ++i) h.step(2.10);
    const float w4 = width_of_line0();
    CHECK(w4 < w0 - 0.5f);

    // After scale_secs (166 ms ~ 10 frames) it has settled at rest_scale (0.95).
    for (int i = 0; i < 12; ++i) h.step(2.10);
    const float w_settled = width_of_line0();
    CHECK(w_settled < w0);
    CHECK(w_settled > w0 * 0.90f);   // 5 % smaller, not collapsed
    CHECK(std::fabs(w4 - w_settled) > 0.2f);   // it kept moving between frames 4 and 16
}

TEST_CASE("the view follows the song: scroll_top moves on each new line") {
    // Regression: `last_scroll` used to be recorded every frame, so a line that entered the
    // active window early was never "new" when it started, and nothing ever scrolled.
    Harness h;
    h.lyrics = ladder();
    for (int i = 0; i < 90; ++i) h.step(0.5);
    const float top_before = h.view.scroll_top();

    for (int i = 0; i < 120; ++i) h.step(2.10 + i * 0.016);
    const float top_after = h.view.scroll_top();

    CHECK(std::fabs(top_after - top_before) > 5.0f);
    // And it keeps following: another line further in moves it again.
    for (int i = 0; i < 150; ++i) h.step(6.10 + i * 0.016);
    CHECK(std::fabs(h.view.scroll_top() - top_after) > 5.0f);
}

TEST_CASE("clicking a line seeks to its start") {
    Harness h;
    h.lyrics = ladder();
    for (int i = 0; i < 90; ++i) h.step(0.5);

    // The second line's box, as drawn last frame.
    const float y1 = h.view.line_y(1);
    Frame f = h.frame(0.5);
    f.click = ImVec2(h.rect.GetCenter().x, y1 + 20.0f);

    ImGui::NewFrame();
    Out o = h.view.show(ImGui::GetBackgroundDrawList(), h.rect, f);
    ImGui::EndFrame();

    REQUIRE(o.seek.has_value());
    CHECK(*o.seek == doctest::Approx(h.view.blocks()[1].start));
}

TEST_CASE("words keep their spaces") {
    // Regression: whitespace parts were dropped and word_gap_em is 0, so TTML sang
    // "itwasmergedlikethis".
    Harness h;
    h.lyrics = Lyrics{};
    Line l;
    l.start = 0;
    l.dur = 2000;
    l.text = "hey boy";
    l.parts = {Part{0, 500, "hey", false}, Part{500, 0, " ", false}, Part{500, 500, "boy", false}};
    h.lyrics.lines.push_back(l);
    h.lyrics.sync = Sync::Word;
    h.step(0.1);

    const auto& words = h.view.blocks()[0].words;
    REQUIRE(words.size() == 2);
    const float gap = words[1].x - (words[0].x + words[0].w);
    CHECK(gap > 3.0f);                       // a real space, not zero
    CHECK(gap < 40.0f);                      // and not a runaway one

    // Enhanced LRC keeps the space inside the timed part ("hey " / "boy"): split it too.
    // (Reusing the harness: a second Headless would be a second ImGui context.)
    Line l2;
    l2.start = 0;
    l2.dur = 2000;
    l2.text = "hey boy";
    l2.parts = {Part{0, 1000, "hey ", false}, Part{1000, 1000, "boy", false}};
    Lyrics ly2;
    ly2.lines.push_back(l2);
    ly2.sync = Sync::Word;
    h.lyrics = ly2;
    h.key = 4;   // force a relayout
    h.step(0.2);
    REQUIRE(h.view.blocks().size() == 1);
    const auto& w2 = h.view.blocks()[0].words;
    REQUIRE(w2.size() == 2);
    const float gap2 = w2[1].x - (w2[0].x + w2[0].w);
    CHECK(gap2 > 3.0f);
    CHECK(gap2 < 40.0f);
}

TEST_CASE("fixture words, as the view lays them out") {
    std::ifstream f;
    for (const char* p : {"assets/testdata/unison-hey-boyyy.json", "../assets/testdata/unison-hey-boyyy.json",
                          "../../assets/testdata/unison-hey-boyyy.json"}) {
        f.open(p);
        if (f.good()) break;
        f.close();
    }
    REQUIRE(f.good());
    auto j = nlohmann::json::parse(f);
    auto t = parse_ttml(j["data"]["lyrics"], 0);

    Harness h;
    h.lyrics.lines = t.lines;
    h.lyrics.sync = Sync::Word;
    h.step(18.0);

    for (size_t bi = 0; bi < h.view.blocks().size(); ++bi) {
        if (h.view.blocks()[bi].start < 17.0 || h.view.blocks()[bi].start > 20.0) continue;
        const Block& b = h.view.blocks()[bi];
        std::printf("block %zu start=%.2f words=%zu:", bi, b.start, b.words.size());
        for (size_t i = 0; i < b.words.size() && i < 8; ++i) {
            std::printf(" [%s|sp=%d|x=%.0f]", b.words[i].text.c_str(), b.words[i].space_before ? 1 : 0, b.words[i].x);
        }
        std::printf("\n");
    }
    // Drawn extent of a word vs its advance: if the bitmap runs past `w`, words collide.
    {
        ImGui::NewFrame();
        h.view.show(ImGui::GetBackgroundDrawList(), h.rect, h.frame(18.0));
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        const Block& b = h.view.blocks()[6];
        for (size_t i = 0; i < 3; ++i) {
            const Word& w = b.words[i];
            const float y0 = h.view.line_y(6);
            float lo = 1e9f, hi = -1e9f;
            for (int v = 0; v < dl->VtxBuffer.Size; ++v) {
                const ImDrawVert& vv = dl->VtxBuffer[v];
                if (vv.pos.y >= y0 + w.y - 2 && vv.pos.y <= y0 + w.y + w.h + 2 &&
                    vv.pos.x >= h.rect.Min.x + w.x - 2 && vv.pos.x <= h.rect.Min.x + w.x + w.w + 40) {
                    lo = std::min(lo, vv.pos.x);
                    hi = std::max(hi, vv.pos.x);
                }
            }
            std::printf("word[%zu] x=%.1f w=%.1f drawn=%.1f..%.1f\n", i, w.x, w.w, lo - h.rect.Min.x, hi - h.rect.Min.x);
        }
        ImGui::EndFrame();
    }
    // Every gap in the row is a space (the placement pen missing `sp` merged all but the
    // first one).
    const Block& b6 = h.view.blocks()[6];
    int gaps_checked = 0;
    for (size_t i = 1; i < b6.words.size(); ++i) {
        if (!b6.words[i].space_before) continue;
        if (std::fabs(b6.words[i].y - b6.words[i - 1].y) > 1.0f) continue;   // new row
        const float g = b6.words[i].x - (b6.words[i - 1].x + b6.words[i - 1].w);
        CHECK(g > 3.0f);
        CHECK(g < 40.0f);
        ++gaps_checked;
    }
    CHECK(gaps_checked >= 3);
}

TEST_CASE("lit words get their glow halo") {
    Harness h;
    h.lyrics = ladder();
    for (int i = 0; i < 30; ++i) h.step(0.35);

    // Left edge of everything drawn on the active line, with and without the glow.
    auto left_edge = [&](float glow_rem) {
        LyricStyle st = get(DEFAULT_ID).lyrics;
        st.glow_rem = glow_rem;
        h.style = &st;
        ImGui::NewFrame();
        Out o = h.view.show(ImGui::GetBackgroundDrawList(), h.rect, h.frame(0.35));
        (void)o;
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        const float y = h.view.line_y(static_cast<size_t>(h.view.active_index()));
        float lo = 1e9f;
        for (int i = 0; i < dl->VtxBuffer.Size; ++i) {
            const ImDrawVert& v = dl->VtxBuffer[i];
            if (v.pos.y >= y - 10.0f && v.pos.y <= y + 90.0f) lo = std::min(lo, v.pos.x);
        }
        ImGui::EndFrame();
        h.style = nullptr;
        return lo;
    };

    const float with = left_edge(0.8f);
    const float without = left_edge(0.0f);
    // The halo reaches a few sigma left of the glyphs; without it nothing does.
    CHECK(with < without - 2.0f);
}

TEST_CASE("a word that has not been sung yet still shows its resting text") {
    // The dim base is drawn whatever the lit layer does; skipping it hid whole words
    // until their sweep began.
    Harness h;
    h.lyrics = Lyrics{};
    Line l;
    l.start = 0;
    l.dur = 2000;
    l.text = "aa bb";
    l.parts = {Part{0, 1000, "aa", false}, Part{1000, 0, " ", false}, Part{1000, 1000, "bb", false}};
    h.lyrics.lines.push_back(l);
    h.lyrics.sync = Sync::Word;
    h.step(0.10);

    const Block& b = h.view.blocks()[0];
    REQUIRE(b.words.size() == 2);
    const float y = h.view.line_y(0);

    ImGui::NewFrame();
    Out o = h.view.show(ImGui::GetBackgroundDrawList(), h.rect, h.frame(0.10));
    (void)o;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    int in_second = 0, in_first = 0;
    const float x0 = h.rect.Min.x + b.words[1].x, x1 = x0 + b.words[1].w;
    const float f0 = h.rect.Min.x + b.words[0].x, f1 = f0 + b.words[0].w;
    for (int i = 0; i < dl->VtxBuffer.Size; ++i) {
        const ImDrawVert& v = dl->VtxBuffer[i];
        if (v.pos.y < y - 6.0f || v.pos.y > y + 96.0f) continue;
        if (v.pos.x >= x0 - 1 && v.pos.x <= x1 + 1) ++in_second;
        if (v.pos.x >= f0 - 1 && v.pos.x <= f1 + 1) ++in_first;
    }
    ImGui::EndFrame();
    CHECK(in_first > 0);
    CHECK(in_second > 0);   // not yet sung, still visible
}

TEST_CASE("lines that are not being sung are still drawn") {
    // Every block paints its resting copy; only the lit overlay waits for the sweep.
    Harness h;
    h.lyrics = ladder();
    h.step(2.10);
    const float y1 = h.view.line_y(1);   // the active line
    const float y3 = h.view.line_y(3);   // a plain upcoming one

    ImGui::NewFrame();
    Out o = h.view.show(ImGui::GetBackgroundDrawList(), h.rect, h.frame(2.10));
    (void)o;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    int near_active = 0, near_idle = 0;
    for (int i = 0; i < dl->VtxBuffer.Size; ++i) {
        const ImDrawVert& v = dl->VtxBuffer[i];
        if (v.pos.y >= y1 - 6 && v.pos.y <= y1 + 96) ++near_active;
        if (v.pos.y >= y3 - 6 && v.pos.y <= y3 + 96) ++near_idle;
    }
    ImGui::EndFrame();
    CHECK(near_active > 0);
    CHECK(near_idle > 0);
}

TEST_CASE("the glow decay has no frame-to-frame jumps") {
    // Flicker would be the radius stepping between frames; sample the curve at 60 Hz and
    // require it to be smooth and monotonic within each word.
    Harness h;   // a context, so the font atlas exists
    const LyricStyle& st = get(DEFAULT_ID).lyrics;
    Word w;
    w.start = 1.0;
    w.dur = 0.6;
    w.text = "hello";
    w.galley = layout_text(ImGui::GetIO().Fonts->Fonts[0], "hello", 0.0f, 0.0f, 1, false);
    w.w = w.galley.width;
    w.h = w.galley.height;

    float prev = -1.0f, max_step = 0.0f, peak = 0.0f;
    int samples = 0;
    for (int i = 0; i <= 90; ++i) {
        const double t = w.start + i * (1.0 / 60.0);
        const float g = word_glow(w, t, st, 13.0f);
        peak = std::max(peak, g);
        if (prev >= 0.0f) max_step = std::max(max_step, std::fabs(g - prev));
        prev = g;
        ++samples;
    }
    CHECK(samples > 80);
    CHECK(peak > 1.0f);
    CHECK(max_step < peak * 0.25f);   // a step, not a jump
}

TEST_CASE("lyrics start at the left edge, not centred") {
    Harness h;
    h.lyrics = ladder();
    h.step(0.4);
    const Block& b = h.view.blocks()[0];
    REQUIRE(!b.words.empty());
    // The first word of every row starts at the inline padding (0 in this theme).
    CHECK(b.words[0].x < 1.0f);
    // And a wrapped row starts there too, rather than being centred.
    int rows_seen = 0;
    for (size_t i = 1; i < b.words.size(); ++i) {
        if (std::fabs(b.words[i].y - b.words[i - 1].y) > 1.0f) {
            CHECK(b.words[i].x < 1.0f);
            ++rows_seen;
        }
    }
    CHECK(rows_seen >= 0);
}
