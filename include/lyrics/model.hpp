#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace lv {

// One source of lyrics, in the extension's default priority order
// (src/lyrics.rs:44-67).
enum class Provider {
    BLyricsRich, UnisonRich, BinimumRich, UnisonWord, PortatoRich, NeteaseWord,
    BLyricsSynced, UnisonSynced, BinimumSynced, LrclibSynced, LegatoSynced,
    NeteaseSynced, OriginalRetimed, UnisonPlain, LrclibPlain, NeteasePlain,
    YoutubePlain, MusixmatchSaved,
};

// How finely a provider's lyrics are timed (src/lyrics.rs:69-76).
enum class SyncKind { Syllable, Word, Line, Unsynced };

// How a set of lines is timed, decided from the lines themselves (src/lyrics.rs:181-187).
enum class Sync { None, Line, Word };

// A timed piece of a line: a syllable, a word or several words (src/lyrics.rs:189-197).
struct Part {
    int32_t start = 0;
    int32_t dur = 0;
    std::string text;
    // Background vocals, shown on their own row under the line.
    bool bg = false;
};

// src/lyrics.rs:199-221.
struct Line {
    int32_t start = 0;
    int32_t dur = 0;
    std::string text;
    // Empty for line-synced and plain lyrics.
    std::vector<Part> parts;
    // Singer: "v1", "v2", … or "v1000" for everyone.
    std::optional<std::string> agent;
    // A gap of more than five seconds nobody sings over.
    bool instrumental = false;
    // Translations shipped with the lyrics, by language.
    std::vector<std::pair<std::string, std::string>> translations;
    // Romanization shipped with the lyrics, and its timing when it has some.
    std::optional<std::string> romanization;
    std::vector<Part> timed_roman;

    [[nodiscard]] int32_t end() const { return start + dur; }
};

// Unison asks every app to credit it and the lyrics' submitter (src/lyrics.rs:236-252).
struct UnisonCredit {
    std::string video_id;
    // submitter.displayName and submitter.keyId.
    std::optional<std::pair<std::string, std::string>> submitter;

    [[nodiscard]] std::string song_url() const {
        return "https://unison.betterlyrics.org/song/" + video_id;
    }
    static std::string submitter_url(const std::string& key_id) {
        return "https://unison.betterlyrics.org/curator/" + key_id;
    }
};

// src/lyrics.rs:223-234.
struct Lyrics {
    std::vector<Line> lines;
    Sync sync = Sync::None;
    Provider provider = Provider::YoutubePlain;
    // Language the source says the lyrics are in.
    std::optional<std::string> language;
    std::vector<std::string> songwriters;
    std::optional<UnisonCredit> unison;
};

} // namespace lv
