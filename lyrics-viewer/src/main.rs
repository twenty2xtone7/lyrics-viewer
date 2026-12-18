//! The lyrics viewer: a window driving the extracted engine and karaoke renderer.
//!
//! The renderer is the application's own `ui::karaoke::View`, fed the same
//! `Frame` the app builds in `nowplaying::synced` — lyrics, decorations, the
//! playback clock, the theme's `LyricStyle` and the listener's overrides.
//!
//! Run with: `lyrics-viewer` (or `cargo run --release`)

use std::time::Instant;

use eframe::egui;
use egui::{Color32, RichText};

use lyrics_viewer::lyrics::{Line, Lyrics, Provider, Sync, parse_lrc, parse_ttml};
use lyrics_viewer::ui::karaoke::{Frame, Own, View};
use lyrics_viewer::preset;
use lyrics_viewer::theme;
use lyrics_viewer::ui::lyric_prefs;

/// The test data's Unison answer for Slayyyter's "hey boyyy": syllable-timed TTML.
const UNISON: &str = include_str!("testdata/unison-hey-boyyy.json");

/// Line-timed LRC, for the line-synced half of the renderer.
const LRC: &str = "[00:00.50]I heard there was a secret chord
[00:03.20]That David played and it pleased the Lord
[00:06.90]But you don't really care for music, do you?
[00:11.60]Well it goes like this, the fourth, the fifth
[00:14.30]The minor fall and the major lift
[00:17.90]The baffled king composing Hallelujah
[00:22.10]Hallelujah, Hallelujah
[00:26.40]Hallelujah, Hallelujah
";

fn unison_lyrics() -> Option<Lyrics> {
    let v: serde_json::Value = serde_json::from_str(UNISON).ok()?;
    let ttml = v.get("data")?.get("lyrics")?.as_str()?;
    let dur = v.get("data")?.get("duration").and_then(|d| d.as_f64()).unwrap_or(278.7);
    let t = parse_ttml(ttml, (dur * 1000.0) as i32);
    let sync = if t.word_synced { Sync::Word } else { Sync::Line };
    let mut lyrics = Lyrics { lines: t.lines, sync, provider: Provider::UnisonRich, language: t.language, songwriters: t.songwriters, unison: None };
    lyrics.lines = insert_breaks(lyrics.lines, (dur * 1000.0) as i32);
    Some(lyrics)
}

fn lrc_lyrics() -> Lyrics {
    let lines: Vec<Line> = parse_lrc(LRC, 30_000);
    Lyrics { lines, sync: Sync::Line, provider: Provider::LrclibSynced, language: None, songwriters: vec!["Leonard Cohen".into()], unison: None }
}

/// The breaks nobody sings over, as the providers' own parsers insert them.
fn insert_breaks(mut lines: Vec<Line>, song_ms: i32) -> Vec<Line> {
    let gap = |start: i32, dur: i32| Line { start, dur, instrumental: true, ..Default::default() };
    let mut out = Vec::with_capacity(lines.len());
    let mut last_end = 0;
    for l in lines.drain(..) {
        if l.start - last_end > 5000 {
            out.push(gap(last_end, l.start - last_end));
        }
        last_end = last_end.max(l.start + l.dur);
        out.push(l);
    }
    if song_ms - last_end > 5000 {
        out.push(gap(last_end, song_ms - last_end));
    }
    out
}

struct Demo {
    view: View,
    clock: lyric_prefs::Clock,
    prefs: lyric_prefs::Prefs,
    lyrics: Vec<(String, Lyrics)>,
    current: usize,
    progress: f64,
    playing: bool,
    last_wall: Instant,
    theme_id: String,
    own: Own,
    message: String,
}

impl Default for Demo {
    fn default() -> Self {
        let mut lyrics = Vec::new();
        if let Some(l) = unison_lyrics() {
            lyrics.push(("hey boyyy — syllable-timed TTML".to_owned(), l));
        }
        lyrics.push(("Hallelujah — line-timed LRC".to_owned(), lrc_lyrics()));
        Self {
            view: View::default(),
            clock: lyric_prefs::Clock::default(),
            prefs: lyric_prefs::Prefs::load(&|_| None),
            lyrics,
            current: 0,
            progress: 0.0,
            playing: true,
            last_wall: Instant::now(),
            theme_id: preset::DEFAULT_ID.to_owned(),
            own: Own::default(),
            message: String::new(),
        }
    }
}

impl Demo {
    fn song(&self) -> &Lyrics {
        &self.lyrics[self.current].1
    }
}

impl eframe::App for Demo {
    fn ui(&mut self, root: &mut egui::Ui, _frame: &mut eframe::Frame) {
        let ctx = root.ctx().clone();
        // The app does this when the theme or the listener's font changes.
        if theme::fonts_generation() == 0 {
            theme::install_fonts(&ctx, "Inter", &[]);
        }
        preset::set_active(&self.theme_id);
        let look = preset::active();

        let now = ctx.input(|i| i.time);
        let dt = self.last_wall.elapsed().as_secs_f64();
        self.last_wall = Instant::now();
        if self.playing {
            self.progress += dt;
        }
        let pos = self.clock.tick(self.progress, self.playing, now, 1.0);
        let lyrics = self.song().clone();
        let t = pos - self.prefs.offset("demo", lyrics.provider, lyrics.sync == Sync::Word);

        egui::Panel::left("controls").exact_size(300.0).resizable(false).show(root, |ui| {
            ui.add_space(8.0);
            ui.heading("Lyrics viewer");
            ui.label(RichText::new("The app's own karaoke renderer.").small().color(theme::text_dim()));
            ui.separator();

            ui.label(RichText::new("Song").strong());
            for (i, (name, _)) in self.lyrics.iter().enumerate() {
                if ui.selectable_label(i == self.current, name).clicked() && i != self.current {
                    self.current = i;
                    self.view.reset();
                    self.progress = 0.0;
                }
            }
            ui.separator();

            ui.label(RichText::new("Theme").strong());
            egui::ComboBox::from_id_salt("theme")
                .selected_text(preset::get(&self.theme_id).name.clone())
                .show_ui(ui, |ui| {
                    for p in preset::all() {
                        if ui.selectable_label(p.id == self.theme_id, &p.name).clicked() {
                            self.theme_id = p.id.clone();
                            self.view.reset();
                        }
                    }
                });
            ui.separator();

            ui.label(RichText::new("Playback").strong());
            ui.horizontal(|ui| {
                if ui.button(if self.playing { "Pause" } else { "Play" }).clicked() {
                    self.playing = !self.playing;
                }
                if ui.button("-5 s").clicked() {
                    self.progress = (self.progress - 5.0).max(0.0);
                }
                if ui.button("+5 s").clicked() {
                    self.progress += 5.0;
                }
            });
            let mut p = self.progress;
            if ui.add(egui::Slider::new(&mut p, 0.0..=280.0).text("position (s)")).changed() {
                self.progress = p;
            }
            ui.separator();

            ui.label(RichText::new("Text size").strong());
            ui.add(egui::Slider::new(&mut self.own.scale, lyric_prefs::TEXT_SCALE.0..=lyric_prefs::TEXT_SCALE.1).step_by(0.1));
            ui.label(RichText::new("Line padding").strong());
            let mut pad = self.own.padding.unwrap_or(-1.0);
            if ui.add(egui::Slider::new(&mut pad, -1.0..=40.0).text("points (-1: the theme's)")).changed() {
                self.own.padding = (pad >= 0.0).then_some(pad);
            }
            ui.label(RichText::new("Anchor").strong());
            let mut anchor = self.own.anchor.unwrap_or(-1.0);
            if ui.add(egui::Slider::new(&mut anchor, -1.0..=0.7).text("line position (-1: the theme's)")).changed() {
                self.own.anchor = (anchor >= 0.0).then_some(anchor);
            }
            if ui.checkbox(&mut self.own.follow, "Follow the sung row").changed() {
                self.view.reset();
            }
            if ui.checkbox(&mut self.own.active_row, "Light only the sung row").changed() {
                self.view.reset();
            }
            ui.separator();
            ui.label(RichText::new(format!("{:.2} s · {} · {:?}", t, lyrics.provider.name(), lyrics.sync)).small());
            if !self.message.is_empty() {
                ui.label(RichText::new(&self.message).color(theme::text_faint()));
            }
        });

        egui::CentralPanel::default().show(root, |ui| {
            let rect = ui.max_rect();
            let style: &'static lyrics_viewer::preset::LyricStyle = self.prefs.style(look);
            let key = {
                use std::hash::{Hash, Hasher};
                let mut h = std::collections::hash_map::DefaultHasher::new();
                lyrics.provider.key().hash(&mut h);
                lyrics.lines.len().hash(&mut h);
                self.theme_id.hash(&mut h);
                h.finish()
            };
            let frame = Frame {
                lyrics: &lyrics,
                key,
                roman: Vec::new(),
                trans: Vec::new(),
                t,
                playing: self.playing,
                now,
                rect,
                style,
                accent: look.accent(Color32::from_rgb(255, 48, 72)),
                centered: false,
                own: self.own,
                fullscreen: false,
                glass_chip: look.app.glass.instrumental,
                quick_scroll: false,
                soft: false,
                copy_menu: true,
            };
            let out = self.view.show(ui, frame);
            if let Some(seek) = out.seek {
                self.progress = seek.max(0.0);
            }
            if out.copied.is_some() {
                self.message = "Copied to the clipboard.".to_owned();
            }
            if out.animating || self.playing {
                ctx.request_repaint_after(std::time::Duration::from_millis(16));
            }
        });

        ctx.request_repaint_after(std::time::Duration::from_millis(16));
    }
}

fn main() -> eframe::Result<()> {
    let options = eframe::NativeOptions {
        viewport: egui::ViewportBuilder::default().with_inner_size([1100.0, 720.0]).with_title("Lyrics viewer"),
        ..Default::default()
    };
    eframe::run_native("Lyrics viewer", options, Box::new(|cc| {
        theme::install_fonts(&cc.egui_ctx, "Inter", &[]);
        Ok(Box::new(Demo::default()))
    }))
}
