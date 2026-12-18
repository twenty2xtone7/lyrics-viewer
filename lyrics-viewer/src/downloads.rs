//! Downloads: the original hands the lyrics order, picks and per-song timing to
//! the download manager so saved files carry the same lyrics. The manager itself
//! is not part of the lyrics viewer, so these are inert here.

use std::collections::HashMap;

use crate::lyrics::Provider;

pub fn set_lyric_choice(_order: Vec<(Provider, bool)>, _pins: HashMap<String, Provider>, _offsets: HashMap<String, f32>) {}

pub fn lyrics_retimed(_video_id: &str) {}
