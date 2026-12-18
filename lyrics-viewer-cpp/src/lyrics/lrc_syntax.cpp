#include "lyrics/lrc_syntax.hpp"

#include <cmath>
#include <cstdlib>

namespace lv {
namespace {

double num(std::string_view s) {
    if (s.empty()) return 0.0;
    std::string tmp(s);
    char* end = nullptr;
    double v = std::strtod(tmp.c_str(), &end);
    return (end == tmp.c_str()) ? 0.0 : v;
}

bool all_digits(std::string_view s) {
    if (s.empty()) return false;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

} // namespace

int32_t lrc_time(std::string_view t) {
    std::vector<std::string_view> p;
    size_t at = 0;
    while (true) {
        size_t c = t.find(':', at);
        if (c == std::string_view::npos) { p.push_back(t.substr(at)); break; }
        p.push_back(t.substr(at, c - at));
        at = c + 1;
    }
    double s = 0.0;
    if (p.size() == 1) {
        s = num(p[0]) * 1000.0;
    } else if (p.size() == 2) {
        s = std::trunc(num(p[0])) * 60000.0 + num(p[1]) * 1000.0;
    } else if (p.size() == 3) {
        s = std::trunc(num(p[0])) * 3600000.0 + std::trunc(num(p[1])) * 60000.0 + num(p[2]) * 1000.0;
    }
    return static_cast<int32_t>(std::lround(s));
}

std::vector<Stamp> stamps_of(std::string_view s, char open, char close) {
    std::vector<Stamp> out;
    size_t i = 0;
    while (true) {
        size_t o = s.find(open, i);
        if (o == std::string_view::npos) break;
        size_t c = s.find(close, o + 1);
        if (c == std::string_view::npos) break;
        std::string_view inner = s.substr(o + 1, c - o - 1);

        bool is_time = false;
        size_t colon = inner.find(':');
        if (colon != std::string_view::npos) {
            std::string_view m = inner.substr(0, colon), sec = inner.substr(colon + 1);
            size_t dot = sec.find('.');
            if (!m.empty() && all_digits(m) && dot != std::string_view::npos) {
                std::string_view a = sec.substr(0, dot), b = sec.substr(dot + 1);
                is_time = !a.empty() && !b.empty() && all_digits(a) && all_digits(b);
            }
        }
        if (is_time) {
            out.push_back(Stamp{o, c + 1, std::string(inner)});
            i = c + 1;
        } else {
            i = o + 1;
        }
    }
    return out;
}

std::vector<Stamp> line_stamps(std::string_view s) { return stamps_of(s, '[', ']'); }
std::vector<Stamp> word_stamps(std::string_view s) { return stamps_of(s, '<', '>'); }

std::vector<std::string> split_stamps(std::string_view s) {
    std::vector<std::string> out;
    size_t at = 0;
    for (const auto& st : word_stamps(s)) {
        out.emplace_back(s.substr(at, st.start - at));
        out.push_back(st.text);
        at = st.end;
    }
    out.emplace_back(s.substr(at));
    return out;
}

std::string remove_ranges(std::string_view s, const std::vector<Stamp>& ranges) {
    std::string out;
    out.reserve(s.size());
    size_t at = 0;
    for (const auto& r : ranges) {
        out.append(s.substr(at, r.start - at));
        at = r.end;
    }
    out.append(s.substr(at));
    return out;
}

} // namespace lv
