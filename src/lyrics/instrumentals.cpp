#include "lyrics/instrumentals.hpp"

#include <algorithm>

namespace lv {

// Ported from src/lyrics.rs:1338-1373.
std::vector<Line> insert_instrumentals(std::vector<Line> lines, int32_t song_ms) {
    if (lines.empty()) return lines;

    // A line that ends before it starts (a TTML line with no `end`, or end="00:00:00.000")
    // runs to the next line, the last to the song's end.
    for (size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].dur < 0) {
            int32_t until = (i + 1 < lines.size()) ? lines[i + 1].start : song_ms;
            lines[i].dur = std::max(0, until - lines[i].start);
        }
    }

    const auto gap = [](int32_t start, int32_t dur) {
        Line l;
        l.start = start;
        l.dur = dur;
        l.instrumental = true;
        return l;
    };

    std::vector<Line> out;
    out.reserve(lines.size() + 4);
    if (lines[0].start > INSTRUMENTAL_GAP_MS) out.push_back(gap(0, lines[0].start));

    // The latest end, not the last line's: one with a bad end would otherwise put a
    // break spanning the whole song at the bottom.
    int32_t last_end = 0;
    for (const auto& l : lines) last_end = std::max(last_end, l.end());

    for (size_t i = 0; i < lines.size(); ++i) {
        out.push_back(lines[i]);
        if (i + 1 < lines.size()) {
            int32_t end = lines[i].end();
            int32_t f = lines[i + 1].start - end;
            if (f > INSTRUMENTAL_GAP_MS) out.push_back(gap(end, f));
        }
    }
    if (song_ms - last_end > INSTRUMENTAL_GAP_MS) out.push_back(gap(last_end, song_ms - last_end));
    return out;
}

} // namespace lv
