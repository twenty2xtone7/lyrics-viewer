//! Minimal message lookup: the original uses Fluent templates over `locales/`;
//! the strings the lyrics viewer asks for are provided here instead.

/// A message, by id.
#[macro_export]
macro_rules! tr {
    ($id:literal) => {
        $crate::i18n::text($id)
    };
    ($id:literal, $($name:ident = $value:expr),+ $(,)?) => {
        $crate::i18n::format($id, &[$((stringify!($name), $crate::i18n::arg($value))),+])
    };
}

/// The value type the `tr!` macro passes for a named argument.
pub type FluentValue<'a> = String;

/// Packs a value for `format` (the original wraps it in `FluentValue`).
pub fn arg<'a>(v: impl std::fmt::Display) -> FluentValue<'a> {
    v.to_string()
}

/// The interface's language (`LL`-style tag).
pub fn current() -> String {
    std::env::var("LANG").ok().and_then(|l| l.split(['.', '_']).next().map(str::to_owned)).unwrap_or_else(|| "en".into())
}

/// Whether the interface reads right to left.
pub fn rtl() -> bool {
    matches!(current().split('-').next().unwrap_or(""), "ar" | "he" | "fa" | "ur")
}

pub fn text(id: &'static str) -> &'static str {
    match id {
        "player-lyrics-from-unison" => "Lyrics from Unison",
        "player-copy-lyric-line" => "Copy line",
        "player-copy-lyrics" => "Copy lyrics",
        "player-lyrics-original-retimed" => "Original (retimed)",
        "ui-system" => "System",
        "ui-mode-light" => "Light",
        "ui-mode-dark" => "Dark",
        _ => id,
    }
}

pub fn format(id: &'static str, args: &[(&'static str, FluentValue<'_>)]) -> String {
    let mut out = match id {
        "player-lyrics-submitted-by" => "Submitted by {name}".to_owned(),
        "player-lyrics-written-by" => "Written by {name}".to_owned(),
        "player-lyrics-written-by-several" => "Written by {names} and {last}".to_owned(),
        _ => id.to_owned(),
    };
    for (k, v) in args {
        out = out.replace(&format!("{{{k}}}"), v);
    }
    out
}
