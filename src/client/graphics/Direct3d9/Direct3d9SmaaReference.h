// no original counterpart: a CPU reference of the three SMAA 1x passes (edges, weights, blend) on
// small images, for the tests of the pass and for the search decode self-check the pass makes when it is created.
// Direct3d9SmaaReference.h
//
// Implements a published algorithm (Jimenez, Echevarria, Sousa, Gutierrez, "SMAA: Enhanced Subpixel Morphological
// Antialiasing", Eurographics 2012; MLAA: Reshetov, HPG 2009; Jimenez et al., GPU Pro 2, 2011), written from the same definitions as the pass;
// weightsAsShader() follows the weight pass of Direct3d9Smaa.hlsl step by step.  No code from any other project.
//
// Images are A8R8G8B8 words (0xAARRGGBB), row after row, as the scene and the passes' textures hold them.  The passes:
//   edges()            the edge pass: luma (Rec. 709 weights on the stored values, clamped to 0 .. 1) of the pixel and of its neighbours, clamped to the
//                      image; a pixel's left / top edge exists when the luma step is at least kThreshold and no edge around it (left, top, right, bottom,
//                      left-left, top-top) has more than kLocalContrast times its contrast.
//   weights()          the weight pass from its DEFINITION: every edge's line followed pixel by pixel to its ends (at most kMaxDistance each way), the
//                      crossing edges there, the area texture read at (codes, distances).
//   weightsAsShader()  the weight pass as the shader computes it: each search step one bilinear fetch of the edge texture (weights 1, 3, 7, 21 / 32;
//                      transparent black past the border), decoded by the search texture.  Equal to weights() on every picture (test dxv_sm_unit).
//   blend()            the blend pass: each pixel mixes with the neighbour across each of its edges by its weight, in the dominant direction (horizontal
//                      when max(left, right) > max(top, bottom)); c' = (1 - wa - wb) c + wa ca + wb cb, rounded to 8 bits; a pixel without weights is
//                      copied (bit equal); alpha is kept.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_DIRECT3D9SMAAREFERENCE_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_DIRECT3D9SMAAREFERENCE_H

#include "Direct3d9SmaaTables.h"

#include <array>
#include <cstdint>
#include <vector>

namespace Direct3d9
{
namespace smaa
{
namespace reference
{
    struct Image
    {
        int width = 0, height = 0;
        std::vector<uint32_t> pixels;   // 0xAARRGGBB
        uint32_t at(int x, int y) const { return pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)]; }
    };

    // channel c of a word: 0 blue, 1 green, 2 red, 3 alpha
    inline uint32_t channel(uint32_t word, int c) { return (word >> (8 * c)) & 0xFFu; }

    // the luma the edge pass computes for one stored colour (0 .. 1 per channel), clamped to 0 .. 1
    float luma(float r, float g, float b);
    float luma(uint32_t word);

    // the edge pass's result: left(x, y) = the pixel's left edge, top(x, y) its top edge (0 or 1).  L() / T() read 0 outside the image.
    struct Edges
    {
        int width = 0, height = 0;
        std::vector<uint8_t> left, top;
        bool L(int x, int y) const;
        bool T(int x, int y) const;
    };
    Edges edges(const Image &image);
    // the same from a luma image (width x height values, already clamped to 0 .. 1): a float scene's colours give their luma through luma(r, g, b)
    Edges edgesFromLuma(const std::vector<float> &lumaImage, int width, int height);

    // the weight pass's result as the 8 bit values of the weight texture: [0] R = area above the pixel's top edge, [1] G = below it, [2] B = area left of
    // the pixel's left edge, [3] A = right of it
    struct Weights
    {
        int width = 0, height = 0;
        std::vector<std::array<uint8_t, 4>> values;
        const std::array<uint8_t, 4> &at(int x, int y) const { return values[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)]; }
    };
    Weights weights(const Edges &e);
    // `searchTable` / `areaTable`: the search and area textures as the pass binds them (searchTexture() / areaTexture(); a test may give a damaged one)
    Weights weightsAsShader(const Edges &e, const std::vector<uint32_t> &searchTable, const std::vector<uint32_t> &areaTable);

    Image blend(const Image &image, const Weights &w);
    // the three passes: blend(image, weights(edges(image)))
    Image run(const Image &image);

    // the passes' render targets as A8R8G8B8 words, as a read-back of the A8R8G8B8 edge and weight textures gives them: edges (R = left * 255,
    // G = top * 255, B = 0, A = 0), weights (R, G, B, A = values[0 .. 3])
    std::vector<uint32_t> edgeTexels(const Edges &e);
    std::vector<uint32_t> weightTexels(const Weights &w);
}
}
}

#endif
