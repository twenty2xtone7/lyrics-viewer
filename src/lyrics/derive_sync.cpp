#include "lyrics/derive_sync.hpp"

namespace lv {

// Ported from src/lyrics.rs:264-273.
Sync derive_sync(const std::vector<Line>& lines) {
    for (const auto& l : lines) {
        if (l.instrumental) continue;
        for (const auto& p : l.parts) {
            if (p.dur != 0) return Sync::Word;
        }
    }
    bool all_zero = true;
    for (const auto& l : lines) {
        if (l.start != 0) { all_zero = false; break; }
    }
    return all_zero ? Sync::None : Sync::Line;
}

} // namespace lv
