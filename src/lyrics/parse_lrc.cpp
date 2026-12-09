#include "lyrics/parse.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <vector>

#include "lyrics/credits.hpp"
#include "lyrics/lrc_syntax.hpp"

namespace lv {
namespace {

const char* const LRC_META_TAGS[] = {"ti", "ar", "al", "au", "lr", "length", "by", "offset", "re", "tool", "ve", "#"};

bool is_meta_tag(const std::string& t) {
    for (const char* m : LRC_META_TAGS) {
        if (t == m) return true;
    }
    return false;
}

std::string trim(std::string_view s) {
    auto sp = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f'; };
    size_t b = 0, e = s.size();
    while (b < e && sp(s[b])) ++b;
    while (e > b && sp(s[e - 1])) --e;
    return std::string(s.substr(b, e - b));
}

bool all_alnum_underscore(const std::string& t) {
    for (unsigned char c : t) {
        if (!(std::isalnum(c) || c == '_')) return false;
    }
    return true;
}

} // namespace

std::vector<Line> parse_lrc(const std::string& text, int32_t song_ms) {
    std::vector<Line> lines;
    std::unordered_map<std::string, std::string> meta;

    size_t at = 0;
    while (at <= text.size()) {
        size_t nl = text.find('\n', at);
        std::string raw = text.substr(at, nl == std::string::npos ? std::string::npos : nl - at);
        at = (nl == std::string::npos) ? text.size() + 1 : nl + 1;

        std::string a = trim(raw);
        if (a.size() >= 2 && a.front() == '[' && a.back() == ']') {
            std::string inner = a.substr(1, a.size() - 2);
            size_t c = inner.find(':');
            if (c != std::string::npos) {
                std::string tag = inner.substr(0, c), val = inner.substr(c + 1);
                if (!tag.empty() && all_alnum_underscore(tag) && is_meta_tag(tag)) {
                    meta[tag] = val;
                    continue;
                }
            }
        }

        auto ls = line_stamps(a);
        if (ls.empty()) continue;

        std::vector<int32_t> times;
        times.reserve(ls.size());
        for (const auto& st : ls) times.push_back(lrc_time(st.text));
        int32_t c0 = *std::min_element(times.begin(), times.end());
        int32_t u0 = *std::max_element(times.begin(), times.end());

        std::string g = trim(remove_ranges(a, ls));

        // [bg: …] at the end of the line.
        std::string main_text = g;
        std::optional<std::string> bg_text;
        size_t bg_at = g.rfind("[bg:");
        if (bg_at != std::string::npos) {
            std::string tail = g.substr(bg_at);
            std::string tail_trim = tail;
            while (!tail_trim.empty() && (tail_trim.back() == ' ' || tail_trim.back() == '\t')) tail_trim.pop_back();
            if (!tail_trim.empty() && tail_trim.back() == ']') {
                std::string inner = tail.substr(4);
                while (!inner.empty() && (inner.back() == ' ' || inner.back() == '\t')) inner.pop_back();
                main_text = g.substr(0, bg_at);
                bg_text = inner.substr(0, inner.size() - 1);
            }
        }

        auto o = split_stamps(main_text);
        // Whitespace-only text between two stamps: the words are spaced by their own segments.
        bool spaced = false;
        for (size_t e = 1; e + 1 < o.size(); ++e) {
            if (e % 2 == 0 && !o[e].empty() && trim(o[e]).empty()) { spaced = true; break; }
        }

        std::vector<Part> parts;
        std::optional<int32_t> prev;
        std::string b;

        auto walk = [&](const std::string& w, bool is_bg) {
            auto segs = split_stamps(w);
            for (size_t m = 0; m < segs.size(); ++m) {
                if (m % 2 == 0) {
                    std::string d = segs[m];
                    if (spaced) {
                        std::string t = trim(d);
                        d = (t.empty() && !d.empty()) ? " " : t;
                    }
                    b += d;
                    if (!parts.empty()) parts.back().text += d;
                } else {
                    int32_t d = lrc_time(segs[m]);
                    if (prev && !parts.empty()) parts.back().dur = d - *prev;
                    parts.push_back(Part{d, 0, "", is_bg});
                    prev = d;
                }
            }
        };

        walk(main_text, false);
        if (bg_text) walk(*bg_text, true);

        std::string plain = remove_ranges(main_text, word_stamps(main_text));
        if (is_credit_line(plain)) continue;

        Line line;
        line.start = c0;
        line.dur = u0 - c0;
        line.text = trim(b);
        line.parts = std::move(parts);
        lines.push_back(std::move(line));
    }

    const size_t n = lines.size();
    for (size_t l = 0; l < n; ++l) {
        if (l + 1 < n) {
            int32_t next_start = lines[l + 1].start;
            Line& a = lines[l];
            if (a.dur == 0) a.dur = std::max(0, next_start - a.start);
            if (!a.parts.empty()) {
                int32_t c = next_start;
                for (const auto& f : a.parts) c = std::max(c, f.start);
                a.parts.back().dur = std::max(0, next_start - a.parts.back().start);
                a.dur = std::max(0, c - a.start);
            }
        } else {
            Line& a = lines[l];
            int32_t i = song_ms - a.start;
            if (a.dur == 0 && i > 0) a.dur = i;
            if (!a.parts.empty()) {
                int32_t u = song_ms - a.parts.back().start;
                if (u > 0) a.parts.back().dur = u;
            }
        }
    }

    auto it = meta.find("offset");
    if (it != meta.end()) {
        double parsed = std::strtod(it->second.c_str(), nullptr);
        int32_t off = static_cast<int32_t>(parsed * 1000.0);
        for (auto& a : lines) {
            a.start -= off;
            for (auto& p : a.parts) p.start -= off;
        }
    }
    return lines;
}

std::vector<Line> parse_plain(const std::string& text) {
    std::vector<Line> out;
    size_t at = 0;
    while (at <= text.size()) {
        size_t nl = text.find('\n', at);
        Line l;
        l.text = text.substr(at, nl == std::string::npos ? std::string::npos : nl - at);
        out.push_back(std::move(l));
        if (nl == std::string::npos) break;
        at = nl + 1;
    }
    return out;
}

} // namespace lv
