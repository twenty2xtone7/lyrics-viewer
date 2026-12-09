#include <doctest/doctest.h>
#include "lyrics/instrumentals.hpp"
#include "lyrics/model.hpp"

using namespace lv;

namespace {
Line sung(int32_t start, int32_t dur, const char* text = "x") {
    Line l; l.start = start; l.dur = dur; l.text = text; return l;
}
}

TEST_CASE("a long gap before the first line is a break at zero") {
    auto out = insert_instrumentals({sung(9000, 1000)}, 11000);
    REQUIRE(out.size() == 2);
    CHECK(out[0].instrumental);
    CHECK(out[0].start == 0);
    CHECK(out[0].dur == 9000);
    CHECK(!out[1].instrumental);
}

TEST_CASE("a long gap between lines is a break") {
    auto out = insert_instrumentals({sung(0, 1000), sung(9000, 1000)}, 10000);
    REQUIRE(out.size() == 3);
    CHECK(out[1].instrumental);
    CHECK(out[1].start == 1000);
    CHECK(out[1].dur == 8000);
}

TEST_CASE("a short gap is not") {
    auto out = insert_instrumentals({sung(0, 1000), sung(3000, 1000)}, 4000);
    CHECK(out.size() == 2);
}

TEST_CASE("a trailing gap to the song's end is a break") {
    auto out = insert_instrumentals({sung(0, 1000)}, 9000);
    REQUIRE(out.size() == 2);
    CHECK(out[1].instrumental);
    CHECK(out[1].start == 1000);
    CHECK(out[1].dur == 8000);
}

TEST_CASE("a negative duration runs to the next line") {
    auto out = insert_instrumentals({sung(1000, -5), sung(4000, 1000)}, 5000);
    REQUIRE(!out.empty());
    CHECK(out[0].dur == 3000);
}
