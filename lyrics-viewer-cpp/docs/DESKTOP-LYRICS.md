# The shell's desktop lyrics: how it works

Investigation of `/home/twenty2xtone/shell` (the Vacuited/Caelestia Quickshell fork), written up
next to the C++ port so the two renderers can be compared. Everything below is read from the tree,
not from the docs alone.

## Where it lives

| Path | Lines | Role |
|---|---|---|
| `modules/background/DesktopLyrics.qml` | 1151 | the widget: config, timing, scrolling, styles, surface |
| `modules/background/DesktopLyricsOverlay.qml` | 181 | per-screen wlr-layer-shell overlay window |
| `modules/background/components/LyricsQuickPopover.qml` | 1475 | the settings popover (theme, size, style) |
| `modules/background/lyrics/KaraokeLine.qml` | 546 | one line: rows, word placement, distance effects |
| `modules/background/lyrics/KaraokeWord.qml` | 193 | one word: progress, lift, scale, shader hookup |
| `modules/background/lyrics/InstrumentalDots.qml` | 111 | the break marker |
| `assets/shaders/frag/karaokeword.frag` (+ `.qsb`) | 40 | the per-word fragment shader |
| `plugin/src/Caelestia/Services/lyrics*.cpp` | ~4.2k | engine: parsers, 12 provider families, fetch, cache, translate |
| `modules/nexus/pages/background/DesktopLyricsPage.qml` | — | config UI |

So the *desktop lyric* feature is two layers: a **C++/Qt services engine** (`Lyrics`, `Players`) and
a **pure QML renderer** (the files above). The renderer is what matters for the port.

## Data in

```qml
Lyrics.richLines    // [{ time, endTime, text, isWordSynced, groups:[{text,start,end,
                    //    trailingSpace, syllables:[{text,start,end}]}], bgGroups,
                    //    translation, romanization, agent, oppositeTurn }]
Players.active      // MPRIS: position, rate, isPlaying, trackTitle/Artist/Album, length
```

`effectiveTime = smoothPosition − Lyrics.offset`; `activeDisplayIndex` is the last line whose
`time <= effectiveTime`.

## Timing: the position is integrated, not sampled

`DesktopLyrics.qml:200-235, 587-660, 751-760`

- A `FrameAnimation` adds `dt * playbackRate` to `smoothPosition` every frame (~144 Hz), so the
  sweep advances smoothly between MPRIS updates.
- `syncFromPlayer` pulls the raw MPRIS position back into line:
  - not playing, or game mode → snap to raw
  - `|drift| > 1.2 s` → snap
  - `−0.65 < drift < −0.15` → move 12 % of the drift (avoid pulling backwards on a stale value)
  - otherwise → move 25 %
  - if MPRIS hasn't reported a new position (`|Δraw| < 5 ms`) and drift > 2 s → snap (genuine stall)
- A track change or a > 1.2 s jump resets the accumulator.

This is the part the C++ app does not have: it plays a fixed clock. Feeding it a real player means
porting exactly this integrator, including the drift rule.

## Per-word progress — the core of the look

`KaraokeWord.qml:56-121`

```qml
feather   = clamp(14.0 / max(24, wordWidthPx), 0.06, 0.24)   // soft edge, narrower on long words
featherDur= min(0.25, feather * wordDur)
```

`progress` is deliberately **not clamped to [0,1]** — it runs into negative space before the word
and past 1 after it, so the sweep edge keeps moving between words instead of stopping:

| when | progress |
|---|---|
| before the word, in the gap after the previous one | `−approach·(1 − frac)`, `approach = max(feather·1.2, 0.20)` — the edge glides in |
| within `featherDur` of the start | `−feather·1.2·frac` |
| far before | `−1.0` |
| during the word, multi-syllable | character-weighted average of the syllables' own progress |
| during the word, single span | `(t − start) / dur` |
| in the gap to the next word | `1 + exit·frac`, `exit = max(feather·1.2, 0.20)` — the edge glides out |
| past that | `2.0` |
| line already past | `1.0` |

That feathering is why the sweep reads as one continuous motion across a line, whereas the ytm-rs
renderer (and the C++ port) restarts per word from a fixed 0.1-word soft edge.

## The shader

`assets/shaders/frag/karaokeword.frag` — the whole fill is one fragment program over the glyph mask:

```glsl
float edge = mix(-f, 1.0 + f, progress);           // f = clamp(feather, .02, .35)
float fill = 1.0 - smoothstep(edge - f, edge + f, texCoord.x);
float lead = exp(-pow(abs(texCoord.x - edge) / max(f*1.15, .04), 2.0)) * glowBoost;
vec3 rgb   = clamp(mix(unsung, active, fill).rgb + glowColor.rgb * lead * 0.45, 0, 1);
fragColor  = vec4(rgb * a * opacity, a * opacity);  // premultiplied
```

Two things the C++ port approximates with quads and does not have at all:

- the soft edge is per **pixel** and proportional to the word's width, not a fixed fraction
- the glow is a Gaussian **at the sweep frontier** (`leadGlow`), not a blurred copy of the glyph

`glowBoost` is `0.4` by default, halved for background vocals, and feathered to zero over the first
15 % / last 15 % of the line's first and last word (`KaraokeWord.qml:44-54`).

## Motion around the word

`KaraokeWord.qml:128-192`

- **lift**: `y = 0` at rest; `−2.8·scale` while `0 < progress < 1`; `−1·scale` once sung — animated
  with `expressiveFastSpatial` / `expressiveDefaultSpatial` (Material tokens), disabled in game mode
- **scale**: `1.032` while sweeping, `1.0` otherwise, animated with `emphasizedDecel`
- **colour**: white while sweeping (the shader paints it), `sungColor` once `progress ≥ 1`,
  `unsungColor` before; `sungColor` falls back to plain `onSurface` when the accent is darker than
  the text, so a sung word never loses contrast

## Lines and depth

`KaraokeLine.qml:40-110, 200-235`

- `distance` = index − active index; `isActive` at 0, `isPast` below 0
- **opacity by preset**: apple `±1 → 0.52 past / 0.68 upcoming`, deeper `max(0.24, 0.54 − 0.14·(d−1))`;
  minimal `0.50 / 0.25`; editorial `0.42 / 0.56` then `max(0.22, …)`
- **scale**: active `1.0`, one away `inactiveScale1`, further `max(0.68, inactiveScale1 − 0.05)`
- **depth blur** (apple only): `min(0.42, 0.14·|distance|)` — a real blur, not opacity
- **fade edges**: the whole column is masked by a gradient (`layer.effect: Mask`) so lines dissolve
  at the top and bottom instead of being clipped

## Scrolling

`DesktopLyrics.qml:618-680`

```qml
target  = slot.y + slot.height*0.5 - flick.height*focusAnchorRatio
target  = clamp(0, contentHeight - flick.height, target)
snap if: game mode, first layout, or |index - lastIndex| > 4
else    NumberAnimation on contentY { duration: expressiveDefaultSpatial; easing: emphasizedDecel }
        — retargeted whenever the goal moves more than 0.5 px
```

`focusAnchorRatio` follows the configured `verticalAnchor`: 0.5 centre, 0.28 top, 0.72 bottom.

This is a different model from the ytm-rs renderer's jump-and-ease-every-line: here the *container*
scrolls, so all lines move together and only the destination is animated.

## Surface

`DesktopLyricsOverlay.qml`

- `WlrLayershell.layer: Overlay`, `exclusionMode: Ignore`, `keyboardFocus: None`, `mask: Region {}`
  (fully click-through), transparent, opaque surface off, anchored to all four edges
- one window per screen, only when `background.desktopLyrics.enabled && .overlay`
- the widget itself can also live in the background layer (behind windows), which is the default;
  the overlay variant paints above everything
- auto-hide over fullscreen or tiled windows (`autoHideFullscreen`, `autoHideTiled`), glass/blur
  surface behind the text, light/dark colour inversion, duet lines aligned to opposite sides

## What this means for the C++ port

Already shared: the engine's data model (word/syllable timing, agents, translations) is the same
shape as `include/lyrics/model.hpp`; the line-distance idea maps onto the port's `states_`.

Missing from the C++ viewer, in order of visual weight:

1. **Feathered, syllable-weighted progress** — `KaraokeWord.qml:59-119`. Needs extended progress,
   per-word feather, syllable weighting, and the gap gliding. This alone removes the per-word
   "restart" the port still has.
2. **The word shader** — a fragment program over the glyph quads instead of gradient vertex colours,
   giving per-pixel edges and the frontier glow.
3. **Word lift + 3.2 % scale** — cheap once progress exists.
4. **Line distance opacity / scale / depth blur and edge fade** — the port has `dim_alpha` and a
   whole-line scale, but no per-distance ramp, no blur, no mask.
5. **Position integration with drift correction** — `syncFromPlayer`, if the app is ever to follow a
   real player rather than its own clock.
6. **A layer-shell overlay window** — SDL2 has no wlr-layer-shell. Options: a Wayland client that
   binds `zwlr_layer_shell_v1` directly, `gtk-layer-shell`, or keep the app a normal window and let
   the compositor rule place it. This is a host-architecture decision, not a renderer one.

Note the two renderers are genuinely different designs, not two versions of one: ytm-rs sweeps inside
each word with a fixed soft edge and eases every line's own offset; the shell glides a continuous
edge across word boundaries, feathers it by word width, and scrolls the whole container. Porting the
shell's behaviour would *replace* the port's sweep model, not extend it — worth deciding explicitly
before starting.
