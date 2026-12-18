#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace lv {
// A timestamp's byte range in the line, and its text.
struct Stamp {
    size_t start = 0;
    size_t end = 0;
    std::string text;
};

// `V`: an LRC timestamp (mm:ss.xx, h:mm:ss.xx or seconds) in ms.
int32_t lrc_time(std::string_view t);

std::vector<Stamp> line_stamps(std::string_view s);   // [mm:ss.xx]
std::vector<Stamp> word_stamps(std::string_view s);   // <mm:ss.xx>
std::vector<Stamp> stamps_of(std::string_view s, char open, char close);

// Text and stamps alternating, the way JS split with a capture group returns them.
std::vector<std::string> split_stamps(std::string_view s);

std::string remove_ranges(std::string_view s, const std::vector<Stamp>& ranges);
} // namespace lv
