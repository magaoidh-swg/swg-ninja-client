// HdrShaderCensus.h -- the HDR measurement's look at a compiled pixel shader; the highlights' draw rule uses it too (PixelSaturateRewriter.h).  New code,
// no counterpart in the original.
//
// What can a pixel program write into a float target?  A Direct3D 9 pixel program's colour is clamped to 0 .. 1 by the 8 bit back buffer it is drawn into
// today; drawn into an A16B16G16R16F target nothing clamps it, except the program itself: the saturate result modifier (_sat, D3DSPDM_SATURATE) on the
// instruction that writes the output register (r0 for ps_1_x, oC0 for ps_2_0 and above).  This module reads a token stream (the D3D9 shader token format of
// the Direct3D 9 documentation: the version token, instruction tokens with bit 31 clear, parameter tokens with bit 31 set, comments, def with its four
// literals, the end token) and says, per colour channel, whether the last write of the output carries _sat, whether a shift modifier (_x2, _x4, _x8, _d2 ...)
// scales it, and whether the program has flow control (then the "last write" is not the only write that can reach the output, and only "every write
// saturated" counts).  Nothing is rewritten here: that is PixelSaturateRewriter.h's work.
//
// Pure functions on a token array, no device: tests/dxvk_visuals/hdr3a/dxv_hdr3a_census_test.cpp checks them on hand-made streams.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace Direct3d9
{
    namespace HdrShaderCensus
    {
        struct Info
        {
            bool valid = false;               // a pixel shader version token and an end token were found, every instruction parsed
            unsigned major = 0, minor = 0;    // ps_<major>_<minor>
            unsigned instructions = 0;        // instruction tokens (def, dcl, comments and the phase marker not counted)
            unsigned outputWrites = 0;        // instructions that write the output register (r0 / oC0), any channel
            unsigned saturatedWrites = 0;     // of those, with _sat
            bool rgbWritten = false;          // r, g and b are each written at least once
            bool rgbSaturated = false;        // r, g and b: the last write of each carries _sat (with flow control: every write of them does)
            bool alphaSaturated = false;      // the same for a
            bool shiftOnOutput = false;       // a write of r, g or b scales its result (_x2, _x4, _x8, _d2, _d4, _d8)
            bool flowControl = false;         // if / loop / rep / call / break ... (ps_2_x and above)
            // The range analysis (interval arithmetic over the program): the largest value the output's r, g or b can take when the textures' colours and
            // the colour inputs v0 / v1 are in 0 .. 1, the program's def constants are what they say and the other constants are unknown (ps_1_x: in
            // -1 .. 1, the range of its constant registers) -- or, the second number, in 0 .. 1.  Infinity: no bound (a texture coordinate, an
            // instruction the analysis does not model, an unknown constant).  The shift and _sat of every instruction are applied.
            double rgbMaxUnknownConstants = 0.0;
            double rgbMaxUnitConstants = 0.0;
            bool rangesKnown = false;         // every instruction that writes a register was modelled
            unsigned tokens = 0;              // the stream's length in tokens, end token included
        };

        // `tokens` points at the version token; at most `maxTokens` are read (a stream without an end token within them is not valid).
        Info analyse(const uint32_t *tokens, size_t maxTokens);

        // The program's class for the census: "sat" (rgb saturated by the last writes), "bounded" (the ranges keep rgb within 1 whatever the
        // constants), "bounded if constants <= 1", "can exceed", "not parsed"
        const char *bound(const Info &info);

        // "ps_2_0 rgb _sat" and the like, for the logs and the census file
        std::string describe(const Info &info);

        // IEEE 754 binary16 -> binary32 (the A16B16G16R16F texels the measurement reads back)
        float halfToFloat(uint16_t h);
    }
}
