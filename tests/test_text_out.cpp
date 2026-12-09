#include <doctest/doctest.h>
#include "lyrics/model.hpp"
#include "lyrics/text_out.hpp"

using namespace lv;

namespace {
Lyrics timed(const std::vector<Line>& lines, Sync sync) {
    Lyrics l;
    l.lines = lines;
    l.sync = sync;
    l.provider = Provider::LrclibSynced;
    return l;
}
Line mk(int32_t start, int32_t dur, std::string text, bool instrumental = false) {
    Line l; l.start = start; l.dur = dur; l.text = std::move(text); l.instrumental = instrumental;
    return l;
}
}

TEST_CASE("lrc has a timed line each and clears the quiet") {
    auto l = timed({mk(1500, 2000, " Hello "), mk(3500, 1000, "world"),
                    mk(4500, 8000, "", true), mk(12500, 1000, "again"),
                    mk(61230, 500, "late")}, Sync::Line);
    CHECK(to_lrc(l, 0) ==
          "[00:01.50]Hello\n[00:03.50]world\n[00:04.50]\n[00:12.50]again\n"
          "[00:13.50]\n[01:01.23]late\n[01:01.73]");
}

TEST_CASE("lrc shift is added and never goes before zero") {
    auto l = timed({mk(1500, 2000, " Hello "), mk(3500, 1000, "world")}, Sync::Line);
    CHECK(to_lrc(l, 500).substr(0, 10) == "[00:02.00]");
    CHECK(to_lrc(l, -2000).substr(0, 10) == "[00:00.00]");
}

TEST_CASE("word timed lyrics go in by line") {
    auto l = timed({mk(0, 900, "Hi")}, Sync::Word);
    CHECK(to_lrc(l, 0) == "[00:00.00]Hi\n[00:00.90]");
}

TEST_CASE("lyrics without timing are just their words") {
    auto l = timed({mk(0, 0, "One"), mk(0, 0, "Two")}, Sync::None);
    CHECK(to_lrc(l, 0) == "One\nTwo");
}

TEST_CASE("a line's words join its parts and then its background vocals") {
    Line l = mk(0, 1000, "ignored");
    l.parts = {Part{0, 300, "Like", false}, Part{300, 200, " ", false},
               Part{500, 400, "the", false}, Part{900, 100, "(oh)", true}};
    CHECK(line_words(l) == "Like the (oh)");
}

TEST_CASE("a line without timed words is its text, trimmed") {
    Line l = mk(0, 1000, "  plain text  ");
    CHECK(line_words(l) == "plain text");
}

TEST_CASE("copy text drops the breaks nobody sings over") {
    auto l = timed({mk(0, 1000, "one"), mk(1000, 9000, "", true), mk(10000, 1000, "two")}, Sync::Line);
    CHECK(copy_text(l) == "one\ntwo");
}
