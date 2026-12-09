#include <SDL.h>
#include <SDL_opengl.h>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "lyrics/instrumentals.hpp"
#include "lyrics/parse.hpp"
#include "style/preset.hpp"
#include "ui/karaoke.hpp"

using namespace lv;

namespace {

constexpr const char* LRC =
    "[00:00.50]I heard there was a secret chord\n"
    "[00:03.20]That David played and it pleased the Lord\n"
    "[00:06.90]But you don't really care for music, do you?\n"
    "[00:11.60]Well it goes like this, the fourth, the fifth\n"
    "[00:14.30]The minor fall and the major lift\n"
    "[00:17.90]The baffled king composing Hallelujah\n"
    "[00:22.10]Hallelujah, Hallelujah\n"
    "[00:26.40]Hallelujah, Hallelujah\n";

std::string read_file(const std::string& path) {
    std::ifstream f(path);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

Lyrics ttml_song() {
    Lyrics l;
    std::string text = read_file(std::string(LV_SOURCE_DIR) + "/assets/testdata/unison-hey-boyyy.json");
    if (text.empty()) return l;
    nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (j.is_discarded()) return l;
    const std::string ttml = j["data"]["lyrics"].get<std::string>();
    Ttml t = parse_ttml(ttml, 278700);
    l.lines = t.lines;
    l.sync = t.word_synced ? Sync::Word : Sync::Line;
    l.provider = Provider::UnisonRich;
    l.language = t.language;
    l.songwriters = t.songwriters;
    return l;
}

Lyrics lrc_song() {
    Lyrics l;
    l.lines = parse_lrc(std::string(LRC), 30000);
    l.sync = Sync::Line;
    l.provider = Provider::LrclibSynced;
    l.songwriters = {"Leonard Cohen"};
    return l;
}

void rebuild_fonts(float px) {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    ImFontConfig cfg;
    cfg.OversampleH = 2;
    cfg.OversampleV = 2;
    const std::string base = std::string(LV_SOURCE_DIR) + "/assets/fonts/";
    io.Fonts->AddFontFromFileTTF((base + "Inter-ExtraBold.ttf").c_str(), px, &cfg);
    io.Fonts->Build();
    ImGui_ImplOpenGL3_DestroyDeviceObjects();
}

struct App {
    std::vector<std::pair<std::string, Lyrics>> songs;
    int song = 0;
    std::string theme_id = DEFAULT_ID;
    View view;
    double progress = 0.0;
    bool playing = true;
    double last = 0.0;
    float scale = 1.0f;
    float padding = -1.0f;
    float anchor = -1.0f;
    float font_px = 48.0f;
    bool letter_wave = false;
};

} // namespace

int main(int, char**) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

    SDL_Window* win = SDL_CreateWindow("Lyrics viewer", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1100, 720,
                                       SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) {
        std::fprintf(stderr, "window: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GLContext gl = SDL_GL_CreateContext(win);
    SDL_GL_SetSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    ImGui_ImplSDL2_InitForOpenGL(win, gl);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    App app;
    app.songs.emplace_back("hey boyyy — syllable-timed TTML", ttml_song());
    app.songs.emplace_back("Hallelujah — line-timed LRC", lrc_song());
    rebuild_fonts(app.font_px);

    bool run = true;
    while (run) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            ImGui_ImplSDL2_ProcessEvent(&e);
            if (e.type == SDL_QUIT) run = false;
        }
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        const double now = ImGui::GetTime();
        const double dt = app.last > 0.0 ? now - app.last : 0.0;
        app.last = now;
        if (app.playing) app.progress += dt;

        set_active(app.theme_id);
        const Preset& look = active();

        const ImGuiViewport* vp0 = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(vp0->WorkPos.x, vp0->WorkPos.y));
        ImGui::SetNextWindowSize(ImVec2(340.0f, vp0->WorkSize.y));
        ImGui::Begin("Lyrics viewer", nullptr,
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
        ImGui::TextDisabled("the app's own karaoke renderer, ported");
        ImGui::Separator();
        for (size_t i = 0; i < app.songs.size(); ++i) {
            if (ImGui::Selectable(app.songs[i].first.c_str(), static_cast<int>(i) == app.song) &&
                static_cast<int>(i) != app.song) {
                app.song = static_cast<int>(i);
                app.view.reset();
                app.progress = 0.0;
            }
        }
        ImGui::Separator();
        if (ImGui::BeginCombo("Theme", look.name.c_str())) {
            for (const Preset& p : all()) {
                if (ImGui::Selectable(p.name.c_str(), p.id == app.theme_id)) {
                    app.theme_id = p.id;
                    app.view.reset();
                }
            }
            ImGui::EndCombo();
        }
        if (ImGui::Button(app.playing ? "Pause" : "Play")) app.playing = !app.playing;
        ImGui::SameLine();
        if (ImGui::Button("-5 s")) app.progress = std::max(0.0, app.progress - 5.0);
        ImGui::SameLine();
        if (ImGui::Button("+5 s")) app.progress += 5.0;
        const double t_min = 0.0, t_max = 280.0;
        ImGui::SliderScalar("Position", ImGuiDataType_Double, &app.progress, &t_min, &t_max, "%.2f s");
        ImGui::SliderFloat("Text size", &app.scale, 0.6f, 1.8f);
        ImGui::SliderFloat("Padding (-1: theme)", &app.padding, -1.0f, 40.0f);
        ImGui::SliderFloat("Anchor (-1: theme)", &app.anchor, -1.0f, 0.7f);
        ImGui::SliderFloat("Font px", &app.font_px, 20.0f, 80.0f, "%.0f");
        if (ImGui::IsItemDeactivatedAfterEdit()) {
            rebuild_fonts(app.font_px);
            app.view.reset();
        }
        ImGui::Checkbox("Letter wave", &app.letter_wave);
        ImGui::Separator();
        ImGui::Text("%.2f s · %s", app.progress, app.songs[app.song].second.sync == Sync::Word ? "word" : "line");
        ImGui::End();

        // The lyrics take the rest of the window.
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + 340, vp->WorkPos.y));
        ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x - 340, vp->WorkSize.y));
        ImGui::Begin("##lyrics", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        Rect rect(ImGui::GetCursorScreenPos(), ImVec2(ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x,
                                                       ImGui::GetCursorScreenPos().y + ImGui::GetContentRegionAvail().y));

        Frame f;
        f.lyrics = &app.songs[app.song].second;
        f.key = static_cast<uint64_t>(app.song) * 1000u + static_cast<uint64_t>(app.font_px);
        f.t = app.progress;
        f.playing = app.playing;
        f.now = now;
        f.size = ImVec2(rect.GetWidth(), rect.GetHeight());
        f.style = &look.lyrics;
        f.accent = hex(look.accent).value_or(Color32{255, 48, 72, 255});
        f.scale = app.scale;
        f.padding = app.padding >= 0.0f ? std::optional<float>(app.padding) : std::nullopt;
        f.anchor = app.anchor >= 0.0f ? std::optional<float>(app.anchor) : std::nullopt;
        f.size_px = app.font_px;
        f.font = ImGui::GetIO().Fonts->Fonts[0];
        f.letter_wave = app.letter_wave;

        dl->PushClipRect(rect.Min, rect.Max, true);
        dl->AddRectFilled(rect.Min, rect.Max, IM_COL32(12, 10, 14, 255));
        dl->PopClipRect();

        if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            f.click = ImGui::GetIO().MousePos;
        }
        Out out = app.view.show(dl, rect, f);
        if (out.seek) app.progress = *out.seek;
        ImGui::End();

        ImGui::Render();
        int w = 1100, h = 720;
        SDL_GetWindowSize(win, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.05f, 0.04f, 0.06f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(win);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
