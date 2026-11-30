// enum values proven by the TextureFormatInfo table (exe) and the Texture::install fallback lists
// no TF_L_8 / TF_ABGR_16F / TF_ABGR_32F / TF_Native; index 12 = TF_A_8, 13 = TF_P_8, count 14).
//
#ifndef SWG_CLIENT_GRAPHICS_CORE_TEXTUREFORMAT_H
#define SWG_CLIENT_GRAPHICS_CORE_TEXTUREFORMAT_H

// Underlying type fixed to int so the forward declaration in GraphicsApi.h (`enum TextureFormat : int;`) matches.
enum TextureFormat : int
{
    TF_ARGB_8888,
    TF_ARGB_4444,
    TF_ARGB_1555,
    TF_XRGB_8888,
    TF_RGB_888,
    TF_RGB_565,
    TF_RGB_555,
    TF_DXT1,
    TF_DXT2,
    TF_DXT3,
    TF_DXT4,
    TF_DXT5,
    TF_A_8,
    TF_P_8,         // palettized, special palette for normal maps ('PNM1' DDS fourcc)
    TF_Count
};

enum CubeFace
{
    CF_positiveX,
    CF_negativeX,
    CF_positiveY,
    CF_negativeY,
    CF_positiveZ,
    CF_negativeZ,
    CF_none
};

enum TextureCreationFlags
{
    TCF_cubeMap      = (1 << 0),
    TCF_renderTarget = (1 << 1),
    TCF_dynamic      = (1 << 2)
};

#endif
