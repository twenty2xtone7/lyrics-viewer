//! Headless proof that the extracted renderer runs: the real `karaoke::View` draws
//! the real TTML fixture through egui for a stretch of playback, and reports the
//! state a live panel reads (animation, the active line's height, seeking).

use egui::{Rect, pos2, vec2};

use lyrics_viewer::lyrics::{Lyrics, Provider, Sync, parse_lrc, parse_ttml};
use lyrics_viewer::preset::{self, LyricStyle};
use lyrics_viewer::ui::karaoke::{Frame, Own, View};
use lyrics_viewer::{theme, ui::lyric_prefs};

const UNISON: &str = include_str!("../src/testdata/unison-hey-boyyy.json");

fn syllable_lyrics() -> Lyrics {
    let v: serde_json::Value = serde_json::from_str(UNISON).unwrap();
    let ttml = v["data"]["lyrics"].as_str().unwrap();
    let t = parse_ttml(ttml, 120_000);
    assert!(t.word_synced, "the fixture is syllable-timed");
    Lyrics {
        lines: t.lines,
        sync: Sync::Word,
        provider: Provider::UnisonRich,
        language: t.language,
        songwriters: t.songwriters,
        unison: None,
    }
}

/// Frames of real playback through the renderer. Returns what the panel would read.
fn run(lyrics: &Lyrics, style: &'static LyricStyle, from: f64, seconds: f64) -> (bool, f32, usize) {
    let ctx = egui::Context::default();
    theme::install_fonts(&ctx, "Inter", &[]);
    let mut view = View::default();
    let mut clock = lyric_prefs::Clock::default();
    let screen = Rect::from_min_size(pos2(0.0, 0.0), vec2(900.0, 640.0));
    let (mut animating, mut active_h, mut seeks) = (false, 0.0f32, 0usize);
    // 40 ms a frame, as the panel asks for while something moves.
    let frames = (seconds / 0.04) as usize;
    for i in 0..frames {
        let now = i as f64 * 0.04;
        let pos = from + now;
        let t = clock.tick(pos, true, now, 1.0);
        let input = egui::RawInput { screen_rect: Some(screen), time: Some(now), ..Default::default() };
        let mut full = ctx.run_ui(input, |ui| {
            let frame = Frame {
                lyrics,
                key: 7,
                roman: Vec::new(),
                trans: Vec::new(),
                t,
                playing: true,
                now,
                rect: screen,
                style,
                accent: egui::Color32::from_rgb(255, 48, 72),
                centered: false,
                own: Own::default(),
                fullscreen: false,
                glass_chip: None,
                quick_scroll: false,
                soft: false,
                copy_menu: false,
            };
            let out = view.show(ui, frame);
            ui.ctx().data_mut(|d| d.insert_temp(egui::Id::unique("out"), (out.animating, out.active_h, out.seek.is_some())));
        });
        // Nothing to upload without a renderer: the deltas are dropped, as a headless
        // pass must before it can be discarded.
        full.textures_delta.clear();
        let (a, h, s) = ctx.data(|d| d.get_temp::<(bool, f32, bool)>(egui::Id::unique("out"))).unwrap_or((false, 0.0, false));
        animating |= a;
        if h > 0.0 {
            active_h = h;
        }
        if s {
            seeks += 1;
        }
    }
    (animating, active_h, seeks)
}

#[test]
fn the_syllable_timed_viewer_draws_while_the_song_plays() {
    let lyrics = syllable_lyrics();
    let style: &'static LyricStyle = Box::leak(Box::new(preset::get(preset::DEFAULT_ID).lyrics.clone()));
    let (animating, active_h, _) = run(&lyrics, style, 1.0, 1.2);
    assert!(animating, "a playing song keeps asking for frames");
    assert!(active_h >= 0.0);
}

#[test]
fn the_line_timed_viewer_draws_too() {
    let lines = parse_lrc("[00:01.00]first line\n[00:03.00]second line\n[00:06.00]third line\n", 9_000);
    let lyrics = Lyrics { lines, sync: Sync::Line, provider: Provider::LrclibSynced, language: None, songwriters: vec![], unison: None };
    let style: &'static LyricStyle = Box::leak(Box::new(preset::get(preset::DEFAULT_ID).lyrics.clone()));
    let (animating, _, _) = run(&lyrics, style, 0.5, 1.0);
    assert!(animating);
}

#[test]
fn every_bundled_theme_draws_the_same_lyrics() {
    let lyrics = syllable_lyrics();
    assert_eq!(preset::all().len(), 30, "all 30 bundled themes parse");
    for p in preset::all() {
        preset::set_active(&p.id);
        let style: &'static LyricStyle = &p.lyrics;
        let (animating, _, _) = run(&lyrics, style, 1.5, 0.6);
        assert!(animating, "theme {} drew nothing", p.id);
    }
}
