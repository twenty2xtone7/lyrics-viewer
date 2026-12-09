# Extraction fidelity

Compared against `grapedjuice/ytm-rs` (clone at `/home/twenty2xtone/.hermes/cache/scratch/ytm-rs-repo`).

`cargo test -j3` → **124 passed, 0 failed, 5 ignored**; `cargo test --test render_smoke` → **3 passed**.

## Byte-identical files

| Extracted | Original | Lines | SHA-256 (first 16) | |
|---|---|---:|---|---|
| `src/bidi.rs` | `src/bidi.rs` | 180 | `3565ef01f22a7a59` | identical |
| `src/preset.rs` | `src/preset.rs` | 2191 | `5d33944f8d39ffa6` | identical |
| `src/theme.rs` | `src/theme.rs` | 1954 | `f4d3a1d804de26e8` | identical |
| `src/lyrics.rs` | `src/lyrics.rs` | 2782 | `1cf40bfb40008792` | identical |
| `src/lyrics_cache.rs` | `src/lyrics_cache.rs` | 316 | `597f98a8bf94e6e9` | identical |
| `src/ui/karaoke.rs` | `src/ui/karaoke.rs` | 4280 | `8253bb4f4d2a70c1` | identical |
| `src/ui/lyric_prefs.rs` | `src/ui/lyric_prefs.rs` | 382 | `9a33583474c6114d` | identical |
| `src/ui/autoscroll.rs` | `src/ui/autoscroll.rs` | 745 | `c12bd4f83fac4f8d` | identical |
| `src/open.rs` | `src/open.rs` | 166 | `10904f0f24515d18` | identical |

**12,996 lines copied byte for byte.** No edit, no reformat, no rename: the tests inside these files are the originals and they pass.

## Function-level extraction (verbatim bodies, trimmed modules)

| Extracted | From | Copied verbatim | Left behind |
|---|---|---|---|
| `src/ui/shell.rs` | `src/ui/shell.rs` | `vgradient`, `gradient`, `overlay_light`, `load_factor`, `BG_SPEED`, `BG_BRIGHTNESS` | sidebar, top bar, player bar, queue drawer, toasts, page backgrounds, `smooth_vgradient`, `picture_wash` |
| `src/ui/widgets.rs` | `src/ui/widgets.rs` | `context_popup`, `popup_extras`, `menu_body`, `widest_id`, `menu_divider`, `menu_action`, `menu_choice`, `menu_row`, `icon_at`, `named` | cards, rows, covers, search, toasts, dialogs, `song_menu`, ratings |

Two edits were unavoidable in `ui/widgets.rs`, both inside `menu_row`/`icon_at` and both
removals of a call into a subsystem that is not here:

- `menu_row` dropped its `unlike: Option<&Track>` parameter and the `super::ratings::` gesture
  branch that used it (`like_gesture`, `unlike_heart`, `unlike_hint`); `activate` became
  `response.clicked()`. The row's layout, hover fill, separator, icon position, slide-in and
  hover slide are untouched.
- `icon_at` dropped its per-theme vector-icon branch (`super::vector::paint`) and the
  parametric heart; the font path — including the ink-bounds centring and the play triangle's
  `+0.083 size` nudge — is untouched.

## Modules written for this package (not original code)

| File | Replaces | Behaviour |
|---|---|---|
| `src/i18n.rs` | `src/i18n.rs` (Fluent + `locales/`) | `tr!` keeps its shape; the ~10 ids the viewer asks for resolve to English. |
| `src/shader.rs` | `src/shader.rs` glass pipeline | `Frost`/`frost` signatures kept; `glass_ready()` is `false`, so `frost` returns at the original's first guard — the no-glass path. |
| `src/downloads.rs` | `src/downloads.rs` | `set_lyric_choice`/`lyrics_retimed` are no-ops. |
| `src/turnstile.rs` | `src/turnstile.rs` (child webview) | `obtain` returns an error, which `lyrics::Client` already handles as a failed challenge. |
| `src/lib.rs`, `src/ui/mod.rs` | `src/main.rs` module tree | includes `unix_secs`/`unix_ms`, copied from `main.rs`. |
| `build.rs` | `build.rs` | `theme_presets`/`theme_covers` carried over unchanged in behaviour. |
| `src/main.rs` | `src/ui/nowplaying.rs` (host) | Builds the same `Frame` the panel builds and calls `View::show`. |
| `tests/render_smoke.rs` | — | Headless drawing proof. |

## What could not be extracted exactly, and why

1. **The GL glass/frost shaders** (`install_glass`, `draw_frost`, the Kawarp/backdrop shaders).
   They are an OpenGL program built against `eframe::egui_glow`, used for the menu/popup frost
   and the now-playing backdrop — neither of which the lyrics panel itself draws. `frost` keeps
   its signature and returns; themes that set `glass.instrumental` therefore get the opaque tint
   the original gives them on a renderer without glass.
2. **The Turnstile webview** (`wry` + `tao`). It exists only so the *client* can obtain a JWT
   for the Better Lyrics API. The viewer never calls it; `lyrics::Client` is present verbatim and
   degrades exactly as it does when the challenge cannot be solved.
3. **The host panel** (`nowplaying::synced`/`plain_lyrics`/`decorations`/`panel_motion`). It is a
   thin wrapper reading `App` fields — `app.audio.status.position_smooth()`,
   `app.lyric_prefs`, `app.look()`, `app.fullscreen`. Reproducing it byte for byte would mean
   extracting the audio engine and the whole `App`. `src/main.rs` performs the same
   five steps it does (clock → offset → decorations → `Frame` → `show`) so the renderer runs
   unchanged.
4. **The Fluent locale catalogues.** Not needed for the renderer to draw; string ids are inlined.
5. **`egui` 0.37's `epaint` is patched in the original** (`vendor/epaint`, RTL shaping in
   `text_layout.rs`, noted in `Cargo.toml`). The patch is *not* applied here. It affects
   right-to-left line shaping at the egui level; `src/bidi.rs` — which does the word ordering the
   viewer relies on — is present and its own RTL tests pass. A pixel-identical RTL paragraph in
   mixed scripts could differ from the original build without that patch.

Nothing else was simplified. The timing constants, the bezier solver, the sweep geometry, the
letter wave, the wobble, the bounce, the glow's Gaussian and its caching, the scroll curve, the
credit handling, the break animations and the theme token surface are the originals.
