// no original counterpart: the two generated textures of SMAA 1x (the area texture and the search
// texture) for the Direct3D 9 plugin's SMAA pass ([ClientImprovements] smaa).
// Direct3d9SmaaTables.h
//
// Implements a published algorithm: J. Jimenez, J. I. Echevarria, T. Sousa, D. Gutierrez, "SMAA: Enhanced Subpixel
// Morphological Antialiasing", Computer Graphics Forum 31(2) (Eurographics 2012), and the morphological antialiasing it builds on (A. Reshetov,
// "Morphological Antialiasing", HPG 2009; J. Jimenez et al., "Practical Morphological Antialiasing", GPU Pro 2, 2011).  Written from the paper's
// description; the paper's precomputed textures are not used and no distributed shader source was looked at.  The textures are GENERATED here from
// their definitions.
// The encoding of the search's bilinear fetch (weights 1, 3, 7, 21 / 32) is this implementation's own.  No code or data from any other project.
//
// How the pass uses them (Direct3d9Smaa.hlsl, the weight pass):
//   * For a pixel's top edge (left edge) the line of edges it lies on is followed in both directions, SMAA_SEARCH_STEPS steps of two pixels.  Each step is
//     ONE bilinear fetch of the edge texture at a position whose four texel weights are 1/32, 3/32, 7/32, 21/32 (3/4 along the line, 7/8 across it), so
//     each channel comes back as k / 32 with every subset of the four texels a distinct k.  The search texture turns the two codes (the crossing edges'
//     channel and the line's own channel) into what the step finds: the line goes on, or ends at one of the step's pixels, with which crossing edges.
//   * The two ends' crossing codes and the distances to them index the area texture: the area between the edge and MLAA's revectorised silhouette on each
//     side of the edge, for this pixel.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_DIRECT3D9SMAATABLES_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_DIRECT3D9SMAATABLES_H

#include "Direct3d9SmaaParameters.h"

#include <cstdint>
#include <vector>

namespace Direct3d9
{
namespace smaa
{
    // the parameters as C++ values (Direct3d9SmaaParameters.h holds the one definition, shared with the HLSL)
    constexpr float kThreshold = static_cast<float>(SMAA_THRESHOLD);
    constexpr float kLocalContrast = static_cast<float>(SMAA_LOCAL_CONTRAST);
    constexpr float kLumaR = static_cast<float>(SMAA_LUMA_R), kLumaG = static_cast<float>(SMAA_LUMA_G), kLumaB = static_cast<float>(SMAA_LUMA_B);
    constexpr uint32_t kSearchSteps = SMAA_SEARCH_STEPS;
    constexpr uint32_t kMaxDistance = SMAA_MAX_DISTANCE;
    constexpr uint32_t kAreaSide = SMAA_AREA_SIDE;
    constexpr uint32_t kAreaWidth = SMAA_AREA_SIZE, kAreaHeight = SMAA_AREA_SIZE;
    constexpr uint32_t kCodes = SMAA_CODES;
    static_assert(kMaxDistance == 2 * kSearchSteps, "SMAA_MAX_DISTANCE must be 2 * SMAA_SEARCH_STEPS");
    static_assert(kAreaSide == kMaxDistance + 1, "SMAA_AREA_SIDE must be SMAA_MAX_DISTANCE + 1");
    static_assert(kAreaWidth == 4 * kAreaSide, "SMAA_AREA_SIZE must be 4 * SMAA_AREA_SIDE");
    static_assert(kCodes == 1 + 3 + 7 + 21 + 1, "SMAA_CODES: the codes 0 .. 32 of the search's fetch");

    // The crossing edges at an end of a line (the edges perpendicular to the line at the place it ends), as a code: 0 none, 1 on the "below" side of the
    // line (the row below a horizontal edge, the column right of a vertical one), 2 on the "above" side (the row above / the column left), 3 on both sides.
    // area(): the area between the edge and the revectorised silhouette inside the pixel at distance d1 from the line's near end and d2 from its far end
    // (the line is d1 + d2 + 1 pixels long; the near end is the left end of a horizontal line, the top end of a vertical one).  The silhouette is MLAA's:
    // from the middle of the near end's crossing edge (height -1/2 below, +1/2 above, 0 for none or both) to the middle of the line (height 0) to the
    // middle of the far end's crossing edge.  `above` is the area on the above / left side (the pixel there takes that share of this side's colour),
    // `below` the area on the below / right side.  Exact integration of the piecewise linear silhouette.
    void area(uint32_t nearCode, uint32_t farCode, uint32_t d1, uint32_t d2, double &above, double &below);

    // the area texture: kAreaWidth x kAreaHeight texels, row after row, A8R8G8B8 words (0xAARRGGBB): texel (nearCode * kAreaSide + d1, farCode *
    // kAreaSide + d2) has R = round(above * 255), G = round(below * 255), B = 0, A = 255
    std::vector<uint32_t> areaTexture();

    // One step of the search reads four texels of the edge texture: the pair of pixels k, k + 1 along the line, on both sides of it.  Channel "crossing"
    // (the edges across the line: R for a horizontal line, G for a vertical one) and channel "continuation" (the edges of the line itself: G / R) each come
    // back as
    //   code = 1 * e(k, above) + 3 * e(k + 1, above) + 7 * e(k, below) + 21 * e(k + 1, below)      (k / 32 in the fetch; every sum distinct)
    // searchStep(): what the step finds, from the definition of the line's end.  Searching towards the near end (k = p - 1, where pixel p + 1 is on the
    // line and has no crossing edge on its near side): 0 the line goes on past k, 1 it ends at p + 1, 2 at p, 3 at k; towards the far end (k = p, where
    // pixel p - 1 is on the line and has no crossing edge on its far side): 0 it goes on past k + 1, 1 it ends at p - 1, 2 at p.  `crossing`: the
    // crossing code at that end.  A code that is not such a sum (never produced by an exact fetch) ends the line where it is with no crossing (1).
    void searchStep(bool towardsNear, uint32_t crossingCode, uint32_t continuationCode, uint32_t &result, uint32_t &crossing);

    // the search texture: kCodes x kCodes texels, row = the continuation code, column = the crossing code, A8R8G8B8 words: R = the near search's result,
    // G = its crossing, B = the far search's result, A = its crossing (small integers, read back as round(value * 255))
    std::vector<uint32_t> searchTexture();
}
}

#endif
