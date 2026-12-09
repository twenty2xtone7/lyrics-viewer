//! The Cloudflare Turnstile challenge the Better Lyrics API asks for, solved in a
//! child webview process in the original (`wry`/`tao`).
//!
//! The viewer is the presentation layer: it never asks the API itself, so this
//! reports the challenge as unavailable. `lyrics::Client` handles that exactly as
//! it handles a failed challenge — the token exchange is skipped and the other
//! providers still answer.

use std::path::PathBuf;

pub fn obtain(_profile_dir: PathBuf) -> anyhow::Result<String> {
    anyhow::bail!("lyrics verification window is not part of the extracted viewer")
}

pub fn child_main(_profile_dir: PathBuf) {}
