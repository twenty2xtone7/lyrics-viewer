#include <doctest/doctest.h>

#include <fstream>
#include <sstream>

#include "style/motion.hpp"
#include "style/preset.hpp"

using namespace lv;

TEST_CASE("bezier matches css ease") {
    // Reference values of CSS `ease` (cubic-bezier(0.25, 0.1, 0.25, 1)).
    CHECK(EASE.at(0.5f) == doctest::Approx(0.8024).epsilon(0.002));
    CHECK(EASE.at(0.25f) == doctest::Approx(0.4094).epsilon(0.002));
    CHECK(EASE_IN.at(0.5f) == doctest::Approx(0.3153).epsilon(0.002));
    CHECK(EASE.at(0.0f) == 0.0f);
    CHECK(EASE.at(1.0f) == 1.0f);
}

TEST_CASE("the classic theme keeps its own rem and transitions") {
    std::ifstream f(std::string(LV_SOURCE_DIR) + "/assets/themes/presets/classic.json");
    REQUIRE(f.good());
    std::stringstream ss;
    ss << f.rdbuf();
    Preset p = parse_preset(ss.str());
    CHECK(p.id == "classic");
    CHECK(p.lyrics.rem == 16.0f);
    CHECK(p.lyrics.opacity_transition.secs == doctest::Approx(0.195f));
    CHECK(p.lyrics.blur_transition.secs == doctest::Approx(0.35f));
}

TEST_CASE("a theme that sets nothing gets the lyric defaults") {
    Preset p = parse_preset(R"({"id":"x","name":"X"})");
    CHECK(p.lyrics.rem == 10.0f);
    CHECK(p.lyrics.anchor == 0.37f);
    CHECK(p.lyrics.rest_scale == 0.95f);
    CHECK(p.lyrics.scale_secs == doctest::Approx(0.166f));
    CHECK(p.lyrics.sweep_ratio == 1.6f);
    CHECK(p.lyrics.scroll_secs == 0.75f);
}

TEST_CASE("every bundled theme parses and has a name") {
    const auto& v = all();
    CHECK(v.size() >= 30);
    for (const auto& p : v) {
        CHECK(!p.id.empty());
        CHECK(!p.name.empty());
    }
    CHECK(get("classic").id == "classic");
}
