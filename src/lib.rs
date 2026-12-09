//! Extracted lyrics engine and Better Lyrics karaoke viewer.
//!
//! Files copied verbatim from the original application are marked in
//! `EXTRACTION.md`; the modules listed there as adapters are the only ones
//! written for this package.

pub mod bidi;
pub mod downloads;
pub mod i18n;
pub mod lyrics;
pub mod lyrics_cache;
pub mod open;
pub mod preset;
pub mod shader;
pub mod theme;
pub mod turnstile;
pub mod ui;

/// Milliseconds since 1970, by the system clock.
pub fn unix_ms() -> u64 {
    std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_millis() as u64)
}

/// Seconds since 1970, by the system clock.
pub fn unix_secs() -> u64 {
    unix_ms() / 1000
}
