# minimp3

`minimp3.h`, `minimp3_ex.h` and `LICENSE` are copied unchanged from
[`Elc3r/source-engine`](https://github.com/Elc3r/source-engine) at commit
`158e32aef945977623a45666a4e548f737796d96`.
The upstream project is https://github.com/lieff/minimp3. The dependency
repository is [`nillerusr/source-thirdparty`](https://github.com/nillerusr/source-thirdparty) at commit
`c5b901ecef515ea068fa8b8a19ca5cd5353905cb` (`minimp3/`). File hashes and the
repository reference are recorded in `source-reference.json`; no external
checkout is needed to build or run this repository. The original CC0 license is
retained.

The Portal 2 wrapper is in `engine/voice_codecs/minimp3`. It implements the
existing `VAudio002` MP3 stream ABI and uses the existing macOS AudioQueue
device. It does not provide a proprietary Miles audio device.
