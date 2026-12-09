#pragma once
#include <algorithm>
#include <cmath>

namespace lv {

// A CSS cubic-bezier() timing function (src/ui/karaoke.rs:36-95).
struct Bezier {
    float x1, y1, x2, y2;

    [[nodiscard]] float at(float x) const {
        if (x <= 0.0f) return 0.0f;
        if (x >= 1.0f) return 1.0f;
        const auto curve = [](float t, float a, float b) {
            const float u = 1.0f - t;
            return 3.0f * u * u * t * a + 3.0f * u * t * t * b + t * t * t;
        };
        const auto slope = [](float t, float a, float b) {
            const float u = 1.0f - t;
            return 3.0f * u * u * a + 6.0f * u * t * (b - a) + 3.0f * t * t * (1.0f - b);
        };
        float t = x;
        for (int i = 0; i < 8; ++i) {
            const float e = curve(t, x1, x2) - x;
            if (std::fabs(e) < 1e-6f) return curve(t, y1, y2);
            const float d = slope(t, x1, x2);
            if (std::fabs(d) < 1e-6f) break;
            t = std::clamp(t - e / d, 0.0f, 1.0f);
        }
        float lo = 0.0f, hi = 1.0f;
        t = x;
        for (int i = 0; i < 40; ++i) {
            const float v = curve(t, x1, x2);
            if (std::fabs(v - x) < 1e-6f) break;
            if (v < x) lo = t; else hi = t;
            t = (lo + hi) * 0.5f;
        }
        return curve(t, y1, y2);
    }
};

inline constexpr Bezier EASE{0.25f, 0.1f, 0.25f, 1.0f};
inline constexpr Bezier EASE_IN{0.42f, 0.0f, 1.0f, 1.0f};
inline constexpr Bezier EASE_OUT{0.0f, 0.0f, 0.58f, 1.0f};
inline constexpr Bezier EASE_IN_OUT{0.42f, 0.0f, 0.58f, 1.0f};
// blyrics-decoration-in.
inline constexpr Bezier DECO_EASE{0.25f, 1.0f, 0.5f, 1.0f};
// --blyrics-lyric-scroll-timing-function when a theme doesn't set its own.
inline constexpr Bezier SCROLL_EASE{0.86f, 0.0f, 0.2f, 1.0f};

// src/theme.rs:815-823.
inline float ease_out(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float u = 1.0f - t;
    return 1.0f - u * u * u;
}

inline float ease_in_out(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) / 2.0f;
}

} // namespace lv
