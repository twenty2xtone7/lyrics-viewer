#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace lv {

// egui's Color32 is premultiplied sRGB; so is ImU32's alpha-blended form, so the
// conversions below are the same maths on both sides.
struct Color32 {
    uint8_t r = 0, g = 0, b = 0, a = 255;
    // IM_COL32's packing, so vertices can be handed to ImDrawList unchanged.
    [[nodiscard]] uint32_t to_u32() const {
        return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b) << 16) |
               (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(r);
    }
    friend bool operator==(const Color32& x, const Color32& y) {
        return x.r == y.r && x.g == y.g && x.b == y.b && x.a == y.a;
    }
};

inline constexpr Color32 WHITE{255, 255, 255, 255};
inline constexpr Color32 BLACK{0, 0, 0, 255};
inline constexpr Color32 TRANSPARENT{0, 0, 0, 0};

// src/theme.rs:751 — black at `a`.
inline Color32 shade(float a) {
    return Color32{0, 0, 0, static_cast<uint8_t>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}

// src/theme.rs:756 — scale a colour's opacity by `a`.
inline Color32 with_alpha(Color32 c, float a) {
    a = std::clamp(a, 0.0f, 1.0f);
    return Color32{c.r, c.g, c.b, static_cast<uint8_t>(static_cast<float>(c.a) * a)};
}

// src/theme.rs:762 — interpolate in premultiplied space.
inline Color32 lerp_color(Color32 a, Color32 b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const auto l = [t](uint8_t x, uint8_t y) {
        return static_cast<uint8_t>(std::lround(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t));
    };
    return Color32{l(a.r, b.r), l(a.g, b.g), l(a.b, b.b), l(a.a, b.a)};
}

// src/theme.rs:385 — white at `a`.
inline Color32 glass(float a) {
    return Color32{255, 255, 255, static_cast<uint8_t>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}

// src/preset.rs:2059 — "#rrggbb" as a colour.
inline std::optional<Color32> hex(std::string_view s) {
    if (s.size() != 7 || s[0] != '#') return std::nullopt;
    unsigned v = 0;
    for (size_t i = 1; i < 7; ++i) {
        const char c = s[i];
        unsigned d;
        if (c >= '0' && c <= '9') d = static_cast<unsigned>(c - '0');
        else if (c >= 'a' && c <= 'f') d = static_cast<unsigned>(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') d = static_cast<unsigned>(c - 'A' + 10);
        else return std::nullopt;
        v = v * 16 + d;
    }
    return Color32{static_cast<uint8_t>((v >> 16) & 0xFF), static_cast<uint8_t>((v >> 8) & 0xFF),
                   static_cast<uint8_t>(v & 0xFF), 255};
}

// src/preset.rs:2050 — resolve a colour name from the presets.
inline Color32 paint(const std::string& name, Color32 accent) {
    if (name == "accent" || name == "cover") return accent;
    if (name.empty() || name == "white") return WHITE;
    return hex(name).value_or(WHITE);
}

} // namespace lv
