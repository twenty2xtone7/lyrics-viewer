#include "lyrics/credits.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "lyrics/lrc_syntax.hpp"

namespace lv {
namespace {

using u32 = std::u32string;

u32 decode(std::string_view s) {
    u32 out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp = c;
        size_t n = 1;
        if (c >= 0xF0) { cp = c & 0x07u; n = 4; }
        else if (c >= 0xE0) { cp = c & 0x0Fu; n = 3; }
        else if (c >= 0xC0) { cp = c & 0x1Fu; n = 2; }
        for (size_t k = 1; k < n && i + k < s.size(); ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3Fu);
        out.push_back(cp);
        i += n;
    }
    return out;
}

std::string encode(const u32& s) {
    std::string out;
    for (uint32_t cp : s) {
        if (cp < 0x80) out.push_back(static_cast<char>(cp));
        else if (cp < 0x800) { out.push_back(static_cast<char>(0xC0 | (cp >> 6))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
        else if (cp < 0x10000) { out.push_back(static_cast<char>(0xE0 | (cp >> 12))); out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
        else { out.push_back(static_cast<char>(0xF0 | (cp >> 18))); out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F))); out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
    }
    return out;
}

const std::vector<std::string>& writer_tags() {
    static const std::vector<std::string> t = {"词", "詞", "作词", "作詞", "曲", "作曲", "词曲", "詞曲",
                                               "作词作曲", "作詞作曲", "writtenby", "lyricsby",
                                               "composedby", "lyricist", "composer"};
    return t;
}

const std::vector<std::string>& credit_tags() {
    static const std::vector<std::string> t = {
        "编曲", "編曲", "和声", "和聲", "混音", "吉他", "制作人", "製作人", "演唱", "原唱", "翻唱", "后期", "後期",
        "和音", "录音", "錄音", "策划", "策劃", "伴奏", "美工", "海报", "海報", "旁白", "producedby",
        "arrangedby", "mixing", "mastering", "vocal", "vocals", "guitar", "bass", "drums", "producer", "arranger"};
    return t;
}

// ['词', '詞', '曲', '声', '聲', '音']
const std::array<uint32_t, 6>& credit_suffixes() {
    static const std::array<uint32_t, 6> s = {0x8BCD, 0x8A5E, 0x66F2, 0x58F0, 0x8072, 0x97F3};
    return s;
}

bool contains(const std::vector<std::string>& v, const std::string& s) {
    return std::find(v.begin(), v.end(), s) != v.end();
}

bool ascii_lower(uint32_t c) { return c >= 'a' && c <= 'z'; }

std::string norm_tag(std::string_view t) {
    std::string out;
    for (unsigned char c : t) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
        out.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
    }
    return out;
}

bool is_credit_tag(const std::string& t) {
    if (contains(writer_tags(), t) || contains(credit_tags(), t)) return true;
    u32 cp = decode(t);
    if (cp.size() <= 4 && !cp.empty()) {
        for (uint32_t s : credit_suffixes()) {
            if (cp.back() == s) return true;
        }
    }
    return false;
}

std::vector<std::string> tag_pieces(const std::string& n) {
    u32 cp = decode(n);
    u32 kept;
    kept.reserve(cp.size());
    for (uint32_t c : cp) {
        if (!ascii_lower(c)) kept.push_back(c);
    }
    const std::array<uint32_t, 7> seps = {'/', '&', 0x3001, ',', 0xFF0C, 0x30FB, 0xB7};
    std::vector<std::string> out;
    u32 cur;
    for (uint32_t c : kept) {
        bool sep = false;
        for (uint32_t s : seps) {
            if (c == s) { sep = true; break; }
        }
        if (sep) {
            if (!cur.empty()) out.push_back(encode(cur));
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(encode(cur));
    return out;
}

bool is_credit_label(const std::string& t) {
    std::string n = norm_tag(t);
    if (contains(writer_tags(), n) || contains(credit_tags(), n)) return true;
    auto pieces = tag_pieces(n);
    if (pieces.empty()) return false;
    for (const auto& p : pieces) {
        if (!is_credit_tag(p)) return false;
    }
    return true;
}

bool is_writer_label(const std::string& t) {
    std::string n = norm_tag(t);
    if (contains(writer_tags(), n)) return true;
    if (!is_credit_label(t)) return false;
    for (const auto& p : tag_pieces(n)) {
        if (contains(writer_tags(), p)) return true;
    }
    return false;
}

// (name, rest) of "Label: names", splitting on ':' or the fullwidth '：'.
bool split_label(const std::string& t, std::string& name, std::string& rest) {
    u32 cp = decode(t);
    size_t at = u32::npos;
    for (size_t i = 0; i < cp.size(); ++i) {
        if (cp[i] == ':' || cp[i] == 0xFF1A) { at = i; break; }
    }
    if (at == u32::npos) return false;
    name = encode(cp.substr(0, at));
    u32 after = cp.substr(at + 1);
    size_t b = 0;
    while (b < after.size() && (after[b] == ' ' || after[b] == '\t')) ++b;
    rest = encode(after.substr(b));
    return !name.empty() && !rest.empty();
}

std::string trim(std::string_view s) {
    size_t b = 0, e = s.size();
    auto sp = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f'; };
    while (b < e && sp(s[b])) ++b;
    while (e > b && sp(s[e - 1])) --e;
    return std::string(s.substr(b, e - b));
}

} // namespace

bool is_credit_line(const std::string& t) {
    std::string name, rest;
    if (!split_label(trim(t), name, rest)) return false;
    return is_credit_label(name);
}

std::vector<std::string> split_names(const std::string& t) {
    u32 cp = decode(t);
    std::vector<std::string> out;
    u32 cur;
    for (uint32_t c : cp) {
        if (c == '/' || c == 0x3001 || c == 0xFF0C || c == ',') {
            std::string piece = trim(encode(cur));
            if (!piece.empty()) out.push_back(piece);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    std::string piece = trim(encode(cur));
    if (!piece.empty()) out.push_back(piece);
    return out;
}

std::vector<std::string> writers_on(const std::string& t) {
    std::string name, rest;
    if (split_label(trim(t), name, rest) && is_writer_label(name)) return split_names(rest);
    return {};
}

std::vector<std::string> dedup(std::vector<std::string> names) {
    std::vector<std::string> out;
    for (auto& n : names) {
        std::string s = trim(n);
        if (!s.empty() && std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
    }
    return out;
}

std::vector<std::string> lrc_songwriters(const std::string& text) {
    std::vector<std::string> n;
    size_t at = 0;
    while (at <= text.size()) {
        size_t nl = text.find('\n', at);
        std::string raw = text.substr(at, nl == std::string::npos ? std::string::npos : nl - at);
        at = (nl == std::string::npos) ? text.size() + 1 : nl + 1;

        std::string e = trim(raw);
        if (e.size() >= 2 && e.front() == '[' && e.back() == ']') {
            std::string inner = e.substr(1, e.size() - 2);
            size_t c = inner.find(':');
            if (c != std::string::npos) {
                std::string tag = inner.substr(0, c), val = inner.substr(c + 1);
                if (tag == "au" || tag == "lr") {
                    for (auto& s : split_names(val)) n.push_back(s);
                    continue;
                }
            }
        }
        auto ls = line_stamps(e);
        if (!ls.empty()) {
            std::string o = remove_ranges(e, ls);
            size_t bg = o.rfind("[bg:");
            if (bg != std::string::npos) o = o.substr(0, bg);
            for (auto& s : writers_on(remove_ranges(o, word_stamps(o)))) n.push_back(s);
        }
    }
    return dedup(n);
}

} // namespace lv
