// Bloom.cpp -- see Bloom.h.
#include "Bloom.h"

#include "ConfigFile.h"
#include "ExitChain.h"
#include "LocalMachineOptionManager.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "Tag.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/Texture.h"
#include "clientGraphics/TextureFormat.h"
#include "clientGraphics/TextureList.h"
#include "clientGraphics/VertexBufferFormat.h"

#include <cmath>

namespace
{
    const Tag TAG_MAIN = TAG_STR("MAIN");   // 0x4d41494e
    const Tag TAG_SMAL = TAG_STR("SMAL");   // 0x534d414c

    float s_weightMultiplier = 1.75f;
    float s_standardDeviation = 6.0f;
    StaticShader *s_bloomShader = nullptr;       // shader/2d_bloom.sht
    StaticShader *s_blurShader = nullptr;        // shader/2d_blur.sht
    StaticShader *s_downsampleShader = nullptr;  // shader/2d_downsample_4x4.sht
    Texture *s_blurTargetB = nullptr;
    Texture *s_blurTargetA = nullptr;
    Texture *s_smallTexture = nullptr;           // a quarter of the frame buffer in each direction
    Texture *s_mainTexture = nullptr;            // the scene
    bool s_active = false;
    bool s_optionEnabled = false;

    const uint32_t kVertexFormat = 0x1103;       // position | transformed | 1 texture coordinate set of 2 floats

    // The constants (float pi) (float e).
    const float kPi = 3.14159274101257f;
    const float kE = 2.71828174591064f;
}

bool Bloom::isSupported() { return Graphics::getShaderCapability() > 0x1ff; }

void Bloom::setEnabled(bool enabled) { s_optionEnabled = enabled; }

bool Bloom::getEnabled() { return s_optionEnabled; }
bool Bloom::isActive() { return s_active; }
float Bloom::getStandardDeviation() { return s_standardDeviation; }
float Bloom::getWeightMultiplier() { return s_weightMultiplier; }
void Bloom::setParametersForTesting(float standardDeviation, float weightMultiplier)
{
    s_standardDeviation = standardDeviation;
    s_weightMultiplier = weightMultiplier;
}

void Bloom::install(const ConfigFile &config)
{
    ExitChain::add(remove, "Bloom::remove", 0, false);
    if (LocalMachineOptionManager::isInstalled())
        LocalMachineOptionManager::registerOption(s_optionEnabled, "ClientGame/Bloom", "enable");   // the saved value replaces the default off
    s_standardDeviation = config.getKeyFloat("ClientGame/Bloom", "standardDeviation", 0, 6.0f);
    s_weightMultiplier = config.getKeyFloat("ClientGame/Bloom", "weightMultiplier", 0, 1.75f);
    if (s_optionEnabled)
        enable();
}

void Bloom::enable()
{
    if (s_active)
        return;
    if (isSupported())
    {
        Graphics::addDeviceLostCallback(releaseResources);
        Graphics::addDeviceRestoredCallback(createResources);
        Graphics::setBloomEnabled(true);
        createResources();
        s_active = true;
        return;
    }
    s_optionEnabled = false;
    s_active = false;
}

// also, the exit chain function
void Bloom::disable()
{
    if (!s_active)
        return;
    releaseResources();
    Graphics::removeDeviceLostCallback(releaseResources);
    Graphics::removeDeviceRestoredCallback(createResources);
    Graphics::setBloomEnabled(false);
    s_optionEnabled = false;
    s_active = false;
}

void Bloom::remove() { disable(); }

void Bloom::createResources()
{
    const int quarterWidth = Graphics::getFrameBufferMaxWidth() / 4;    // (v + (v >> 31 & 3)) >> 2
    const int quarterHeight = Graphics::getFrameBufferMaxHeight() / 4;
    const TextureFormat format = TF_ARGB_8888;
    s_mainTexture = TextureList::fetch(true, false, Graphics::getFrameBufferMaxWidth(), Graphics::getFrameBufferMaxHeight(), 1, &format, 1);
    s_downsampleShader = dynamic_cast<StaticShader *>(ShaderTemplateList::fetchModifiableShader("shader/2d_downsample_4x4.sht"));
    s_smallTexture = TextureList::fetch(true, false, quarterWidth, quarterHeight, 1, &format, 1);
    s_blurShader = dynamic_cast<StaticShader *>(ShaderTemplateList::fetchModifiableShader("shader/2d_blur.sht"));
    s_blurTargetA = TextureList::fetch(true, false, quarterWidth, quarterHeight, 1, &format, 1);
    s_blurTargetB = TextureList::fetch(true, false, quarterWidth, quarterHeight, 1, &format, 1);
    s_bloomShader = dynamic_cast<StaticShader *>(ShaderTemplateList::fetchModifiableShader("shader/2d_bloom.sht"));
    s_bloomShader->setTexture(TAG_MAIN, *s_mainTexture);
    s_bloomShader->setTexture(TAG_SMAL, *s_smallTexture);
}

void Bloom::releaseResources()
{
    if (s_downsampleShader)
    {
        s_downsampleShader->release();
        s_downsampleShader = nullptr;
    }
    if (s_blurShader)
    {
        s_blurShader->release();
        s_blurShader = nullptr;
    }
    if (s_bloomShader)
    {
        s_bloomShader->release();
        s_bloomShader = nullptr;
    }
    Texture **const textures[] = { &s_mainTexture, &s_smallTexture, &s_blurTargetA, &s_blurTargetB };
    for (Texture **texture : textures)
        if (*texture)
        {
            (*texture)->release();
            *texture = nullptr;
        }
}

// the 16 one sided gaussian weights, normalised so that both sides sum to weightMultiplier, plus the sampling step (constant 16).
// The weights are computed on the x87 stack exactly as the original does (pow of the CRT included: fyl2x + the tail), so the
// results depend on the precision control the caller set (the retail client runs at 24 bits) the same way.
void Bloom::setBlurConstants(float dx, float dy)
{
    float c[17 * 4];
    for (int k = 0; k < 17; ++k)
    {
        c[k * 4 + 0] = 0.0f;
        c[k * 4 + 1] = 0.0f;
        c[k * 4 + 2] = 0.0f;
        c[k * 4 + 3] = 1.0f;
    }
    c[16 * 4 + 0] = dx;
    c[16 * 4 + 1] = dy;
#if defined(_MSC_VER) && defined(_M_IX86)
    const float sigma = s_standardDeviation;
    const float multiplier = s_weightMultiplier;
    const float one = 1.0f;
    const float half = 0.5f;
    const float pi = kPi;
    const float e = kE;
    float inverseTwoVariance;
    float norm;
    float x;
    int index;
    float *const table = c;
    __asm {
        fld   sigma
        fld   st(0)
        fmul  st(0), st(1)
        fadd  st(0), st(0)
        fdivr one                       ; 1 / (2 sigma^2)
        fstp  inverseTwoVariance
        fld   pi
        fadd  st(0), st(0)
        fsqrt
        fmul  st(0), st(1)
        fdivr one                       ; 1 / (sigma sqrt(2 pi))
        fstp  norm
        fstp  st(0)
        xor   esi, esi
    weightLoop:
        mov   index, esi
        fild  index
        fstp  x
        fld   e
        fld   x
        fmul  x
        fmul  inverseTwoVariance
        fchs
        fxch  st(1)                     ; CRT pow(e, -(x * x / (2 sigma^2)))
        fyl2x
        fld   st(0)
        frndint
        fsubr st(1), st(0)
        fxch  st(1)
        fchs
        f2xm1
        fld1
        faddp st(1), st(0)
        fscale
        fstp  st(1)
        fmul  norm
        cmp   esi, 0
        jne   notCentre
        fmul  half
    notCentre:
        mov   eax, esi
        shl   eax, 4
        add   eax, table
        inc   esi
        fst   dword ptr [eax]
        fst   dword ptr [eax + 4]
        fst   dword ptr [eax + 8]
        fstp  dword ptr [eax + 12]
        cmp   esi, 16
        jl    weightLoop
        fldz
        mov   eax, table
        mov   ecx, 16
    sumLoop:
        fld   dword ptr [eax]
        add   eax, 16
        dec   ecx
        fadd  st(0), st(0)
        faddp st(1), st(0)
        jne   sumLoop
        fdivr one                       ; 1 / sum
        mov   eax, table
        mov   ecx, 16
    scaleLoop:
        fld   st(0)
        add   eax, 16
        dec   ecx
        fmul  dword ptr [eax - 16]
        fmul  multiplier
        fst   dword ptr [eax - 16]
        fst   dword ptr [eax - 12]
        fst   dword ptr [eax - 8]
        fstp  dword ptr [eax - 4]
        jne   scaleLoop
        fstp  st(0)
    }
#else
    {
        const double sigma = static_cast<double>(s_standardDeviation);
        const double norm = 1.0 / (std::sqrt(2.0 * static_cast<double>(kPi)) * sigma);
        double sum = 0.0;
        for (int k = 0; k < 16; ++k)
        {
            double w = std::pow(static_cast<double>(kE), -(static_cast<double>(k) * k) / (2.0 * sigma * sigma)) * norm;
            if (k == 0)
                w *= 0.5;
            c[k * 4] = static_cast<float>(w);
            sum += 2.0 * c[k * 4];
        }
        for (int k = 0; k < 16; ++k)
            c[k * 4] = c[k * 4 + 1] = c[k * 4 + 2] = c[k * 4 + 3] = static_cast<float>(1.0 / sum * c[k * 4] * static_cast<double>(s_weightMultiplier));
    }
#endif
    static_assert(sizeof(c) == 17 * 16, "17 constants of four floats");
    Graphics::setPixelShaderUserConstants(reinterpret_cast<const VectorRgba *>(c), 17);   // VectorRgba: four floats (opaque in this build)
}

void Bloom::preSceneRender()
{
    if (!s_active)
    {
        if (s_optionEnabled)
            enable();
    }
    else if (!s_optionEnabled)
        disable();
    if (s_active)
        Graphics::setRenderTarget(s_mainTexture, CF_none, 0);
    Graphics::setViewport(0, 0, Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight(), 0.0f, 1.0f);
}

namespace
{
    // the screen aligned quad of (a triangle fan, pixel centres at -0.5): transformed position z = 1, ooz = 1, texture coordinates (0,0) (1,0) (1,1) (0,1)
    void fillQuad(DynamicVertexBuffer &vertexBuffer, int width, int height)
    {
        vertexBuffer.lock(4);
        VertexBufferWriteIterator v = vertexBuffer.begin();
        const float right = static_cast<float>(width) - 0.5f;
        const float bottom = static_cast<float>(height) - 0.5f;
        v.setPosition(-0.5f, -0.5f, 1.0f);
        v.setOoz(1.0f);
        v.setTextureCoordinates(0, 0.0f, 0.0f);
        ++v;
        v.setPosition(right, -0.5f, 1.0f);
        v.setOoz(1.0f);
        v.setTextureCoordinates(0, 1.0f, 0.0f);
        ++v;
        v.setPosition(right, bottom, 1.0f);
        v.setOoz(1.0f);
        v.setTextureCoordinates(0, 1.0f, 1.0f);
        ++v;
        v.setPosition(-0.5f, bottom, 1.0f);
        v.setOoz(1.0f);
        v.setTextureCoordinates(0, 0.0f, 1.0f);
        vertexBuffer.unlock();
    }
}

void Bloom::postSceneRender()
{
    if (!s_active)
        return;
    VertexBufferFormat format;
    format.setFlags(kVertexFormat);

    const int smallWidth = s_smallTexture->getWidth();
    const int smallHeight = s_smallTexture->getHeight();

    // 1. shrink the scene 4x4 -> 1 (16 bilinear taps around the pixel)
    {
        DynamicVertexBuffer vertexBuffer(format);
        fillQuad(vertexBuffer, smallWidth, smallHeight);
        float taps[16][4];
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
            {
                float *tap = taps[y * 4 + x];
                tap[0] = (static_cast<float>(x) - 1.5f) / static_cast<float>(s_mainTexture->getWidth());
                tap[1] = (static_cast<float>(y) - 1.5f) / static_cast<float>(s_mainTexture->getHeight());
                tap[2] = 0.0f;
                tap[3] = 1.0f;
            }
        s_downsampleShader->setTexture(TAG_MAIN, *s_mainTexture);
        Graphics::setPixelShaderUserConstants(reinterpret_cast<const VectorRgba *>(taps), 16);
        Graphics::setRenderTarget(s_smallTexture, CF_none, 0);
        Graphics::setViewport(0, 0, smallWidth, smallHeight, 0.0f, 1.0f);
        Graphics::setVertexBuffer(vertexBuffer);
        Graphics::setStaticShader(*s_downsampleShader, 0);
        Graphics::drawTriangleFan();
    }

    // 2. blur the small texture horizontally into A, then A vertically into B
    {
        DynamicVertexBuffer vertexBuffer(format);
        fillQuad(vertexBuffer, smallWidth, smallHeight);
        Graphics::setVertexBuffer(vertexBuffer);

        s_blurShader->setTexture(TAG_MAIN, *s_smallTexture);
        Graphics::setRenderTarget(s_blurTargetA, CF_none, 0);
        Graphics::setViewport(0, 0, smallWidth, smallHeight, 0.0f, 1.0f);
        Graphics::clearViewport(true, 0, false, 0.0f, false, 0);
        Graphics::setStaticShader(*s_blurShader, 0);
        float step = 1.0f / static_cast<float>(smallWidth);
        setBlurConstants(step, 0.0f);
        Graphics::drawTriangleFan();
        setBlurConstants(step * -1.0f, 0.0f);
        Graphics::drawTriangleFan();

        s_blurShader->setTexture(TAG_MAIN, *s_blurTargetA);
        Graphics::setRenderTarget(s_blurTargetB, CF_none, 0);
        Graphics::setViewport(0, 0, smallWidth, smallHeight, 0.0f, 1.0f);
        Graphics::clearViewport(true, 0, false, 0.0f, false, 0);
        Graphics::setStaticShader(*s_blurShader, 0);
        step = 1.0f / static_cast<float>(smallHeight);
        setBlurConstants(0.0f, step);
        Graphics::drawTriangleFan();
        setBlurConstants(0.0f, step * -1.0f);
        Graphics::drawTriangleFan();
    }

    // 3. composite: scene + blurred glow onto the frame buffer
    {
        const int width = s_mainTexture->getWidth();
        const int height = s_mainTexture->getHeight();
        DynamicVertexBuffer vertexBuffer(format);
        fillQuad(vertexBuffer, width, height);
        s_bloomShader->setTexture(TAG_MAIN, *s_mainTexture);
        s_bloomShader->setTexture(TAG_SMAL, *s_blurTargetB);
        Graphics::setRenderTarget(nullptr, CF_none, 0);
        Graphics::setViewport(0, 0, width, height, 0.0f, 1.0f);
        Graphics::setVertexBuffer(vertexBuffer);
        Graphics::setStaticShader(*s_bloomShader, 0);
        Graphics::drawTriangleFan();
    }
}
