# Port status

C++ rewrite of `~/lyrics-viewer` (Rust). The plan is
`~/.hermes/plans/2026-12-09_100702-lyrics-viewer-cpp-port.md`.

## Done

| Phase | What | Tests |
|---|---|---|
| 0 | Backup (`~/backups/lyrics-viewer-rust-20261209.tar.gz`), git snapshot of the Rust tree, CMake+Ninja+SDL2+ImGui skeleton, doctest harness | — |
| 1 | `lyrics/model.hpp`, `derive_sync`, `insert_instrumentals`, `line_words`/`copy_text`/`to_lrc` | 8 |
| 2a | LRC: `lrc_syntax` (stamps, `lrc_time`), `parse_lrc` (enhanced word stamps, `[bg:]`, credits, `[offset:]`), `parse_plain`, credit helpers | 3 |
| 2b | TTML: `ttml_time`, `parse_ttml` (agents, background vocals, translations, transliterations, songwriters, instrumentals) | 2 |

`ctest` / `./build/tests/lv_tests` → **21 test cases, 63 assertions, all passing**, including the
real 32 KB Unison fixture (`assets/testdata/unison-hey-boyyy.json`) parsing to the same first
part start (1640 ms) and line text ("Hey, boy") as the Rust parser.

Vendored so a configure needs no long clones: `third_party/nlohmann/json.hpp` (3.11.3),
`third_party/pugixml` (1.14). ImGui comes from FetchContent (pinned `v1.91.5`).

## Not started

- **Phase 2c** — QRC parser (`src/lyrics.rs:1655-1916`): `qrc_content`, `qrc_header`,
  `qrc_syllables`, `assign_singer`, `retime`, `similarity`, `keep_qrc_line`,
  `qrc_songwriters`, `parse_qrc`.
- **Phase 3** — `LyricStyle` (120 fields), presets from `assets/themes/presets/*.json`,
  colour maths, Bezier solver. Needs the `dump_style` binary in the Rust tree first.
- **Phase 4** — font atlas + `Galley` (stb_truetype), font table, glyph parity dump, bidi
  (fribidi).
- **Phase 5** — the renderer itself (`src/ui/karaoke.rs`, 4 280 lines): tokenising, wrapping,
  selection/scroll state, `word_look`/`lit_gradient`/`push_quad`, letter wave, glow Gaussian,
  instrumental breaks, decorations. This is ~70 % of the remaining work.
- **Phase 6** — app shell port (`src/main.rs`), `--dump-frame` parity harness in both binaries,
  packaging.

## Notes for whoever continues

- `parse_ttml` uses `parse_ws_pcdata`: pugixml drops whitespace-only text nodes by default, and
  TTML uses them as the spaces between timed spans. Without it "Hey, boy" becomes "Hey,boy".
- Tailwind of this port: roxmltree compares **local** names, so `attr()` and `is()` here strip
  the prefix. `pugixml` is namespace-agnostic, which is why `bind_prefixes` from the Rust is
  not needed.
- `descendant()` exists because roxmltree's `descendants()` finds `<songwriters>` inside
  `<iTunesMetadata>`, not just under `<metadata>`.
