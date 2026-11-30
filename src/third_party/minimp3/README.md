# minimp3 (vendored)

* **What:** `minimp3.h`, a single-header MPEG-1/2 layer I/II/III decoder by lieff (https://github.com/lieff/minimp3).
* **Version:** commit `ea99364f61c14656440e8d77e9c233ccf3124633` (2026-07-27), file SHA-256
  `57E437C5C1F0E8B243885D3929C8973B5E6C778451E0100AB4251D19915CB3AD`, unmodified.
* **Licence:** CC0 1.0 Universal (public domain dedication), full text in `LICENSE`; the header itself says "To the extent possible under law,
  the author(s) have dedicated all copyright and related and neighboring rights to this software to the public domain worldwide."  The licence
  of this exact version was checked before vendoring.
* **Used by:** the Miles replacement back end (`src/client/audio/backend/Mp3Decoder.cpp`) for the game's MP3 streams and MP3
  2D samples, on x86 and x64.  Only `Mp3Decoder.cpp` defines `MINIMP3_IMPLEMENTATION`.
* **Why this one:** no dependencies, no allocation, integer 16-bit output, SSE paths on both architectures (the decoder output is compared x86
  against x64 by the golden set `w64c05mix`), handles ID3-free resynchronisation, free-format and Xing/Info frames are ordinary frames to it.
* **Not vendored:** `minimp3_ex.h` (the replacement does its own ID3v2 skipping and frame indexing, because Miles' loop blocks are byte offsets
  that map to frames), the tests, the player and the fuzzing harness.
