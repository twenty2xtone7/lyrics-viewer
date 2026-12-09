#pragma once
#include <vector>
#include "lyrics/model.hpp"

namespace lv {
// deriveSyncType: richsync if any sung line has a part with a duration.
Sync derive_sync(const std::vector<Line>& lines);
} // namespace lv
