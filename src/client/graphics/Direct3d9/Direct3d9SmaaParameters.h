// no original counterpart: the parameters of SMAA 1x, shared by the C++ tables
// (Direct3d9SmaaTables.h) and the HLSL of the three passes (Direct3d9Smaa.hlsl).
// Direct3d9SmaaParameters.h
//
// Implements a published algorithm (Jimenez, Echevarria, Sousa, Gutierrez, "SMAA: Enhanced Subpixel Morphological
// Antialiasing", Eurographics 2012); the threshold is the paper's default.  No code from any other project.
//
// Plain #define lines only: the file is read by the C++ compiler and by the HLSL compiler (fxc, D3DCompile), so it holds nothing either cannot parse.
// It is part of the shader source: a change here changes the hash recorded in Direct3d9SmaaShaders.h, and the test dxv_sm_shaders then fails until
// scripts/build/Regen-SmaaShaders.ps1 is run.
#ifndef DIRECT3D9_SMAA_PARAMETERS_H
#define DIRECT3D9_SMAA_PARAMETERS_H

// the luma step of an edge (the paper's default)
#define SMAA_THRESHOLD 0.1
// an edge is dropped when a neighbouring edge has more than this times its contrast (the paper's local contrast adaptation)
#define SMAA_LOCAL_CONTRAST 2.0
// luma weights (Rec. 709), applied to the stored (gamma encoded) values
#define SMAA_LUMA_R 0.2126
#define SMAA_LUMA_G 0.7152
#define SMAA_LUMA_B 0.0722
// steps of two pixels per direction: a line is followed up to 32 pixels each way
#define SMAA_SEARCH_STEPS 16
// the distances to a line's ends: 0 .. SMAA_MAX_DISTANCE (= 2 * SMAA_SEARCH_STEPS)
#define SMAA_MAX_DISTANCE 32
// one block of the area texture per pair of crossing codes: SMAA_AREA_SIDE x SMAA_AREA_SIDE texels (= SMAA_MAX_DISTANCE + 1)
#define SMAA_AREA_SIDE 33
// the area texture: 4 x 4 blocks (crossing code at the near end x crossing code at the far end): SMAA_AREA_SIZE x SMAA_AREA_SIZE texels
#define SMAA_AREA_SIZE 132
// one bilinear fetch of the search gives k / 32 for k = 0 .. 32 in each channel: the search texture is SMAA_CODES x SMAA_CODES texels
#define SMAA_CODES 33

#endif
