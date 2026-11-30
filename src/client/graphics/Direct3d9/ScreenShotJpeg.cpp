// ScreenShotJpeg.cpp -- the JPEG branch of the Direct3d9 screenShot.
//
// The original sequence:
//     cinfo.err = jpeg_std_error(&jerr)
//     jpeg_CreateCompress(&cinfo, 62, 0x168)                          (JPEG_LIB_VERSION 62 = release 6b, sizeof(jpeg_compress_struct))
//     jpeg_stdio_dest(&cinfo, file)
//     cinfo.image_width = screenWidth; image_height = screenHeight; input_components = 3; in_color_space = JCS_RGB (2)
//     jpeg_set_defaults(&cinfo)
//     if (0 < quality) jpeg_set_quality(&cinfo, min(quality, 100), TRUE)
//     jpeg_start_compress(&cinfo, TRUE)
//     row = malloc(width * 3)
//     for each scanline: row[3x+0] = R = pixel >> 16, row[3x+1] = G = pixel >> 8, row[3x+2] = B = pixel; jpeg_write_scanlines(&cinfo, &row, 1)
//     free(row); jpeg_finish_compress(&cinfo); jpeg_destroy_compress(&cinfo); fclose(file)
// The library is IJG libjpeg 6b (third_party/libjpeg-6b/PROVENANCE.md), so reproducing the call sequence reproduces the file.
#include <cstdio>
#include <csetjmp>
#include <cstdlib>
#include <cstring>

extern "C" {
#include "jpeglib.h"
}

#include "ScreenShotJpeg.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

static_assert(JPEG_LIB_VERSION == 62, "the original passes 62 (libjpeg 6b) to jpeg_CreateCompress");
SWG_ORIGINAL_LAYOUT(sizeof(jpeg_compress_struct) == 0x168, "the original passes sizeof(jpeg_compress_struct) == 0x168 to jpeg_CreateCompress");

namespace
{
    struct ErrorManager
    {
        jpeg_error_mgr pub;
        std::jmp_buf jump;
    };

    // The stock error_exit prints the message and calls exit(EXIT_FAILURE); a screenshot must not end the process, so the error leaves through longjmp
    void errorExit(j_common_ptr cinfo)
    {
        (*cinfo->err->output_message)(cinfo);
        std::longjmp(reinterpret_cast<ErrorManager *>(cinfo->err)->jump, 1);
    }

    // in-memory destination (the original always writes to a stdio file; the compressed bytes are the same either way)
    struct MemoryDestination
    {
        jpeg_destination_mgr pub;
        unsigned char *buffer;
        unsigned long capacity;
        unsigned long used;
    };

    void memoryInit(j_compress_ptr cinfo)
    {
        MemoryDestination *dest = reinterpret_cast<MemoryDestination *>(cinfo->dest);
        dest->pub.next_output_byte = dest->buffer;
        dest->pub.free_in_buffer = dest->capacity;
    }

    boolean memoryEmpty(j_compress_ptr cinfo)
    {
        MemoryDestination *dest = reinterpret_cast<MemoryDestination *>(cinfo->dest);
        const unsigned long newCapacity = dest->capacity * 2;
        unsigned char *grown = static_cast<unsigned char *>(std::realloc(dest->buffer, newCapacity));
        if (!grown)
            return FALSE;
        dest->buffer = grown;
        dest->pub.next_output_byte = grown + dest->capacity;
        dest->pub.free_in_buffer = newCapacity - dest->capacity;
        dest->capacity = newCapacity;
        return TRUE;
    }

    void memoryTerm(j_compress_ptr cinfo)
    {
        MemoryDestination *dest = reinterpret_cast<MemoryDestination *>(cinfo->dest);
        dest->used = static_cast<unsigned long>(dest->capacity - dest->pub.free_in_buffer);   // size_t on x64 (a JPEG of one screen shot fits 32 bits)
    }

    // the whole sequence; `file` or `memory` is the destination.
    // C4611: setjmp next to C++ code is "non-portable" because longjmp does not run destructors; nothing in this function has one (only plain C structs and a
    // malloc'd row, which the error path frees by hand).
#pragma warning(push)
#pragma warning(disable : 4611)
    bool compress(std::FILE *file, MemoryDestination *memory, int width, int height, const unsigned char *rows, int pitch, int quality)
    {
        if (width <= 0 || height <= 0 || !rows)
            return false;
        jpeg_compress_struct cinfo;
        ErrorManager jerr;
        unsigned char *volatile row = nullptr;
        cinfo.err = jpeg_std_error(&jerr.pub);
        jerr.pub.error_exit = errorExit;
        if (setjmp(jerr.jump))
        {
            std::free(row);
            jpeg_destroy_compress(&cinfo);
            return false;
        }
        jpeg_create_compress(&cinfo);                               // jpeg_CreateCompress(&cinfo, 62, 0x168)
        if (file)
            jpeg_stdio_dest(&cinfo, file);
        else
            cinfo.dest = &memory->pub;
        cinfo.image_width = static_cast<JDIMENSION>(width);
        cinfo.image_height = static_cast<JDIMENSION>(height);
        cinfo.input_components = 3;
        cinfo.in_color_space = JCS_RGB;
        jpeg_set_defaults(&cinfo);
        if (0 < quality)
            jpeg_set_quality(&cinfo, quality > 100 ? 100 : quality, TRUE);
        jpeg_start_compress(&cinfo, TRUE);
        row = static_cast<unsigned char *>(std::malloc(static_cast<size_t>(width) * 3));
        if (!row)
        {
            jpeg_destroy_compress(&cinfo);
            return false;
        }
        for (int y = 0; y < height; ++y)
        {
            const unsigned char *pixel = rows + static_cast<ptrdiff_t>(y) * pitch;
            unsigned char *out = row;
            for (int x = 0; x < width; ++x, pixel += 4, out += 3)
            {
                out[0] = pixel[2];                                  // R
                out[1] = pixel[1];                                  // G
                out[2] = pixel[0];                                  // B
            }
            JSAMPROW scanline = row;
            jpeg_write_scanlines(&cinfo, &scanline, 1);
        }
        std::free(row);
        row = nullptr;
        jpeg_finish_compress(&cinfo);
        jpeg_destroy_compress(&cinfo);
        return true;
    }
#pragma warning(pop)
}

namespace Direct3d9
{
    bool writeJpegFile(std::FILE *file, int width, int height, const unsigned char *rows, int pitch, int quality)
    {
        return file && compress(file, nullptr, width, height, rows, pitch, quality);
    }

    bool encodeJpeg(unsigned char **bytes, unsigned long *size, int width, int height, const unsigned char *rows, int pitch, int quality)
    {
        *bytes = nullptr;
        *size = 0;
        MemoryDestination dest;
        std::memset(&dest, 0, sizeof(dest));
        dest.capacity = 4096;
        dest.buffer = static_cast<unsigned char *>(std::malloc(dest.capacity));
        if (!dest.buffer)
            return false;
        dest.pub.init_destination = memoryInit;
        dest.pub.empty_output_buffer = memoryEmpty;
        dest.pub.term_destination = memoryTerm;
        if (!compress(nullptr, &dest, width, height, rows, pitch, quality))
        {
            std::free(dest.buffer);
            return false;
        }
        *bytes = dest.buffer;
        *size = dest.used;
        return true;
    }

    void freeJpegBytes(unsigned char *bytes) { std::free(bytes); }
}
