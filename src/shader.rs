//! Backdrop frosting (glass).
//!
//! The original builds and runs an OpenGL separable-Gaussian pipeline for this
//! (`install_glass`, `draw_frost`, the Kawarp backdrop shaders). That pipeline is
//! not part of the extracted lyrics viewer, so `glass_ready` reports it as
//! unavailable and `frost` returns at the same guard the original checks first —
//! the code path a build without a glass renderer takes.

use egui::{Painter, Rect};

/// A panel's frost: `[blur px, saturation, contrast]`, radius, opacity, and the
/// points it fades out over at the bottom.
pub struct Frost {
    pub look: [f32; 3],
    pub radius: f32,
    pub opacity: f32,
    pub fade: f32,
}

/// Whether panels are really frosted now. If not, they stay opaque enough to read
/// over what's behind them.
pub fn glass_ready() -> bool {
    false
}

/// Frost what's already been drawn behind `rect`. Does nothing when glass isn't available.
pub fn frost(_painter: &Painter, _rect: Rect, f: Frost) {
    if f.opacity <= 0.0 || f.look[0] <= 0.0 || !glass_ready() {
        return;
    }
}
