#include "lyrics/text_out.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace lv {
namespace {

bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

std::string trim(std::string_view s) {
    size_t b = 0, e = s.size();
    while (b < e && is_space(s[b])) ++b;
    while (e > b && is_space(s[e - 1])) --e;
    return std::string(s.substr(b, e - b));
}

// Rust's str::split_whitespace().collect::<Vec<_>>().join(" ").
std::string squeeze(std::string_view s) {
    std::string out;
    size_t i = 0;
    while (i < s.size()) {
        while (i < s.size() && is_space(s[i])) ++i;
        size_t b = i;
        while (i < s.size() && !is_space(s[i])) ++i;
        if (i > b) {
            if (!out.empty()) out.push_back(' ');
            out.append(s.substr(b, i - b));
        }
    }
    return out;
}

std::string join(const std::vector<std::string>& parts, const char* sep) {
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) out.append(sep);
        out.append(parts[i]);
    }
    return out;
}

} // namespace

std::string plain_words(const Lyrics& l) {
    std::vector<std::string> parts;
    for (const auto& line : l.lines) {
        if (line.instrumental) continue;
        parts.push_back(trim(line.text));
    }
    return trim(join(parts, "\n"));
}

std::string line_words(const Line& l) {
    const auto joined = [&l](bool bg) {
        std::string s;
        for (const auto& p : l.parts) {
            if (p.bg == bg) s += p.text;
        }
        return squeeze(s);
    };
    std::string main = joined(false);
    if (main.empty()) return trim(l.text);
    std::string bg = joined(true);
    if (bg.empty()) return main;
    return main + " " + bg;
}

std::string copy_text(const Lyrics& l) {
    std::vector<std::string> parts;
    for (const auto& line : l.lines) {
        if (line.instrumental) continue;
        parts.push_back(line_words(line));
    }
    return trim(join(parts, "\n"));
}

std::string to_lrc(const Lyrics& l, int32_t shift_ms) {
    if (l.sync == Sync::None) return plain_words(l);

    const auto stamp = [shift_ms](int32_t ms) {
        int32_t cs = std::max(0, ms + shift_ms) / 10;
        char buf[32];
        std::snprintf(buf, sizeof buf, "[%02d:%02d.%02d]", cs / 6000, cs / 100 % 60, cs % 100);
        return std::string(buf);
    };

    std::vector<std::string> out;
    out.reserve(l.lines.size());
    for (size_t i = 0; i < l.lines.size(); ++i) {
        const Line& line = l.lines[i];
        if (line.instrumental) {
            out.push_back(stamp(line.start));
            continue;
        }
        std::string text = trim(line.text);
        if (text.empty()) {
            out.push_back(stamp(line.start));
            continue;
        }
        out.push_back(stamp(line.start) + text);
        // A long quiet after this line that the lyrics don't mark: clear it at its end.
        bool quiet;
        if (i + 1 >= l.lines.size()) {
            quiet = line.dur > 0;
        } else {
            const Line& n = l.lines[i + 1];
            quiet = !n.instrumental && line.dur > 0 && n.start - line.end() > 5000;
        }
        if (quiet) out.push_back(stamp(line.end()));
    }
    return join(out, "\n");
}

} // namespace lv
