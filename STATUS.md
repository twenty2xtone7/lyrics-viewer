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
| 3 | `LyricStyle` (all ~120 tokens + Rust defaults), preset JSON loader (30 themes), colours, CSS `cubic-bezier` | 4 |
| 4 | `text/galley` — per-glyph layout from ImGui's atlas (position, size, UV, advance) | (covered by 5) |
| 5a | `ui/karaoke` — block layout, word flow + centring, active-line selection (150/115 ms leads), eased scroll, word sweep, line scale, wobble, instrumental breaks | 3 |
| 6a | App shell: fixed 340 px panel, song/theme pickers, transport, text size/padding/anchor/font, letter-wave toggle | — |

`./build/tests/lv_tests` → **28 test cases, 148 assertions, all passing**, including:
the real 32 KB Unison fixture parsing to the same first part start (1640 ms) and line text
("Hey, boy"); the enhanced-LRC vectors; all 30 themes parsing; CSS `ease` reference values;
and a headless render pass that lays every line out and emits a partially-lit sweep.

Vendored so a configure needs no long clones: `third_party/nlohmann/json.hpp` (3.11.3),
`third_party/pugixml` (1.14). ImGui comes from FetchContent (pinned `v1.91.5`).

## The sweep

`Frame::letter_wave` defaults to **false**: the lit gradient is computed across the *word's*
box, so a word wipes as one unit. Setting it true reproduces the extension's letter-index
space (`X = letter + (x - left) / width`), where letters light one at a time — the behaviour
that looked wrong on screen. The app has a **Letter wave** checkbox so the two can be compared
without a rebuild.

## The two animations, traced to the Rust

| Behaviour | Rust | C++ |
|---|---|---|
| Scroll target (`computeActiveLinesScrollTop`: centre of the sung lines, clamped to the anchor line and the content) | `karaoke.rs:1561-1589` | `View::show`, same clamps |
| Jump + record: on a >2 px change push `ScrollAnim { start, delta, active }` and move `scroll_top` | `:1593-1596` | same |
| Per-line offset `dy = Σ delta * (1 - scroll_ease(p))` | `:1669-1680` | paint loop |
| Duration `scroll_duration(rel, delta)` = above `750 + min(i,6)*20` ms, below `750 + ln(i+2)*80 + (i+1)*20` ms, plus `scroll_secs - 0.75`; theme `scroll_curve` replaces it | `:2211-2222`, `:1673-1677` | `scroll_duration` / `curve_duration` |
| Curve `--blyrics-lyric-scroll-timing-function`, default `cubic-bezier(0.86, 0, 0.2, 1)` | `:94`, `:1668` | `scroll_ease` from `LyricStyle::scroll_ease` |
| Line exit stamp (`exit`, `exit_t`) when a line stops being selected | `:1445-1455` | selection loop |
| Lit layer fading after exit: `lerp(1, sung_fade.alpha_or_0, EASE((now-exit-delay)/exit_secs))` | `:2430-2444`, `:433` | paint loop, `lit_line` |
| Sung words settling to `sung_fade` after their own end | `:2456-2459` | paint loop, `word_lit` |

`scroll_secs`, `scroll_ease`, `scroll_curve`, `exit_fade`, `sung_fade` all come from the theme
(`LyricStyle`), so a preset that changes them changes the port too.

Timing is asserted, not eyeballed: a line change settles by frame 52 (0.83 s) and is still short
of its resting place at frame 20; the light is half faded at 0.25 s and gone by 0.96 s.

## Not started

- **Phase 2c** — QRC parser (`src/lyrics.rs:1655-1916`).
- **Phase 5b** — the glow (CPU separable Gaussian over the font atlas's coverage, textured and
  cached per word), the instrumental note's travelling wave (currently a static note glyph),
  per-line blur, hover, credits block, translations/romanization rows.
- **Phase 6** — `--dump-frame` parity harness in both binaries (the numbers-only check the plan
  makes the acceptance bar), packaging.
- Fonts are loaded as a single Inter ExtraBold face at one size: `LyricStyle.font`/`weight`
  selection and the 5 bundled families are not wired to the renderer yet.

## Notes for whoever continues

- `parse_ttml` uses `parse_ws_pcdata`: pugixml drops whitespace-only text nodes by default, and
  TTML uses them as the spaces between timed spans. Without it "Hey, boy" becomes "Hey,boy".
- The model keeps milliseconds (`Line::start` is `int32_t`); `ui::Block`/`ui::Word` are in
  **seconds**, converted in `View::relayout`. Mixing the two silently disables the active line.
- roxmltree compares **local** names, so `attr()`/`is()` in `parse_ttml.cpp` strip the prefix;
  pugixml is namespace-agnostic, which is why the Rust `bind_prefixes` has no equivalent here.
- `descendant()` exists because roxmltree's `descendants()` finds `<songwriters>` inside
  `<iTunesMetadata>`, not only under `<metadata>`.
