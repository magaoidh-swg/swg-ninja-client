// PixelSaturateRewriter.h -- the saturated variant of a game pixel program, and the rule of which draws use it (new code, no counterpart in the original).
// Part of the static library swg_d3d9_hdr_census, so tests/dxvk_visuals/hdr23 checks the same code on hand-made token streams.
//
// Why.  With [ClientImprovements] hdrHighlights=1 the frame is drawn into a 16-bit float target, which clamps nothing: a pixel program that writes 1.4 keeps
// 1.4, where the game's 8 bit back buffer kept 1.0.  Direct3D 9 has no render state that clamps a program's output, so a draw that must stay within 0 .. 1
// gets a variant of its program whose output is saturated:
//   ps_2_0 and above  every instruction that writes oC0 gets the _sat result modifier (D3DSPDM_SATURATE).  DXVK accepts it on an oC0 write (the system's
//                     runtime refuses it; the HDR output is DXVK's only).
//   ps_1_x            the output is r0 at the end of the program, and r0 is also a temporary: the last write of each of r, g, b, a gets _sat (a write of
//                     several channels saturates them all; an earlier channel is written again later anyway).  When a last write cannot take a result
//                     modifier (a texture instruction writing r0, ps_1_4), "mov_sat r0, r0" is appended instead.
// Nothing else changes: the rewritten stream has the same instructions, registers and constants.  A program whose output is already saturated is left
// as it is (Result::AlreadySaturated).
//
// The rule (saturateDraw), decided at each draw from the device's state as the plugin's caches hold it (at draw time):
//   * no pixel program (fixed function): never -- DXVK clamps the fixed-function stages' arithmetic;
//   * a program that cannot exceed 1 ("sat" or "bounded" in the census of HdrShaderCensus.h): never, it needs no variant;
//   * the UI phase (after the game's marker E_uiBegins): always -- the UI stays SDR;
//   * the scene phase: never by default, as the HDR measurement recommends (everything above white is kept: the light sums, the armour glints, the
//     emissive spots); with the test switch SWG_HDR_SCENE_CLAMP=1 the stricter rule instead: saturated unless the draw adds light (alpha blending on,
//     DESTBLEND ONE, BLENDOP ADD or MAX) or it is the bloom's composite (the program 2d_bloom.psh).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Direct3d9
{
    namespace PixelSaturate
    {
        enum class Result
        {
            Rewritten,                     // `tokens` is the saturated variant
            AlreadySaturated,              // r, g, b and a of the output are saturated already: no variant needed (`tokens` empty)
            NotAPixelShader,               // no pixel shader version token
            Unparsed                       // a token stream this rewriter does not understand (no end token, a parameter where an instruction belongs)
        };
        struct Output
        {
            Result result = Result::Unparsed;
            std::vector<uint32_t> tokens;  // the variant (Rewritten only), end token included
            unsigned saturatedWrites = 0;  // instructions that got _sat
            bool appended = false;         // ps_1_x: "mov_sat r0, r0" was appended
            std::string why;               // what was done, or why nothing was
        };
        // `tokens` points at the version token; at most `maxTokens` are read
        Output rewrite(const uint32_t *tokens, size_t maxTokens);
        const char *resultName(Result r);

        // ---- the rule ----------------------------------------------------------------------------------------------------------------------------------
        enum class Phase { Scene, Ui };
        struct DrawFacts
        {
            Phase phase = Phase::Scene;
            bool sceneClamp = false;       // SWG_HDR_SCENE_CLAMP=1 (test switch): the stricter rule in the scene phase
            bool hasProgram = false;       // a pixel program is bound (false: fixed function)
            bool canExceed = true;         // the program's census class is neither "sat" nor "bounded"
            bool alphaBlend = false;       // D3DRS_ALPHABLENDENABLE
            unsigned blendOp = 1;          // D3DRS_BLENDOP (1 ADD, 2 SUBTRACT, 3 REVSUBTRACT, 4 MIN, 5 MAX)
            unsigned destBlend = 1;        // D3DRS_DESTBLEND (2 ONE)
            bool bloomComposite = false;   // the program is the bloom's composite (2d_bloom.psh)
        };
        bool addsLight(const DrawFacts &f);
        bool saturateDraw(const DrawFacts &f);
        // the program the bloom's composite draws with, by its file name as the engine names it (any directory)
        bool isBloomComposite(const char *programFileName);
    }
}
