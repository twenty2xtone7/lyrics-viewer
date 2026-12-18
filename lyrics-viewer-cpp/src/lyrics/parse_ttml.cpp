#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "lyrics/credits.hpp"
#include "lyrics/instrumentals.hpp"
#include "lyrics/parse.hpp"
#include "pugixml.hpp"

namespace lv {
namespace {

// roxmltree compares LOCAL names (a.name()); pugixml keeps the prefix, so strip it.
const char* local(const char* name) {
    const char* colon = std::strchr(name, ':');
    return colon ? colon + 1 : name;
}

bool is(pugi::xml_node n, const char* name) {
    return n.type() == pugi::node_element && std::strcmp(local(n.name()), name) == 0;
}

const char* attr(pugi::xml_node n, const char* name) {
    for (pugi::xml_attribute a : n.attributes()) {
        if (std::strcmp(local(a.name()), name) == 0) return a.value();
    }
    return nullptr;
}

// roxmltree's descendants() includes the node itself.
pugi::xml_node descendant(pugi::xml_node n, const char* name) {
    if (is(n, name)) return n;
    for (pugi::xml_node c : n.children()) {
        pugi::xml_node hit = descendant(c, name);
        if (hit) return hit;
    }
    return {};
}

std::optional<std::string> attr_opt(pugi::xml_node n, const char* name) {
    if (const char* v = attr(n, name)) return std::string(v);
    return std::nullopt;
}

std::string trim(std::string_view s) {
    auto sp = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
    size_t b = 0, e = s.size();
    while (b < e && sp(s[b])) ++b;
    while (e > b && sp(s[e - 1])) --e;
    return std::string(s.substr(b, e - b));
}

bool digits_or_dot(const std::string& s) {
    for (char c : s) {
        if (!((c >= '0' && c <= '9') || c == '.')) return false;
    }
    return true;
}

} // namespace

// `C` (parseTTMLTime): 1.5s / 2m / 1h / 250ms, or h:m:s.fff.
int32_t ttml_time(std::string_view raw) {
    std::string t = trim(raw);
    if (t.empty()) return 0;
    struct Suf { const char* s; double mul; };
    const Suf suffixes[] = {{"ms", 1.0}, {"h", 3600000.0}, {"m", 60000.0}, {"s", 1000.0}};
    for (const auto& sf : suffixes) {
        size_t n = std::strlen(sf.s);
        if (t.size() > n && t.compare(t.size() - n, n, sf.s) == 0) {
            std::string head = t.substr(0, t.size() - n);
            if (!head.empty() && digits_or_dot(head)) {
                return static_cast<int32_t>(std::lround(std::strtod(head.c_str(), nullptr) * sf.mul));
            }
        }
    }
    std::vector<double> s;
    size_t at = 0;
    while (true) {
        size_t c = t.find(':', at);
        std::string part = (c == std::string::npos) ? t.substr(at) : t.substr(at, c - at);
        std::string digits;
        for (char ch : part) {
            if ((ch >= '0' && ch <= '9') || ch == '.') digits.push_back(ch);
        }
        s.push_back(digits.empty() ? 0.0 : std::strtod(digits.c_str(), nullptr));
        if (c == std::string::npos) break;
        at = c + 1;
    }
    double ms = 0.0;
    if (s.size() == 1) ms = s[0] * 1000.0;
    else if (s.size() == 2) ms = std::trunc(s[0]) * 60000.0 + s[1] * 1000.0;
    else if (s.size() == 3) ms = std::trunc(s[0]) * 3600000.0 + std::trunc(s[1]) * 60000.0 + s[2] * 1000.0;
    return static_cast<int32_t>(std::lround(ms));
}

namespace {

// `D`: text of a node and its spans.
std::string span_text(pugi::xml_node n) {
    std::string s;
    for (pugi::xml_node c : n.children()) {
        if (c.type() == pugi::node_pcdata) s += c.value();
        else if (is(c, "span")) s += span_text(c);
    }
    return s;
}

// `U`: a paragraph's (or transliteration's) children as parts and text.
void ttml_parts(pugi::xml_node node, int32_t line_start, std::vector<Part>& parts, std::string& text, bool& timed) {
    std::vector<pugi::xml_node> group;
    for (pugi::xml_node u : node.children()) {
        const char* role = u.type() == pugi::node_element ? attr(u, "role") : nullptr;
        bool bg = role && std::strcmp(role, "x-bg") == 0;
        group.clear();
        if (bg) {
            for (pugi::xml_node c : u.children()) group.push_back(c);
        } else {
            group.push_back(u);
        }
        for (pugi::xml_node m : group) {
            if (m.type() == pugi::node_pcdata) {
                std::string t = m.value();
                if (t.empty()) continue;
                text += t;
                int32_t start = parts.empty() ? line_start : parts.back().start + parts.back().dur;
                parts.push_back(Part{start, 0, t, bg});
            } else if (is(m, "span")) {
                std::string p = span_text(m);
                if (p.empty()) continue;
                const char* b = attr(m, "begin");
                const char* e = attr(m, "end");
                int32_t bs = ttml_time(b ? b : "");
                int32_t en = ttml_time(e ? e : "");
                parts.push_back(Part{bs, en - bs, p, bg});
                text += p;
                timed = true;
            }
        }
    }
    if (!timed) parts.clear();
}

} // namespace

// parseTTMLContent: Apple-style TTML with agents, background vocals, and the
// translations and transliterations in its iTunes metadata.
Ttml parse_ttml(const std::string& raw, int32_t song_ms) {
    const auto empty = [](std::optional<std::string> language) {
        Ttml t;
        t.language = std::move(language);
        return t;
    };

    // roxmltree needed prefixes bound (bind_prefixes); pugixml ignores namespaces
    // entirely, so <ttm:agent> and <agent> are the same node here.
    std::string src = raw;
    for (size_t at = src.find("\\\""); at != std::string::npos; at = src.find("\\\"", at + 1)) src.erase(at, 1);

    pugi::xml_document doc;
    // parse_ws_pcdata: pugixml drops whitespace-only text nodes by default, and TTML
    // uses them as the spaces between timed spans.
    if (!doc.load_buffer(src.c_str(), src.size(), pugi::parse_default | pugi::parse_ws_pcdata))
        return empty(std::nullopt);
    pugi::xml_node tt = doc.document_element();
    if (!tt || !is(tt, "tt")) return empty(std::nullopt);

    pugi::xml_node body;
    for (pugi::xml_node c : tt.children()) {
        if (is(c, "body")) { body = c; break; }
    }
    std::optional<std::string> language = attr_opt(tt, "lang");
    if (!language && body) language = attr_opt(body, "lang");
    if (!body) return empty(language);

    pugi::xml_node head_meta;
    for (pugi::xml_node c : tt.children()) {
        if (!is(c, "head")) continue;
        for (pugi::xml_node m : c.children()) {
            if (is(m, "metadata")) { head_meta = m; break; }
        }
        break;
    }

    // Agents: people and characters are v1, v2, …; anything else sings for everyone.
    std::unordered_map<std::string, std::string> agents;
    if (head_meta) {
        int k = 0;
        for (pugi::xml_node a : head_meta.children()) {
            if (!is(a, "agent")) continue;
            const char* id = attr(a, "id");
            if (!id) continue;
            const char* kind = attr(a, "type");
            std::string type = kind ? kind : "";
            if (type == "person" || type == "character") {
                ++k;
                agents[id] = "v" + std::to_string(k);
            } else {
                agents[id] = "v1000";
            }
        }
    }

    std::vector<pugi::xml_node> ps;
    for (pugi::xml_node d : body.children()) {
        if (!is(d, "div")) continue;
        for (pugi::xml_node p : d.children()) {
            if (is(p, "p")) ps.push_back(p);
        }
    }
    if (ps.empty()) return empty(language);

    std::vector<Line> lines;
    std::unordered_map<std::string, std::vector<size_t>> keys;
    bool word_synced = false;
    for (pugi::xml_node p : ps) {
        const char* begin = attr(p, "begin");
        if (!begin) continue;
        int32_t start = ttml_time(begin);
        const char* end = attr(p, "end");
        int32_t stop = ttml_time(end ? end : "");

        std::vector<Part> parts;
        std::string text;
        bool timed = false;
        ttml_parts(p, start, parts, text, timed);
        word_synced |= timed;

        std::optional<std::string> agent;
        if (const char* a = attr(p, "agent")) {
            auto it = agents.find(a);
            agent = (it != agents.end()) ? it->second : std::string(a);
        }
        if (const char* k = attr(p, "key")) keys[k].push_back(lines.size());

        Line line;
        line.start = start;
        line.dur = stop - start;
        line.text = text;
        line.parts = std::move(parts);
        line.agent = std::move(agent);
        lines.push_back(std::move(line));
    }

    // Translations and transliterations, matched to lines by key.
    pugi::xml_node meta_root;
    if (head_meta) {
        meta_root = descendant(head_meta, "iTunesMetadata");
        if (!meta_root) meta_root = head_meta;
    }
    if (meta_root) {
        pugi::xml_node translations = descendant(meta_root, "translations");
        if (translations) {
            std::optional<std::string> default_lang = attr_opt(translations, "lang");
            for (pugi::xml_node t : translations.children()) {
                if (!is(t, "translation")) continue;
                std::optional<std::string> lang = attr_opt(t, "lang");
                if (!lang) lang = default_lang;
                for (pugi::xml_node item : t.children()) {
                    if (item.type() != pugi::node_element) continue;
                    std::optional<std::string> key = attr_opt(item, "for");
                    if (!key) key = attr_opt(t, "for");
                    if (!key) continue;
                    std::string txt = span_text(item);
                    if (!lang || txt.empty()) continue;
                    auto it = keys.find(*key);
                    if (it == keys.end()) continue;
                    for (size_t i : it->second) lines[i].translations.emplace_back(*lang, txt);
                }
            }
        }
        pugi::xml_node translits = descendant(meta_root, "transliterations");
        if (translits) {
            for (pugi::xml_node t : translits.children()) {
                if (!is(t, "transliteration")) continue;
                for (pugi::xml_node item : t.children()) {
                    if (item.type() != pugi::node_element) continue;
                    std::optional<std::string> key = attr_opt(item, "for");
                    if (!key) continue;
                    auto it = keys.find(*key);
                    if (it == keys.end()) continue;
                    for (size_t i : it->second) {
                        std::vector<Part> parts;
                        std::string text;
                        bool timed = false;
                        ttml_parts(item, lines[i].start, parts, text, timed);
                        if (text.empty()) continue;
                        lines[i].romanization = text;
                        lines[i].timed_roman = std::move(parts);
                    }
                }
            }
        }
    }

    int32_t song = song_ms;
    if (const char* d = attr(body, "dur")) song = ttml_time(d);

    std::vector<std::string> songwriters;
    if (head_meta) {
        pugi::xml_node sw = descendant(head_meta, "songwriters");
        if (sw) {
            for (pugi::xml_node w : sw.children()) {
                if (is(w, "songwriter")) songwriters.push_back(span_text(w));
            }
        }
        for (pugi::xml_node meta : head_meta.children()) {
            if (!is(meta, "meta")) continue;
            const char* key = attr(meta, "key");
            if (!key) continue;
            std::string k = key;
            if (k != "songwriter" && k != "songwriters") continue;
            if (const char* v = attr(meta, "value")) songwriters.push_back(v);
        }
    }

    Ttml out;
    out.lines = insert_instrumentals(std::move(lines), song);
    out.word_synced = word_synced;
    out.language = std::move(language);
    out.songwriters = dedup(std::move(songwriters));
    return out;
}

} // namespace lv
