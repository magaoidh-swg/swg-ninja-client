// TextureFormatInfo.cpp -- the texture format table (16 entries, the values of the original exe); getInfo, setSupported
#include "clientGraphics/TextureFormatInfo.h"
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    // In the exe every entry starts with supported == false (plugins call setSupported during install).
    // The exe table has 16 entries: the TF_Count (14) named formats, then two all-zero entries (the
    // format-name strings follow).  The graphics plugins write all 16 through the unchecked setSupported (s207_r.dll
    // loops format = 0 .. 0xf), so a 14-entry table here let the plugin overwrite the globals that follow it (found at
    // integration: the [SharedUtility] cache string was clobbered and freed as garbage at exit).
    TextureFormatInfo s_info[16] =
    {
        {false, false, 4, 8, 8, 8, 8, 0xff000000u, 0x00ff0000u, 0x0000ff00u, 0x000000ffu, 0, 0, 0,  "TF_ARGB_8888"},
        {false, false, 2, 4, 4, 4, 4, 0x0000f000u, 0x00000f00u, 0x000000f0u, 0x0000000fu, 0, 0, 0,  "TF_ARGB_4444"},
        {false, false, 2, 1, 5, 5, 5, 0x00008000u, 0x00007c00u, 0x000003e0u, 0x0000001fu, 0, 0, 0,  "TF_ARGB_1555"},
        {false, false, 4, 0, 8, 8, 8, 0x00000000u, 0x00ff0000u, 0x0000ff00u, 0x000000ffu, 0, 0, 0,  "TF_XRGB_8888"},
        {false, false, 3, 0, 8, 8, 8, 0x00000000u, 0x00ff0000u, 0x0000ff00u, 0x000000ffu, 0, 0, 0,  "TF_RGB_888"},
        {false, false, 2, 0, 5, 6, 5, 0x00000000u, 0x0000f800u, 0x000007e0u, 0x0000001fu, 0, 0, 0,  "TF_RGB_565"},
        {false, false, 2, 0, 5, 5, 5, 0x00000000u, 0x00007c00u, 0x000003e0u, 0x0000001fu, 0, 0, 0,  "TF_RGB_555"},
        {false, true,  0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 8,  "TF_DXT1"},
        {false, true,  0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 16, "TF_DXT2"},
        {false, true,  0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 16, "TF_DXT3"},
        {false, true,  0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 16, "TF_DXT4"},
        {false, true,  0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 16, "TF_DXT5"},
        {false, false, 1, 8, 0, 0, 0, 0x000000ffu, 0, 0, 0, 0, 0, 0, "TF_A_8"},
        {false, false, 1, 0, 8, 8, 8, 0, 0, 0, 0, 1, 1, 1,  "TF_P_8"},
        {false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  nullptr},
        {false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  nullptr},
    };
    SWG_ORIGINAL_LAYOUT(sizeof(s_info) == 16 * 0x38, "the exe table is 16 entries of 0x38 bytes");
}

// returns &table[format] (no range check in release)
const TextureFormatInfo &TextureFormatInfo::getInfo(TextureFormat format)
{
    return s_info[format];
}

// table[format].supported = supported
void TextureFormatInfo::setSupported(TextureFormat format, bool supported)
{
    s_info[format].supported = supported;
}
