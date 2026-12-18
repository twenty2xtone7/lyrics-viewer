# Lyrics viewer — extracted from ytm-rs

The lyrics engine and the visual lyrics viewer of [ytm-rs](https://github.com/grapedjuice/ytm-rs),
extracted so they build and run on their own. The renderer is a Rust/egui port of the Better
Lyrics extension's karaoke renderer (`@braccato/core` 1.16: `engine.js`, `inject.js`,
`instrumental.js`, `lyrics.css`, `variables.css`).

**12,996 lines are byte-identical copies** of the original files (SHA-256 checked; see
`EXTRACTION.md`). Nothing in the renderer, the parsers, the easing, the layout or the animation
timing was rewritten. What is *not* identical is listed there file by file.

```
cargo test -j3                       # 129 unit tests + 3 render smoke tests
cargo build --release -j3            # -> target/release/lyrics-viewer
```

## Layout

| Path | Lines | Role |
|---|---|---|
| `src/ui/karaoke.rs` | 4,280 | **The viewer.** Layout, karaoke sweep, letter wave, glow, scrolling, breaks, credits. Verbatim. |
| `src/lyrics.rs` | 2,782 | **The engine.** `Lyrics`/`Line`/`Part` models, `Provider`, sync derivation, TTML/QRC/LRC/YRC/plain parsers, instrumentals, credits, LRC export, and the API client. Verbatim. |
| `src/preset.rs` | 2,191 | `LyricStyle` (≈120 tokens), `Preset`, colour parsing, preset registry. Verbatim. |
| `src/theme.rs` | 1,954 | Fonts (bundled faces, fallbacks, metrics via `skrifa`), colour math, easing/anim helpers, Lucide icons. Verbatim. |
| `src/ui/lyric_prefs.rs` | 382 | The listener's settings and **`Clock`**, the jitter-free playback clock. Verbatim. |
| `src/ui/autoscroll.rs` | 745 | Flick/inertia scroll handling used by the viewer. Verbatim. |
| `src/lyrics_cache.rs` | 316 | On-disk lyrics cache (one gzip per song, LRU cap). Verbatim. |
| `src/bidi.rs` | 180 | Right-to-left lyric ordering for egui. Verbatim. |
| `src/open.rs` | 166 | Opening a link in the desktop's browser (Unison credit). Verbatim. |
| `src/ui/shell.rs` | 67 | `vgradient`, `gradient`, `overlay_light`, `load_factor` — copied function for function. |
| `src/ui/widgets.rs` | 143 | The line's right-click menu — `context_popup`, `menu_body`, `menu_action`, `menu_row`, `popup_extras`, `icon_at` — copied function for function. |
| `src/ui/mod.rs`, `src/lib.rs` | — | Module tree and `unix_secs`. |
| `src/i18n.rs`, `src/shader.rs`, `src/downloads.rs`, `src/turnstile.rs` | — | **Adapters**, not original code. See below. |
| `assets/fonts/` | — | The original fonts, byte for byte: Inter ×5, DM Sans, Figtree, Google Sans Flex, Instrument Sans, Lucide. |
| `assets/themes/presets/` | — | All 30 theme JSON files the renderer reads. |
| `assets/themes/covers/` | — | The presets' thumbnails. |
| `build.rs` | — | The original's preset/cover embedding, unchanged in behaviour. |
| `src/main.rs` | — | The app: song, theme picker, transport, text size/anchor/follow. |
| `tests/render_smoke.rs` | — | Headless proof: the real `View` draws the real TTML fixture for every theme. |

## How the rendering pipeline works

One frame is `karaoke::View::show(ui, Frame)`. `Frame` carries everything the drawing may
depend on: the `&Lyrics`, a `key` hashing song/source/decorations/settings, the romanization
and translation per line, the audible position `t`, `playing`, `now`, the rect, the theme's
`&LyricStyle`, the accent, and `Own` (the listener's overrides).

1. **Resolve the look** (`Cfg::new`). Every `LyricStyle` value becomes points: the font size is
   `font_rem` by window width (or `font_vw`/`font_vw_steps`, `clamp()`ed), multiplied by the
   listener's `scale` and rounded to whole points — a new size would otherwise add a second copy
   of every glyph to the font atlas, which only grows. `rem` scales with it, so padding,
   letter-spacing, glow radius and translation size keep the theme's proportions. The result is
   cached under `CfgKey` and rebuilt only when one of its inputs changes.
2. **Lay out** (`relayout`, cached under `layout_key`). Lines become `Block`s: tokens are split
   on whitespace with time pro-rated by character count, grouped so words between spaces never
   wrap unless the group exceeds 20 characters, flowed into rows (`Align` per singer), balanced
   (`text-wrap: balance`) if the theme asks, and marked with `Word.pos`/`w`/`h` for the sweep.
   Instrumental breaks become `Block`s too. Credits (songwriters, Unison) are appended last.
3. **Select and exit** (`tickView`'s per-line loop). With the clock `t` shifted by
   `RICHSYNC_OFFSET` (150 ms) or `LINE_OFFSET` (115 ms), each line is `selected` while
   `t + early >= start && t < end`; leaving a line stamps `exit` (unless the clock jumped), which
   drives the fade-back, the shrink and the exit slide for `exit_fade`/`scale_secs`/`line_exit`.
4. **Scroll.** The target line is found at `t + scroll_offset` (0.5 s ahead) within
   `early_scroll`; its block's `top` sets the scroll. Each line eases from where it was with
   `cubic-bezier(0.86, 0, 0.2, 1)` over `scroll_secs`, further lines taking longer
   (`scroll_curve`, or `scroll_secs + i * below_step`). Reader scrolling detaches the view for
   25 s (`USER_SCROLL_RESUME`); leaving it eases back to the current line.
5. **Paint a line** (`paint_words`). The dim copy is a galley; the lit copy is a mesh. For each
   glyph, `word_glyphs` applies the letter wave (per-letter lift and scale, from
   `letter_waves`/`letter_float`), the word group's wobble, the word bounce, the rise and the
   resting scale — all about the glyph's or the word's own centre — then `push_quad` slices the
   glyph rect at the gradient's cut points and interpolates vertex alpha, so the soft edge is
   exact and never a box. `lit_gradient` decides the geometry: word box, letter index space
   (`X = letter + (x - left) / width`), or mirrored for RTL.
6. **Glow.** Lit glyph pixels are blurred on the CPU: `Coverage` keeps the font atlas's alpha
   only, `rasterize_glow` runs a separable Gaussian (σ = radius / 2) over just the glyph quads'
   bounds, and the result lives in a recycled texture slot (`Slot`, `upload`, `recycle`) drawn
   behind the lit mesh. Radius decays over `max(glow_ratio × dur, glow_min_secs)` with the theme's
   `glow_ease` — the `drop-shadow(0 0 0.8rem)` of the extension, never a rectangular shadow.
7. **Ornaments.** Aura (a soft ellipse behind the active line), the marker bar beside it, hover
   box, edge fades, and the break's own animation (`paint_instrumental`: the Better Lyrics note
   filled by a travelling wave, Apple's three dots, the closing ring, or a pulsing glyph).

## How playback reaches the visuals

`lyric_prefs::Clock::tick(pos, playing, now, speed)` is the single entry point:

- paused, or just resumed: the shown time is the audio position;
- playing: it predicts `shown + dt × speed` from the wall clock, and if the audio is off by more
  than 250 ms (a seek) it snaps; otherwise it eases toward the audio at `(dt × 6).min(1)` and
  **never moves backwards** — the output device hands over audio in ~40 ms blocks, so the raw
  position steps.

The panel then subtracts the listener's offset
(`global + per-song + word_trim|line_trim`) and passes the result as `Frame::t`. Everything
downstream — line selection, the active word, the sweep, the glow, the scroll target — is a
pure function of `t`, `now` and the `View`'s own state. The view returns `Out { seek, animating,
user_scrolling, active_h, copied }`: a click on a line seeks, `animating` asks for the next
frame, `active_h` sizes the mini card.

## Word-level synchronisation

`Lyrics::sync` is derived from the lines (`derive_sync`): `Sync::Word` if any sung line has a
part with a duration, `Sync::None` if every line starts at zero, else `Sync::Line`.

For each word, `word_look` returns this frame's lit opacity plus the gradient's start and end in
fractions of the word: `p = (e + d × sweep_lead) / (d × sweep_ratio)` running the edges from
`(-0.2, 1.4)` to `(-0.1, 1.5)` over 1.6× the word's duration, 10 % ahead of it — so a word lights
across its own length, not at a single instant. `Fill::Line` and `Fill::Word` replace the sweep
with a whole-line or per-word flip; `w.line_synced` words fade with `line_fade`. Held words
(`long`, > 1.5 s) swell their letters by `letter_wave.emphasis` and take `long_glow_alpha`.

## Dependencies

Runtime: `egui`/`eframe` 0.37 (the renderer's canvas), `serde`/`serde_json` (presets, cache),
`unicode-bidi` (RTL), `unicode-normalization` (search normalisation in the engine),
`roxmltree` (TTML/QRC), `skrifa` (font metrics and coverage), `sys-locale`, `log`,
`reqwest`/`tokio` (the original lyrics client), `flate2` (the cache), `base64` (JWT),
`memmap2` (font files), `dbus` on Linux (system accent). Dev: `egui_system_font_provider`,
`image`. Build: `build.rs` embeds the presets and covers, as the original does.

## What is excluded, and why

The task was the *viewer*: the engine that turns lyrics into what is on screen, and its drawing.
The application shell around it is not extracted — the now-playing overlay, tabs, comments, the
audio decoder and DSP chain, the queue, playlists, search, downloads, scrobbling, the Jam relay,
the Spotify transfer, and the OpenGL glass/frost shaders.

Four modules are **adapters written for this package**, not original code. Each stands in for
something the viewer only calls across a boundary, and each is marked as such in its own header:

- `src/i18n.rs` — the original looks messages up with Fluent over `locales/`. `tr!` keeps its
  shape (`text`, `format`, `arg`); the handful of ids the viewer asks for are inlined in English.
- `src/shader.rs` — `Frost` and `frost` keep their signatures. The GL pipeline behind them is
  not extracted, so `glass_ready()` is `false`, and `frost` returns at the same first guard the
  original checks — the path a build without a glass renderer takes.
- `src/downloads.rs` — `set_lyric_choice` / `lyrics_retimed` are inert: the download manager is
  not part of the viewer.
- `src/turnstile.rs` — the Cloudflare challenge is solved in a child webview in the original.
  `obtain` reports it unavailable, which `lyrics::Client` handles exactly as it handles a failed
  challenge.

The panel that hosts the renderer in the app (`src/ui/nowplaying.rs`: `lyrics_panel`, `synced`,
`plain_lyrics`, `decorations`, `panel_motion`) is app glue over `App` — playback status, the
lyrics fetch, the tab animation. `src/main.rs` builds the same `Frame` it would and
calls the same `View::show`, so the renderer is exercised without it.

## Verification

- `cargo test -j3` — the **original unit tests**, carried over inside the copied files:
  129 tests, 124 passed, 5 ignored (`rtl_word_positions` and the golden-image tests need a
  display). They cover the parsers, `derive_sync`, instrumentals, the LRC writer, the bezier
  solver against CSS `ease` reference values, slot recycling, RTL word order, and that a paused
  view stops asking for frames.
- `cargo test --test render_smoke` — the real `View` drawing the real TTML fixture headlessly:
  syllable-timed, line-timed, and every one of the 30 bundled themes.
- `cargo build --release -j3` — builds `target/release/lyrics-viewer`; opening its window needs
  `WAYLAND_DISPLAY` or `DISPLAY`.

See `EXTRACTION.md` for the byte-level fidelity table and the exact list of differences.
