// see SmokeDraw.h
// SmokeDraw.cpp -- one real StaticShader-textured primitive drawn through Camera / ShaderPrimitiveSorter / Graphics, then read back.
//
// Nothing here is original code: it is the smallest scene that exercises every piece of the render pipeline:
//   Camera::renderScene -> beginScene (applyState + ShaderPrimitiveSorter::setCurrentCamera) -> drawScene -> endScene,
//   ShaderPrimitiveSorter::pushCell / add / popCell -> Graphics::setStaticShader (plugin slot 43) ->
//   ShaderPrimitive::prepareToDraw / draw (slots 7 / 8) -> Graphics::drawTriangleStrip,
// on a real shader (vertex program compiled by the plugin, pixel program, sampler states) and a real texture, and reads the result back from the back buffer.
#include "SmokeDraw.h"

#include "Colors.h"
#include "Log.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "TreeFile.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/ShaderPrimitive.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureList.h"
#include "clientGraphics/VertexBufferFormat.h"
#include "clientGraphics/VertexBufferIterator.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace
{
    const char *const kShaderName = "shader/2d_texture.sht";
    const char *const kTextureName = "texture/grey.dds";

    const int kRectX = 200;
    const int kRectY = 120;
    const int kRectWidth = 256;
    const int kRectHeight = 128;

    const Texture *s_texture = nullptr;
    Shader        *s_shader = nullptr;
    StaticShader  *s_staticShader = nullptr;
    bool           s_expectedKnown = false;
    uint8_t        s_expected[3] = { 0, 0, 0 };      // r, g, b of the texture

    // a screen aligned textured quad in pixel coordinates (position | transformed | one 2d texture coordinate set)
    class SmokePrimitive : public ShaderPrimitive
    {
    public:
        SmokePrimitive() : m_vertexBuffer(makeFormat()) {}

        virtual const StaticShader &prepareToView() const { return *s_staticShader; }
        virtual const Vector getPosition_w() const { return Vector(0.0f, 0.0f, 0.0f); }
        virtual float getDepthSquaredSortKey() const { return 0.0f; }
        virtual int getVertexBufferSortKey() const { return m_vertexBuffer.getSortKey(); }

        virtual void prepareToDraw() const
        {
            DynamicVertexBuffer &vb = m_vertexBuffer;
            vb.lock(4);
            {
                VertexBufferWriteIterator v = vb.begin();
                const float x0 = static_cast<float>(kRectX), y0 = static_cast<float>(kRectY);
                const float x1 = static_cast<float>(kRectX + kRectWidth), y1 = static_cast<float>(kRectY + kRectHeight);
                const float corners[4][4] = { { x0, y0, 0.0f, 0.0f }, { x1, y0, 1.0f, 0.0f }, { x0, y1, 0.0f, 1.0f }, { x1, y1, 1.0f, 1.0f } };
                for (int i = 0; i < 4; ++i)
                {
                    v.setPosition(corners[i][0], corners[i][1], 1.0f);
                    v.setOoz(1.0f);
                    v.setTextureCoordinates(0, corners[i][2], corners[i][3]);
                    ++v;
                }
            }
            vb.unlock();
            Graphics::setVertexBuffer(vb);
        }

        virtual void draw() const { Graphics::drawTriangleStrip(); }

    private:
        static VertexBufferFormat makeFormat()
        {
            VertexBufferFormat format;
            format.setPosition();
            format.setTransformed();
            format.setNumberOfTextureCoordinateSets(1);
            format.setTextureCoordinateSetDimension(0, 2);
            return format;
        }

        mutable DynamicVertexBuffer m_vertexBuffer;
    };

    SmokePrimitive *s_primitive = nullptr;

    // the camera the scene is rendered with: drawScene hands the primitive to the sorter and lets popCell draw it
    class SmokeCamera : public Camera
    {
    public:
        SmokeCamera() : Camera() { setViewport(0, 0, Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight()); }
        virtual void drawScene() const
        {
            const Texture *environment = TextureList::fetchDefaultEnvironmentTexture();
            ShaderPrimitiveSorter::pushCell(environment, false, 0.0f, PackedArgb::solidWhite);
            ShaderPrimitiveSorter::add(*s_primitive);
            ShaderPrimitiveSorter::popCell();
            environment->release();
        }
    };

    SmokeCamera *s_camera = nullptr;

    unsigned expand5(unsigned v) { return (v << 3) | (v >> 2); }
    unsigned expand6(unsigned v) { return (v << 2) | (v >> 4); }

    // the colour of a DXT1 texture whose every block is the same single colour (all indices 0 or c0 == c1); false when the texture is not uniform
    bool decodeUniformDxt1(const std::vector<uint8_t> &dds, uint8_t rgb[3])
    {
        if (dds.size() < 136 || std::memcmp(&dds[0], "DDS ", 4) != 0 || std::memcmp(&dds[84], "DXT1", 4) != 0)
            return false;
        uint32_t height = 0, width = 0;
        std::memcpy(&height, &dds[12], 4);
        std::memcpy(&width, &dds[16], 4);
        const size_t blocks = static_cast<size_t>((width + 3) / 4) * ((height + 3) / 4);
        if (dds.size() < 128 + blocks * 8)
            return false;
        for (size_t b = 1; b < blocks; ++b)
            if (std::memcmp(&dds[128], &dds[128 + b * 8], 8) != 0)
                return false;
        uint16_t c0 = 0, c1 = 0;
        uint32_t indices = 0;
        std::memcpy(&c0, &dds[128], 2);
        std::memcpy(&c1, &dds[130], 2);
        std::memcpy(&indices, &dds[132], 4);
        if (indices != 0 && c0 != c1)
            return false;
        rgb[0] = static_cast<uint8_t>(expand5((c0 >> 11) & 31u));
        rgb[1] = static_cast<uint8_t>(expand6((c0 >> 5) & 63u));
        rgb[2] = static_cast<uint8_t>(expand5(c0 & 31u));
        return true;
    }

    // reads an uncompressed true colour TGA (what the plugin's back buffer screenshot writes) and returns pixel (x, y) as 0xAARRGGBB
    bool readTgaPixel(const std::vector<uint8_t> &tga, int x, int y, uint32_t &argb, int &width, int &height)
    {
        if (tga.size() < 18)
            return false;
        const int idLength = tga[0];
        const int type = tga[2];
        width = tga[12] | (tga[13] << 8);
        height = tga[14] | (tga[15] << 8);
        const int bpp = tga[16];
        const bool topOrigin = (tga[17] & 0x20) != 0;
        if (type != 2 || (bpp != 24 && bpp != 32) || x < 0 || y < 0 || x >= width || y >= height)
            return false;
        const int bytes = bpp / 8;
        const int row = topOrigin ? y : height - 1 - y;
        const size_t offset = 18 + static_cast<size_t>(idLength) + (static_cast<size_t>(row) * static_cast<size_t>(width) + static_cast<size_t>(x)) * static_cast<size_t>(bytes);
        if (offset + static_cast<size_t>(bytes) > tga.size())
            return false;
        argb = 0xff000000u | (static_cast<uint32_t>(tga[offset + 2]) << 16) | (static_cast<uint32_t>(tga[offset + 1]) << 8) | tga[offset];
        return true;
    }

    bool readFile(const std::string &path, std::vector<uint8_t> &out)
    {
        FILE *f = std::fopen(path.c_str(), "rb");
        if (!f)
            return false;
        std::fseek(f, 0, SEEK_END);
        const long size = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        out.resize(static_cast<size_t>(size));
        const size_t got = size > 0 ? std::fread(&out[0], 1, out.size(), f) : 0;
        std::fclose(f);
        return got == out.size();
    }
}

bool SmokeDraw::prepare(const TreeFile &vfs)
{
    s_texture = TextureList::fetch(kTextureName);
    if (!s_texture)
    {
        Log::write("Smoke draw: texture %s could not be loaded", kTextureName);
        return false;
    }
    std::vector<uint8_t> dds;
    s_expectedKnown = vfs.open(kTextureName, dds) && decodeUniformDxt1(dds, s_expected);
    if (s_expectedKnown)
        Log::write("Smoke draw: %s is a uniform DXT1 texture, colour %d %d %d", kTextureName, s_expected[0], s_expected[1], s_expected[2]);

    s_shader = ShaderTemplateList::fetchModifiableShader(kShaderName);
    s_staticShader = s_shader ? s_shader->getStaticShader() : nullptr;
    if (!s_staticShader || !s_staticShader->isValid())
    {
        Log::write("Smoke draw: shader %s could not be built (valid=%d)", kShaderName, s_staticShader ? 1 : 0);
        return false;
    }
    std::vector<Tag> tags;
    s_staticShader->getTextureTags(tags);
    if (tags.empty())
    {
        Log::write("Smoke draw: shader %s has no texture", kShaderName);
        return false;
    }
    s_staticShader->setTexture(tags[0], *s_texture);
    Log::write("Smoke draw: shader %s: %d pass(es), phase %d, vertex shader %d, texture tag %08x", kShaderName, s_staticShader->getNumberOfPasses(),
               s_staticShader->getPhase(), s_staticShader->usesVertexShader() ? 1 : 0, static_cast<unsigned>(tags[0]));

    s_primitive = new SmokePrimitive;
    s_camera = new SmokeCamera;
    return true;
}

void SmokeDraw::drawFrame()
{
    if (s_camera)
        s_camera->renderScene();
}

SmokeDraw::Layout SmokeDraw::layout()
{
    Layout l = { kRectX, kRectY, kRectWidth, kRectHeight };
    return l;
}

bool SmokeDraw::verify(const std::string &scratchPrefix, unsigned clearArgb)
{
    const GlScreenShotFormat savedFormat = Graphics::getScreenShotFormat();
    Graphics::setScreenShotFormat(GSSF_tga);
    const bool shot = Graphics::screenShot(scratchPrefix.c_str());
    Graphics::setScreenShotFormat(savedFormat);
    if (!shot)
    {
        Log::write("Smoke draw: back buffer read-back failed (Graphics::screenShot)");
        return false;
    }
    std::vector<uint8_t> tga;
    const std::string path = scratchPrefix + ".tga";
    if (!readFile(path, tga))
    {
        Log::write("Smoke draw: cannot read %s", path.c_str());
        return false;
    }
    std::remove(path.c_str());
    int width = 0, height = 0;
    uint32_t inside = 0, outside = 0;
    if (!readTgaPixel(tga, kRectX + kRectWidth / 2, kRectY + kRectHeight / 2, inside, width, height) || !readTgaPixel(tga, kRectX - 8, kRectY + kRectHeight / 2, outside, width, height))
    {
        Log::write("Smoke draw: unusable screenshot (%dx%d, %u bytes)", width, height, static_cast<unsigned>(tga.size()));
        return false;
    }
    Log::write("Smoke draw: back buffer %dx%d, pixel inside the primitive %08x, outside %08x (clear colour %08x)", width, height, inside, outside, clearArgb);
    bool ok = (outside & 0x00ffffffu) == (clearArgb & 0x00ffffffu);
    if (!ok)
        Log::write("Smoke draw: FAILED: the pixel outside the primitive is not the clear colour");
    if (s_expectedKnown)
    {
        const int dr = std::abs(static_cast<int>((inside >> 16) & 0xff) - s_expected[0]);
        const int dg = std::abs(static_cast<int>((inside >> 8) & 0xff) - s_expected[1]);
        const int db = std::abs(static_cast<int>(inside & 0xff) - s_expected[2]);
        if (dr > 2 || dg > 2 || db > 2)
        {
            Log::write("Smoke draw: FAILED: inside pixel %08x differs from the texture colour %d %d %d", inside, s_expected[0], s_expected[1], s_expected[2]);
            ok = false;
        }
    }
    else if ((inside & 0x00ffffffu) == (clearArgb & 0x00ffffffu))
    {
        Log::write("Smoke draw: FAILED: the primitive left the clear colour untouched");
        ok = false;
    }
    if (ok)
        Log::write("Smoke draw: OK (textured primitive on the back buffer matches the texture)");
    return ok;
}

void SmokeDraw::shutdown()
{
    delete s_camera;
    s_camera = nullptr;
    delete s_primitive;
    s_primitive = nullptr;
    if (s_shader)
        s_shader->release();
    s_shader = nullptr;
    s_staticShader = nullptr;
    if (s_texture)
        s_texture->release();
    s_texture = nullptr;
}
