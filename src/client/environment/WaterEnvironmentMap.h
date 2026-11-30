// WaterEnvironmentMap.h -- the body of GroundEnvironment::updateWaterEnvironmentMap as a template over the texture class.
//
//
// What it does.  With a gradient sky texture (the environment block's sky colours: time of day across, sky height down):
//   * the texture is locked read only (TF_ARGB_8888, the whole of level 0, CF_none); the pixel column ftol((width - 1) * normalizedTimeRatio) is read at 32 rows spaced
//     pitch * (height / 32) bytes apart: 32 colours from the zenith (row 0) towards the horizon (row 31 * height / 32);
//   * every colour is darkened by a quarter: PackedRgb::linearInterpolate(colour, solid black, 0.25f) (per channel colour + ftol(-colour * 0.25f));
//   * the 32 x 32 sky environment cube map (+0xb8) is painted, every lock discarding the contents: face 2 (+Y) all colour 0, face 3 (-Y) all colour 31 (the horizon colour),
//     the side faces 0, 1, 4 and 5 rows 0 .. 15 colour [floor(row * row / 8)] (the original takes ftol(-32 * (row / 16)^2), a negative index it subtracts) and rows 16 .. 31 colour 31;
//   * the cube map becomes the global texture '_SKY' (0x5f534b59).
// Without a gradient sky texture the six 1 x 1 faces of the clear colour cube map (+0xbc) take the clear colour, and that cube map becomes '_SKY'.
// A pixel is stored B, G, R, 0xff.
//
// The template needs of the texture class: getWidth(), getHeight(), lockReadOnly(LockData &) const, lock(LockData &), unlock(LockData &) const and the LockData of
// TextureGraphicsData (Texture satisfies them; the differential test passes a double).
#ifndef SWG_CLIENT_ENVIRONMENT_WATERENVIRONMENTMAP_H
#define SWG_CLIENT_ENVIRONMENT_WATERENVIRONMENTMAP_H

#include "Colors.h"
#include "X87Precision.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureFormat.h"

#include <cstdint>

namespace WaterEnvironmentMap
{
    const uint32_t kSkyTag = 0x5f534b59;                                                                  // '_SKY'

    namespace detail
    {
        inline int zenithRow(int) { return 0; }
        inline int horizonRow(int) { return 31; }
        inline int sideRow(int row) { return row < 16 ? (row * row) / 8 : 31; }

        // paints one 32 x 32 face; colorOfRow picks the colour of a row
        template <class TextureT>
        void paintFace(TextureT &cubeMap, CubeFace face, const PackedRgb *colors, int (*colorOfRow)(int))
        {
            TextureGraphicsData::LockData lockData(TF_ARGB_8888, face, 0, 0, 0, 32, 32, true);
            cubeMap.lock(lockData);
            uint8_t *const base = static_cast<uint8_t *>(lockData.getPixelData());
            for (int row = 0; row < 32; ++row)
            {
                const PackedRgb &color = colors[colorOfRow(row)];
                uint8_t *pixel = base + lockData.getPitch() * row;
                for (int column = 0; column < 32; ++column)
                {
                    *pixel++ = color.b;
                    *pixel++ = color.g;
                    *pixel++ = color.r;
                    *pixel++ = 0xff;
                }
            }
            cubeMap.unlock(lockData);
        }
    }

    // `setGlobalTexture(tag, texture)` stands for Graphics::setGlobalTexture
    template <class TextureT, class SetGlobalTexture>
    void paint(const TextureT *gradientSkyTexture, float normalizedTimeRatio, PackedRgb clearColor, TextureT *skyEnvironmentMap, TextureT *clearColorTexture,
               SetGlobalTexture setGlobalTexture)
    {
        typedef TextureGraphicsData::LockData LockData;
        if (gradientSkyTexture)
        {
            if (!skyEnvironmentMap)
                return;
            PackedRgb colors[32];                                                                         // 96 zero bytes
            {
                const int width = gradientSkyTexture->getWidth();                                         // +0x18
                const int height = gradientSkyTexture->getHeight();                                       // +0x1c
                LockData lockData(TF_ARGB_8888, 0, 0, 0, width, height, false);                           // level 0, x 0, y 0, no discard; the cube face is CF_none (6)
                gradientSkyTexture->lockReadOnly(lockData);
                // fild (width - 1); fmul normalizedTimeRatio; call __ftol (truncation toward zero)
                const X87::Rounder rd;
                const int column = static_cast<int>(rd(static_cast<double>(width - 1) * static_cast<double>(normalizedTimeRatio)));
                const int rowStride = lockData.getPitch() * ((height + ((height >> 31) & 0x1f)) >> 5);    // pitch * (height / 32)
                const uint8_t *pixel = static_cast<const uint8_t *>(lockData.getPixelData()) + column * 4;
                for (int i = 0; i < 32; ++i)
                {
                    colors[i].r = pixel[2];                                                               // B, G, R, A in memory
                    colors[i].g = pixel[1];
                    colors[i].b = pixel[0];
                    pixel += rowStride;
                }
                gradientSkyTexture->unlock(lockData);
            }
            for (int i = 0; i < 32; ++i)
                colors[i] = PackedRgb::linearInterpolate(colors[i], PackedRgb::solidBlack, 0.25f);

            detail::paintFace(*skyEnvironmentMap, CF_positiveY, colors, &detail::zenithRow);              // face 2
            detail::paintFace(*skyEnvironmentMap, CF_negativeY, colors, &detail::horizonRow);             // face 3
            for (int face = 0; face < 6; ++face)
                if (face != 2 && face != 3)
                    detail::paintFace(*skyEnvironmentMap, static_cast<CubeFace>(face), colors, &detail::sideRow);
            setGlobalTexture(kSkyTag, *skyEnvironmentMap);
            return;
        }

        if (!clearColorTexture)
            return;
        for (int face = 0; face < 6; ++face)
        {
            LockData lockData(TF_ARGB_8888, static_cast<CubeFace>(face), 0, 0, 0, 1, 1, true);
            clearColorTexture->lock(lockData);
            uint8_t *const pixel = static_cast<uint8_t *>(lockData.getPixelData());
            pixel[0] = clearColor.b;
            pixel[1] = clearColor.g;
            pixel[2] = clearColor.r;
            pixel[3] = 0xff;
            clearColorTexture->unlock(lockData);
        }
        setGlobalTexture(kSkyTag, *clearColorTexture);
    }
}

#endif
