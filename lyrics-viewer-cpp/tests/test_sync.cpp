#include <doctest/doctest.h>
#include "lyrics/derive_sync.hpp"
#include "lyrics/model.hpp"

using namespace lv;

TEST_CASE("richsync if any sung line has a part with a duration") {
    Line a; a.start = 1000; a.dur = 500; a.text = "hi";
    a.parts.push_back(Part{1000, 400, "hi", false});
    Line b; b.start = 2000; b.dur = 500; b.text = "there";
    CHECK(derive_sync({a, b}) == Sync::Word);
}

TEST_CASE("an instrumental break's parts are not words sung") {
    Line a; a.start = 0; a.dur = 6000; a.instrumental = true;
    a.parts.push_back(Part{0, 1000, "", false});
    Line b; b.start = 7000; b.dur = 500; b.text = "x";
    CHECK(derive_sync({a, b}) == Sync::Line);
}

TEST_CASE("no timing at all is none") {
    Line a; Line b;
    CHECK(derive_sync({a, b}) == Sync::None);
}

TEST_CASE("otherwise line") {
    Line a; a.start = 1000; a.dur = 500;
    CHECK(derive_sync({a}) == Sync::Line);
}
