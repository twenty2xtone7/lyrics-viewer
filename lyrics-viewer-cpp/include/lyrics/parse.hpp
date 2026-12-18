#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "lyrics/model.hpp"

namespace lv {
// parseTTMLContent's result (src/lyrics.rs:2049-2150).
struct Ttml {
    std::vector<Line> lines;
    bool word_synced = false;
    std::optional<std::string> language;
    std::vector<std::string> songwriters;
};

// `C` (parseTTMLTime): 1.5s / 2m / 1h / 250ms, or h:m:s.fff.
int32_t ttml_time(std::string_view raw);

// parseLRC: line LRC, enhanced (word-by-word) LRC and [bg: …] background vocals.
std::vector<Line> parse_lrc(const std::string& text, int32_t song_ms);

// A line for every line of text.
std::vector<Line> parse_plain(const std::string& text);

// parseTTMLContent: Apple-style TTML with agents, background vocals, and the
// translations and transliterations in its iTunes metadata.
Ttml parse_ttml(const std::string& raw, int32_t song_ms);
} // namespace lv
