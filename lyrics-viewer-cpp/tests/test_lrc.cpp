#include <doctest/doctest.h>
#include "lyrics/credits.hpp"
#include "lyrics/parse.hpp"

using namespace lv;

TEST_CASE("enhanced lrc parts") {
    auto l = parse_lrc("[00:31.69] <00:31.69> Like <00:35.63>   <00:35.64> the <00:35.69>\n[00:40.00] Next", 60'000);
    REQUIRE(l.size() == 2);
    CHECK(l[0].text == "Like the");
    REQUIRE(l[0].parts.size() >= 2);
    CHECK(l[0].parts[0].start == 31690);
    CHECK(l[0].parts[0].text == "Like");
    CHECK(l[0].parts[1].text == " ");
    CHECK(l[0].parts[0].dur == 3940);
    CHECK(l[1].start == 40000);
    CHECK(l[1].dur == 20000);
}

TEST_CASE("lrc skips credits and reads offset") {
    // The extension reads `offset` in seconds.
    auto l = parse_lrc("[offset:+0.5]\n[00:01.00]作词 : 野田洋次郎\n[00:05.00]Hello\n[00:07.00]World", 10'000);
    REQUIRE(l.size() == 2);
    CHECK(l[0].start == 4500);
    CHECK(lrc_songwriters("[00:01.00]作词 : 野田洋次郎\n") == std::vector<std::string>{"野田洋次郎"});
}

TEST_CASE("plain text is a line each") {
    auto l = parse_plain("One\nTwo");
    REQUIRE(l.size() == 2);
    CHECK(l[0].text == "One");
    CHECK(l[1].text == "Two");
}
