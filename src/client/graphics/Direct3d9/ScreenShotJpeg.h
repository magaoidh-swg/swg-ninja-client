// the JPEG branch of Direct3d9 screenShot (s207_r.dll)
// ScreenShotJpeg.h
//
// The original plugin links the IJG libjpeg 6b statically and drives it with the stock compression sequence (the calls are listed in
// ScreenShotJpeg.cpp). This reconstruction links the same library as vendored source (third_party/libjpeg-6b) and keeps the same call sequence,
// so the files are byte for byte what the original writes.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_SCREENSHOTJPEG_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_SCREENSHOTJPEG_H

#include <cstdio>

namespace Direct3d9
{
    // Compresses `height` rows of 32 bit pixels (A8R8G8B8 / X8R8G8B8 as they lie in memory: B, G, R, A bytes) into a JFIF stream written to `file`.
    // `rows` is the first row, `pitch` the distance between rows in bytes. quality <= 0 keeps the library default (75), otherwise it is clamped to 100
    // (jpeg_set_quality(cinfo, quality, TRUE)). Returns false when libjpeg reports an error (the original's default error handler would exit()
    // the process there; this version returns instead). The caller owns and closes `file`.
    bool writeJpegFile(std::FILE *file, int width, int height, const unsigned char *rows, int pitch, int quality);

    // The same compression into memory (used by the tests and by anyone who needs the bytes instead of a file).
    bool encodeJpeg(unsigned char **bytes, unsigned long *size, int width, int height, const unsigned char *rows, int pitch, int quality);
    void freeJpegBytes(unsigned char *bytes);
}

#endif
