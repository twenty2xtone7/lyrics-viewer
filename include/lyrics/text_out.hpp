#pragma once
#include <string>
#include "lyrics/model.hpp"

namespace lv {
// The words, a sung line each (src/lyrics.rs:368-370).
std::string plain_words(const Lyrics& l);

// A line's words as shown: timed words joined, then the background vocals (src/lyrics.rs:375-383).
std::string line_words(const Line& l);

// The lyrics to copy: a line each as shown (src/lyrics.rs:386-388).
std::string copy_text(const Lyrics& l);

// Lyrics as LRC, a [mm:ss.xx] line each (src/lyrics.rs:337-365).
std::string to_lrc(const Lyrics& l, int32_t shift_ms);
} // namespace lv
