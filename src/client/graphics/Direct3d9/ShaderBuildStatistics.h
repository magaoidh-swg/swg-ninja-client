// what recon_s207_r.dll's shader builds cost.
// ShaderBuildStatistics.h
//
#pragma once

struct ShaderBuildStatistics
{
    unsigned size;                    // the caller sets sizeof(ShaderBuildStatistics)
    unsigned cacheActive;             // 1: [ClientImprovements] shaderCache in use; 0: the v1.0 path
    unsigned timing;                  // 1: the counters below run
    // vertex programs: VertexShaderData::create, one per program and texture coordinate set assignment
    unsigned vertexPrograms;          // create calls
    unsigned assembled;               // "//asm" programs assembled (ShaderAssembler)
    unsigned compiled;                // "//hlsl" programs compiled (the original s207_r.dll's D3DXCompileShader)
    unsigned fromMemory;              // token streams taken from the cache's memory layer
    unsigned fromDisk;                // ... from its disk layer
    unsigned staleEntries;            // cache entries whose include files changed (rebuilt)
    unsigned duplicateBuilds;         // a program built again that this process had built before (same source, macros, profile)
    // GPU skinning variants (VertexShaderData::skinnedShaderFor)
    unsigned skinnedVariants;         // variants made (built or refused)
    unsigned skinnedRewrites;         // ... by the rewriter (the rest from the cache)
    // pixel shaders: PixelShaderProgramData, tokens from the asset
    unsigned pixelShaders;
    double assembleMs;
    double compileMs;
    double createVertexMs;            // CreateVertexShader of the plain programs
    double rewriteMs;                 // GetFunction + SkinningShaderRewriter::rewrite
    double createSkinnedMs;           // CreateVertexShader of the skinned variants
    double createPixelMs;             // CreatePixelShader
    double cacheLookupMs;             // keys, lookups, include file checks (the disk reads among them)
    double cacheStoreMs;              // entries written
    double totalMs;                   // all of the above
    double worstFrameMs;              // the frame (present to present) with the most build time
    unsigned worstFrameBuilds;
    unsigned framesWithBuilds;
    unsigned diskEntriesStored;       // entry files written
    unsigned diskEntriesRejected;     // entry files that did not verify (corrupt, other version, ...)
};
