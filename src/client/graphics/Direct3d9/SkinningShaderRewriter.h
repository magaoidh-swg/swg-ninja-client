// turns a compiled vs_2_0 vertex shader into one that skins its input
//         position, normal and dot3 vector with a bone palette before the original code runs.
// SkinningShaderRewriter.h
//
//
// Only vs_2_0 token streams are rewritten (the client compiles every vertex program for vs_2_0 at shader capability 2.0: Direct3d9Shader.cpp create()).  A program
// is refused (and its primitive stays on the CPU) when it does not read POSITION0, already declares one of the two extra sets, reads a constant register of the palette
// range (directly, through a def, or relatively addressed), or has no free temporary / input registers left.  The prologue is assembled from text by ShaderAssembler
// (the byte-exact replacement of D3DXAssembleShader), so its tokens are what D3DX would produce for the same instructions.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace SkinningShaderRewriter
{
    struct Layout
    {
        int weightSet = -1;              // TEXCOORD usage index of the four weights
        int indexSet = -1;               // TEXCOORD usage index of the four palette offsets (3 * local bone index)
        int dot3Set = -1;                // TEXCOORD usage index of the dot3 vector that is skinned like the normal (-1: none)
        bool hard = false;               // the first influence only, at full weight
        bool eight = false;              // eight influences: a second weight set at indexSet + 1 and a second offset set at indexSet + 2
        int paletteBase = 96;            // first constant register of the palette
        int paletteBones = 53;           // bones the palette may hold: registers paletteBase .. paletteBase + 3 * paletteBones - 1 must be unused by the program
    };

    // the layout key the plugin caches its variants under (and the engine passes per draw): 4 bits each for the three sets (15 = none), bit 12 = hard,
    // bit 13 = eight influences
    unsigned encodeLayoutKey(int weightSet, int indexSet, int dot3Set, bool hard, bool eight = false);
    Layout decodeLayoutKey(unsigned key, int paletteBase, int paletteBones);

    // what a token stream uses (also the corpus statistics of the tests)
    struct Scan
    {
        bool ok = false;                 // parsed to the end token
        std::string failure;
        uint32_t version = 0;
        unsigned tempsUsed = 0;          // bit n: rn appears as a source or destination
        unsigned inputsDeclared = 0;     // bit n: vn has a dcl
        int positionRegister = -1;       // the vn of dcl_position0 / dcl_normal0
        int normalRegister = -1;
        int texcoordRegister[16];        // the vn of dcl_texcoordN (-1: not declared)
        int maximumConstant = -1;        // highest constant register read or defined (relative reads: their base)
        bool relativeConstant = false;   // a constant register is read relative to a0
        int instructions = 0;            // instruction tokens (comments and the end token not counted)
        Scan() { for (int i = 0; i < 16; ++i) texcoordRegister[i] = -1; }
    };
    Scan scan(const uint32_t *tokens, size_t count);

    // true and `out` set when the program could be rewritten; false and `reason` set otherwise
    bool rewrite(const uint32_t *tokens, size_t count, const Layout &layout, std::vector<uint32_t> &out, std::string &reason);

    // the prologue's text (vs_2_0 assembler) for the registers chosen by rewrite(); exposed for the tests
    // (weight2Register / index2Register: the second pair of an eight influence layout, else -1)
    std::string prologueSource(const Layout &layout, int positionRegister, int normalRegister, int dot3Register, int weightRegister, int indexRegister,
                               int weight2Register, int index2Register, int positionTemp, int normalTemp, int dot3Temp, const int matrixTemps[3]);
}
