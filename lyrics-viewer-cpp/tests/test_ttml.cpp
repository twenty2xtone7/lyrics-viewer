#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include <fstream>
#include <sstream>

#include "lyrics/parse.hpp"

using namespace lv;

TEST_CASE("ttml parts, background agents and extras") {
    const std::string xml = R"(<tt xmlns="http://www.w3.org/ns/ttml" xmlns:itunes="http://music.apple.com/lyric-ttml-internal" xmlns:ttm="http://www.w3.org/ns/ttml#metadata" xml:lang="ja"><head><metadata><ttm:agent type="person" xml:id="v1"/><ttm:agent type="person" xml:id="v2"/><iTunesMetadata xmlns="http://music.apple.com/lyric-ttml-internal"><translations><translation xml:lang="en"><text for="L1">Hello world</text></translation></translations><songwriters><songwriter>野田洋次郎</songwriter></songwriters><transliterations><transliteration xml:lang="ja-Latn"><text for="L1"><span begin="1.0" end="2.0">kon</span> <span begin="2.0" end="3.0">nichiwa</span></text></transliteration></transliterations></iTunesMetadata></metadata></head><body dur="20.0"><div>
<p begin="1.0" end="3.0" itunes:key="L1" ttm:agent="v1"><span begin="1.0" end="1.5">こん</span><span begin="1.5" end="2.0">に</span> <span begin="2.0" end="3.0">ちは</span><span ttm:role="x-bg"><span begin="2.5" end="3.5">(yeah)</span></span></p>
<p begin="10.0" end="11.0" itunes:key="L2" ttm:agent="v2">Line two</p></div></body></tt>)";

    auto t = parse_ttml(xml, 0);
    CHECK(t.word_synced);
    CHECK(t.language == std::optional<std::string>("ja"));
    CHECK(t.songwriters == std::vector<std::string>{"野田洋次郎"});

    const Line& l = t.lines[0];
    CHECK(l.text == "こんに ちは(yeah)");
    REQUIRE(l.parts.size() == 5);
    CHECK(l.parts[2].start == 2000);
    CHECK(l.parts[2].dur == 0);
    CHECK(l.parts[2].text == " ");
    CHECK(l.parts[4].bg);
    CHECK(l.parts[4].start == 2500);
    CHECK(l.agent == std::optional<std::string>("v1"));
    REQUIRE(l.translations.size() == 1);
    CHECK(l.translations[0].first == "en");
    CHECK(l.translations[0].second == "Hello world");
}

TEST_CASE("the real unison fixture parses as syllable timed") {
    std::ifstream f(std::string(LV_SOURCE_DIR) + "/assets/testdata/unison-hey-boyyy.json");
    REQUIRE(f.good());
    std::stringstream ss;
    ss << f.rdbuf();
    nlohmann::json j = nlohmann::json::parse(ss.str());
    const std::string ttml = j["data"]["lyrics"].get<std::string>();

    auto t = parse_ttml(ttml, 278700);
    CHECK(t.word_synced);
    REQUIRE(!t.lines.empty());
    REQUIRE(!t.lines[0].parts.empty());
    CHECK(t.lines[0].parts[0].start == 1640);
    CHECK(t.lines[0].text == "Hey, boy");
}

TEST_CASE("the real fixture keeps the spaces between spans") {
    // "I don't know him well" is <span>I</span> <span>don't</span> ... — the space is a
    // text node, so it must survive as a part of its own.
    std::ifstream f;
    for (const char* p : {"assets/testdata/unison-hey-boyyy.json", "../assets/testdata/unison-hey-boyyy.json",
                          "../../assets/testdata/unison-hey-boyyy.json", "lyrics-viewer-cpp/assets/testdata/unison-hey-boyyy.json"}) {
        f.open(p);
        if (f.good()) break;
        f.close();
    }
    REQUIRE(f.good());
    auto j = nlohmann::json::parse(f);
    const std::string xml = j["data"]["lyrics"];
    auto t = parse_ttml(xml, 0);
    REQUIRE(!t.lines.empty());

    int space_parts = 0, lines_with_spaces = 0;
    for (const Line& l : t.lines) {
        int n = 0;
        for (const Part& p : l.parts) {
            if (p.text.find_first_not_of(" \t\r\n") == std::string::npos && !p.text.empty()) { ++n; ++space_parts; }
        }
        if (n > 0) ++lines_with_spaces;
    }
    CHECK(space_parts > 20);
    CHECK(lines_with_spaces > 5);
}
