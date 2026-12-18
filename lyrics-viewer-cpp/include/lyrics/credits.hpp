#pragma once
#include <string>
#include <vector>

namespace lv {
// "Label: names" credit lines that some providers put in the lyrics (src/lyrics.rs:1375-1444).
bool is_credit_line(const std::string& t);
std::vector<std::string> split_names(const std::string& t);
std::vector<std::string> writers_on(const std::string& t);
std::vector<std::string> dedup(std::vector<std::string> names);
// The writers named in an LRC's [au:]/[lr:] tags and credit lines (src/lyrics.rs:1627-1649).
std::vector<std::string> lrc_songwriters(const std::string& text);
} // namespace lv
