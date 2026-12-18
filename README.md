# lyrics-viewer

Desktop lyrics viewer — karaoke-style rendering of time-synced lyrics on the desktop.
Two implementations live side by side in this repository:

| folder | language | what it is |
|---|---|---|
| [`lyrics-viewer/`](lyrics-viewer) | Rust (egui) | reference implementation, port of the Better Lyrics karaoke renderer |
| [`lyrics-viewer-cpp/`](lyrics-viewer-cpp) | C++20 | port of the Rust tree, same behaviour; `PORT.md` / `STATUS.md` track the work |

Each folder keeps its own history, build files and README:

- Rust: `cd lyrics-viewer && cargo build --release`
- C++: `cd lyrics-viewer-cpp && cmake -B build && cmake --build build`

Build output (`target/`, `build/`, `.cache/`) is ignored at the top level.
