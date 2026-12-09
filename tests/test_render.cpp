#include <doctest/doctest.h>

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
