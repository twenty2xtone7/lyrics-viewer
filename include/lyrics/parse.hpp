#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "lyrics/model.hpp"

namespace lv {
// parseLRC: line LRC, enhanced (word-by-word) LRC and [bg: …] background vocals.
std::vector<Line> parse_lrc(const std::string& text, int32_t song_ms);

// A line for every line of text.
std::vector<Line> parse_plain(const std::string& text);
} // namespace lv
