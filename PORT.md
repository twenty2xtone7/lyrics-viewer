# The C++ lyrics viewer: what was ported, and how

A standalone C++20 port of the karaoke lyric viewer from **`grapedjuice/ytm-rs`** — the Rust/egui
"Better Lyrics" renderer. This document records where the code came from, how it is put together,
what was verified against the original, what broke along the way, and what is still missing.

- Reference tree: `~/lyrics-viewer` (Rust, frozen snapshot; `src/ui/karaoke.rs` 4280 lines)
- Port tree: `~/lyrics-viewer-cpp` (this project)
- Backup of the Rust extraction: `~/backups/lyrics-viewer-rust-20261209.tar.gz`

The rule throughout: **port the original algorithm, do not approximate it.** Every animation below
was traced to a line range in `karaoke.rs` and reproduced with the same constants, curves and
state transitions. Where the port differs, it says so.

---

## 1. Architecture

```
include/
  lyrics/model.hpp        Provider, SyncKind, Sync, Part, Line, Word — the engine's data model
  lyrics/parse.hpp        parse_ttml(), parse_lrc(), Ttml, derive_sync()
  lyrics/*.hpp            credits, instrumentals, lrc_syntax, text_out
  style/preset.hpp        LyricStyle: the ~120 theme fields the renderer reads
  style/motion.hpp        Bezier (cubic-bezier eval), EASE, SCROLL_EASE, lerp
  style/color.hpp         Color32, hex parsing, CSS colour paint()
  text/galley.hpp         Galley/Row/Glyph, layout_text(), paint_galley[_scaled]()
  ui/karaoke.hpp          View: the renderer, its state and per-frame output
src/
  lyrics/parse_ttml.cpp   Apple TTML: agents, x-bg spans, translations, transliteration, timing
  lyrics/parse_lrc.cpp    LRC and enhanced LRC (word stamps)
  lyrics/derive_sync.cpp  SyncKind from the lines themselves, not the provider
  lyrics/instrumentals.cpp break detection ("♪" blocks)
  lyrics/credits.cpp      songwriter / label parsing
  lyrics/lrc_syntax.cpp   [ar:], [ti:], timestamp grammar
  style/preset.cpp        theme JSON → LyricStyle, defaults, 30 bundled presets
  text/galley.cpp         glyph raster layout via the ImGui atlas (stb_truetype metrics)
  ui/karaoke.cpp          layout, selection, scroll, animations, painting  ← the viewer
  app/main.cpp            SDL2 + OpenGL + ImGui host: one window, a clock, a slider
assets/                   30 theme presets, covers, fonts, a TTML test fixture
tests/                    doctest suite (43 cases, 272 assertions)
```

`src/ui/karaoke.cpp` is the port of `karaoke.rs`. Everything else is the supporting engine the
viewer needs: parsing, the style model, and a text layout that matches egui's galley closely
enough for the same geometry.

### The dependency chain

```
TTML/LRC bytes
   → parse_ttml/parse_lrc        Parts with start/dur/text
   → View::relayout              tokens → words → rows → blocks (positions, heights, content_h)
   → View::show, per frame       selection → LineState → WordLook → scroll anims → paint
   → ImDrawList                  glow quads, dim galleys, gradient quads
```

Nothing in the renderer reaches back into parsing, and nothing in parsing knows about layout.
That boundary is the same one `karaoke.rs` keeps.

---

## 2. The rendering pipeline

One frame, in order (all in `View::show`):

1. **Layout** (cached). Keyed by song, font size and width. Produces `Block{top, height, words}`,
   each `Word{x, y, w, h, galley}`. Words come from the timed parts, split into whitespace and
   non-space runs with the part's time pro-rated by character — `splitPartIntoTokens`,
   `karaoke.rs:619-660`. A word preceded by a space advances by
   `max(space advance, 0.25 em) + word_gap_em` (`:741`).
2. **Selection.** The line whose `[start, start+dur)` contains `t + early` is `selected`; when it
   stops being selected it gets `exit = now` and `exit_t = t` (`karaoke.rs:1445-1455`). `exit` is
   kept for `max(exit_fade + delay, scale_secs, line_exit)`, so the fade and the shrink can finish.
3. **Scroll.** `computeActiveLinesScrollTop` (`:1551-1589`) — centre of the sung lines, clamped by
   the last line, the first sung line, and the anchor line; then
   `clamp(0, content_h − view_h)`. A change > 2 px pushes a `ScrollAnim{start, delta, active}`
   and jumps `scroll_top` (`:1593-1597`). `last_scroll` is recorded **only** there.
4. **Per-line scale.** `rest_scale` at rest; entering `rest → active` with `scale_ease` from
   `b.start`; leaving `active → rest` with `scale_exit_ease` from the exit stamp; both over
   `scale_secs` (`:1834-1849`).
5. **Per-word look.** `word_look` (`:2423-2505`): opacity, sweep fractions, glow radius and glow
   alpha, then the `sung_fade` / `bg_sung` / `bg_lit` / `bounce` rest modifiers.
6. **Paint, in three passes** — the original composites one blurred line, then the dim layer, then
   the lit one:
   - pass 1: every lit word's glow, under everything
   - pass 2: every word's resting (dim) copy, sung or not
   - pass 3: every word's lit copy, clipped by its sweep gradient
7. **Offsets.** Each line's screen `y` is `origin + block.top + Σ delta·(1 − scroll_ease(p))` over
   the live `ScrollAnim`s (`:1669-1692`).

---

## 3. How playback reaches the picture

```cpp
struct Frame {
    const Lyrics* lyrics; int key; double t; bool playing; double now;
    ImVec2 size; const LyricStyle* style; ImFont* font;
    std::optional<float> size_px, padding, anchor;
    bool letter_wave; std::optional<ImVec2> click;
};
struct Out { bool animating; std::optional<double> seek; };
```

`t` is the song position, `now` is wall time (both seconds). **Everything that animates is driven
by `now`** — scroll, exit fade, scale, glow tail — while everything that tracks the song is driven
by `t`. That split is the original's, and it is why seeking does not re-run animations: a seek
changes `t`, which flips `selected`, which stamps `exit`/`selected` at the current `now`.

`Out::animating` asks the host for another frame; `Out::seek` is the line the user clicked
(a click inside a block's box returns its `start`).

---

## 4. Word-level synchronisation

For a syllable/word-timed line, each `Part` has `start` and `dur`. The sweep is expressed as
fractions of the word, not pixels:

```
p     = clamp((e + dur·sweep_lead) / (dur·sweep_ratio), 0, 1)     e = t − w.start
start = lerp(SWIPE_START.first, sweep_end.first, p)                 (−0.2 → 1.4)
end   = lerp(SWIPE_END.first,  sweep_end.second, p)                 (−0.1 → 1.5)
```

The 0.1-word gap between the two edges is the soft edge. For each glyph the gradient cuts are
placed in the glyph's own box, so the wipe crosses a letter rather than snapping per word — and
for `letter_wave` words the cuts are placed in *letter index space*
(`xs = a.x + (start·n − i)·wpx`, `:2623`) so the gradient advances letter by letter.

`line_synced` words (no per-word timing) fall back to a line-level fade over `line_fade_secs`, and
`Sync::Line` lyrics light the whole line at once.

---

## 5. Animations, traced

| Behaviour | Rust | Port |
|---|---|---|
| Scroll target + clamps | `:1551-1589` | `View::show` |
| Jump-and-ease per line: `dy = Σ delta·(1 − scroll_ease(p))` | `:1669-1692` | paint loop |
| Scroll duration: above `750 + min(i,6)·20` ms, below `750 + ln(i+2)·80 + (i+1)·20` ms, plus `scroll_secs − 0.75`; theme `scroll_curve` overrides | `:2211-2222` | `scroll_duration` / `curve_duration` |
| Line scale in/out (`scale_ease`, `scale_exit_ease`, `scale_secs`) | `:1834-1849` | paint loop |
| Exit fade of the lit layer: `lerp(1, sung_fade, EASE((now−exit−delay)/exit_fade))` | `:2430-2444` | paint loop |
| Sung-word settle to `sung_fade` | `:2456-2459` | paint loop |
| Glow radius `from·(1 − glow_ease(e/dur))`, `dur = max(dur·glow_ratio, glow_min)`; exit tail over `glow_fade`; `long_glow_alpha`; `GLOW_INVISIBLE` suppression | `:2413-2518` | `glow_radius`, `word_look`, `paint_glow` |
| Letter wave: per-letter lift/scale on the lit copy only | `:1967`, `letter_float` | paint loop |
| Wobble (`rest` transform on the lit copy) | `:2045-2050` | paint loop |
| Sweep fractions (`sweep_end`, `sweep_soft`, `sweep_lead`, `sweep_ratio`) | `:456`, `:2485-2503` | `word_look` |

Two deliberate deviations:

- **Glow compositing.** The Rust blurs the line's glyph mask into a texture (σ = radius/2) and
  draws it once. The port samples the same Gaussian in the draw list: each glyph quad stamped on
  three σ-spaced rings (6/10/14 taps, normal weights). Same convolution, no FBO.
- **Text metrics.** The Rust shapes with skrifa; the port uses the ImGui atlas (stb_truetype).
  Advances round differently by a fraction of a pixel, so pixel-exact parity is not claimed —
  timing, curves, alphas and geometry are.

---

## 6. What was verified, and how

The suite is numeric, not visual. `doctest`, 43 cases / 272 assertions, run by `./build/tests/lv_tests`.

Representative assertions:

| Test | What it pins |
|---|---|
| a line change scrolls smoothly instead of jumping | settles by 0.83 s (825 ms formula), still short of rest at frame 20, ≥ 3 distinct positions |
| a line's light fades out over exit_fade, not at once | 1.0 on the exit frame, monotonic, ~0.5 at 0.25 s, gone by 0.96 s |
| a line shrinks back with scale_exit_ease, not at once | width shrinks ~5 % over `scale_secs`, keeps moving between frames 4 and 16 |
| the dim and lit copies sit on top of each other | left edges within 1 px (regression: 2.60 px ghost) |
| words keep their spaces | gap 3–40 px for TTML space parts *and* enhanced-LRC trailing spaces |
| the view follows the song | `scroll_top` moves > 5 px on each hand-over |
| clicking a line seeks to its start | `Out::seek == blocks[i].start` |
| lit words get their glow halo | drawn extent reaches left of the glyphs only with `glow_rem > 0` |
| the glow decay has no frame-to-frame jumps | max step < 25 % of peak at 60 Hz |
| lyrics start at the left edge | first word of every row at the inline padding |

Several of these were checked for *teeth* by temporarily reintroducing the bug and watching the
test fail: the ghost (2.60 px), the missing auto-scroll (0 px moved), the snapped line scale
(3 assertions fail), the swept-instead-of-wiped words, the dropped spaces.

---

## 7. Bugs found while porting

All of these were in the port, not the original, and each is now covered by a test:

1. **Sweep covered 0.1 of a word.** `sweep_end` defaulted to `SWIPE_END.first`; the original
   defaults to `(SWIPE_START.1, SWIPE_END.1)` = (1.4, 1.5), so the soft edge travels the whole word.
2. **Ghosting after the swipe.** The lit copy was scaled by the line transform while the dim copy
   was not, so during the 166 ms grow-in and the whole exit fade the two sat ~2.6 px apart. Both
   layers now share one transform, as the original's single `Xf` does. Waves/wobble also stop when
   the line exits (`lit.live == false`).
3. **Line scale snapped on exit.** The shrink was instant; now it eases `active → rest` over
   `scale_secs` with `scale_exit_ease`, from the same stamp that drives the fade.
4. **Auto-scroll stopped.** `last_scroll` was recorded every frame, so a line that entered the
   active window early was never "new" when it started. It is recorded only by the scroll now.
5. **Click-to-seek was never wired.** `Out::seek` existed but nothing set it.
6. **Words merged.** The width pass counted the space before each word, the placement pass did not,
   so every word after the first sat one space too far left — "I don'" then "tknowhimwell".
7. **Whole lines invisible.** The resting copy was drawn after the `lit <= 0` guard and after the
   non-active `continue`, so only the sung line painted. Every line paints its dim layer now.
8. **Glow flicker.** Glow was drawn per word inside the word loop, so each word's halo was covered
   by the next word's text and the pattern shifted every frame. Now: all glows, then all dim, then
   all lit.

---

## 8. Build and run

```bash
cmake -S . -B build -G Ninja
cmake --build build -j3
./build/lyrics-viewer          # SDL2 + OpenGL + ImGui window
./build/tests/lv_tests         # 43 cases, 272 assertions
```

Dependencies: SDL2, OpenGL, fribidi, nlohmann/json (vendored), Dear ImGui (FetchContent, v1.91.5),
doctest (FetchContent). Fonts and the 30 theme presets live in `assets/`.

The host app is deliberately minimal: two fixtures (a syllable-timed TTML song and a line-timed
LRC song), a theme picker, a scrubbable clock, and text-size/padding/anchor overrides. It exists to
drive the renderer, not to be a music player.

---

## 9. What is not ported

Honest list of gaps, all in the presentation layer:

- **Line-level glow** (`active_glow`, `hover_glow`, `active_glow_colors`, `hover_glow_sung_only`) —
  the halo around a whole sung line. Off in the classic preset, which is why it is not visible.
- **Background-vocal treatment** beyond `bg`/`bg_lit`/`bg_sung` alphas: no pills, no per-agent
  colours (`agent_glow`, `agent_align`), no duet layout.
- **Translations, transliterations, credits panel, instrumental pill styling, hover states.**
  The TTML parser keeps translations and transliterations in the model; nothing renders them.
- **Bilingual/RTL shaping.** `src/bidi.rs` in the Rust (visual piece reordering for RTL lines) has
  no counterpart; text is laid out left to right.
- **`instrumental_glow`, break scanning animation** — the break draws its "♪" with a progress fill.
- **No audio, no streaming, no network.** The app plays a local clock over a fixture.
- **Skrifa vs stb_truetype**: advances differ by a fraction of a pixel; no per-frame pixel diff
  against the Rust has been run, because the Rust `View` does not expose block offsets. The parity
  claim is about formulas, timing and geometry, not rasterisation.

---

## 10. Provenance

The Rust files this port was written against were copied byte-identically into `~/lyrics-viewer`
before any porting started, and each was checksummed:

| file | lines | sha256 (prefix) |
|---|---|---|
| `src/lyrics.rs` | 2782 | `1cf40bfb40008792` |
| `src/lyrics_cache.rs` | 316 | `597f98a8bf94e6e9` |
| `src/theme.rs` | 1954 | `f4d3a1d804de26e8` |
| `src/bidi.rs` | 180 | `3565ef01f22a7a59` |
| `src/preset.rs` | 2191 | `5d33944f8d39ffa6` |
| `src/ui/karaoke.rs` | 4280 | `8253bb4f4d2a70c1` |
| `src/ui/lyric_prefs.rs` | 382 | `9a33583474c6114d` |
| `src/ui/autoscroll.rs` | 745 | `c12bd4f83fac4f8d` |

`cargo test` on that tree: 124 passed, 5 ignored. The Rust tree is reference-only now; this
project is the working copy.
