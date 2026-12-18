#pragma once
#include <cstdint>
#include <vector>
#include "lyrics/model.hpp"

namespace lv {
// Gaps over this long between sung lines become instrumental lines.
inline constexpr int32_t INSTRUMENTAL_GAP_MS = 5000;

// `et`: instrumental lines for long gaps before, between and after the sung lines.
std::vector<Line> insert_instrumentals(std::vector<Line> lines, int32_t song_ms);
} // namespace lv
