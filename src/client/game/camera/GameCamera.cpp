// GameCamera.cpp -- see GameCamera.h.
//
// Numerical fidelity: the original is x87 code (precision control 24 bit in the retail process, 53 bit in the differential test's second run).
// Each statement is evaluated in double through X87::Rounder (a rounding to the control word precision after every operation, exactly what the
// FPU does) and rounded to float only where the original stored to memory (fst / fstp).  The compares in alter() use the value still in the
// register (fcomp), as the machine code does.
#include "GameCamera.h"
#include "CameraExternals.h"

#include "AlterResult.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/VertexBufferFormat.h"
#include "ExitChain.h"
#include "Random.h"
#include "Shader.h"
#include "ShaderHost.h"
#include "ShaderTemplateList.h"
#include "StaticShader.h"
#include "X87Precision.h"

#include <cmath>
#include <cstddef>

namespace
{
    bool       s_installed = false;
    const Shader *s_screenShader = nullptr;
    bool       s_screenColorDisabled = false;
    VectorArgb s_screenColor(0.0f, 0.0f, 0.0f, 0.0f);   // fc (zero-initialised BSS)
    bool       s_disableCameraJitter = false;
    bool       s_disableScreenShader = false;

    const double kTwoToMinus31 = 4.656612873077392578125e-10;   // the float constant (0x30000000) = 2^-31
    inline double D(float v) { return static_cast<double>(v); }
    inline double D(int v) { return static_cast<double>(v); }   // fild is exact
    inline float F(double v) { return static_cast<float>(v); }

    // fcomp + fnstsw + test ah,1 + jne: "ST0 < operand or unordered"
    inline bool fcompLess(double a, double b) { return a < b || std::isnan(a) || std::isnan(b); }
}

// GameCamera::install.  The screen shader named by the options is fetched when the file exists
// (TreeFile::exists, ShaderTemplateList::fetchShader); the original also registers the two debug flags with the DebugFlags registry
// (not done here); "GameCameraNamespace::remove" is put on the exit chain.
void GameCamera::install()
{
    s_installed = true;
    const char *name = CameraExternals::hooks().getScreenShaderName ? CameraExternals::hooks().getScreenShaderName() : nullptr;
    if (name)
    {
        if (ShaderHost::services().fileExists && ShaderHost::services().fileExists(name))
            s_screenShader = ShaderTemplateList::fetchShader(name);
    }
    ExitChain::add(&GameCamera::remove, "GameCameraNamespace::remove", 0, false);
}

// installed := true (the original really writes 1: a quirk of the binary), DebugFlags::unregisterFlag, release
// of the screen shader and the pointer := 0.
void GameCamera::remove()
{
    s_installed = true;
    if (s_screenShader)
    {
        s_screenShader->release();
        s_screenShader = nullptr;
    }
}

bool GameCamera::isInstalled() { return s_installed; }

// the screen colour: alpha = a * 0.75, then r, g, b as they are
void GameCamera::setScreenColor(const VectorArgb &color)
{
    X87::Rounder r;
    s_screenColor.r = color.r;
    s_screenColor.g = color.g;
    s_screenColor.a = F(r(D(color.a) * 0.75));
    s_screenColor.b = color.b;
}

void GameCamera::setScreenColorDisabled(bool disabled) { s_screenColorDisabled = disabled; }
const VectorArgb &GameCamera::getScreenColor() { return s_screenColor; }
bool GameCamera::getScreenColorDisabled() { return s_screenColorDisabled; }
const Shader *GameCamera::getScreenShader() { return s_screenShader; }
void GameCamera::setDisableCameraJitter(bool disable) { s_disableCameraJitter = disable; }
void GameCamera::setDisableScreenShader(bool disable) { s_disableScreenShader = disable; }

GameCamera::GameCamera()
: RenderWorldCamera(),
  m_padding204(0),
  m_flag208(false),
  m_jitterActive(false),
  m_jitterVector(0.0f, 0.0f, 0.0f),
  m_jitterDuration(0.0f),
  m_jitterElapsed(0.0f),
  m_jitterAmplitude(0.0f),
  m_jitterParameter(0.0f),
  m_flashActive(false),
  m_flashDuration(0.0f),
  m_flashElapsed(0.0f),
  m_flashColor(1.0f, 0.0f, 0.0f, 0.0f),
  m_padding244(0)
{
}

GameCamera::~GameCamera() {}

// the jitter only starts when it is not disabled with the debug flag
void GameCamera::shake(const Vector &vector, float duration, float amplitude, float parameter)
{
    m_jitterActive = !s_disableCameraJitter;
    m_jitterVector = vector;
    m_jitterParameter = parameter;
    m_jitterAmplitude = amplitude;
    m_jitterDuration = duration;
}

void GameCamera::flash(const VectorArgb &color, float duration)
{
    m_flashActive = true;
    m_flashColor = color;
    m_flashDuration = duration;
}

void GameCamera::setFlag208(bool flag) { m_flag208 = flag; }

// Jitter: the elapsed time advances; while active the camera is yawed and pitched by random angles in
// [-0.5 * k, 0.5 * k] with k = amplitude * (duration - elapsed) / duration (0 when duration == 0), both from Random::random, and the
// elapsed time advances a second time.  Flash: the elapsed time advances and the alpha of the flash colour becomes 0.5 * (duration - elapsed) / duration.
// Then Object::alter(elapsedTime); the function returns 0.0 (the constant), not the base result.
float GameCamera::alter(float elapsedTime)
{
    X87::Rounder r;

    if (m_jitterActive)
    {
        double t = r(D(elapsedTime) + D(m_jitterElapsed));
        m_jitterElapsed = F(t);                                    // stored as a float; the compare below uses the unrounded sum
        if (!fcompLess(t, D(m_jitterDuration)))
        {
            m_jitterElapsed = 0.0f;
            m_jitterActive = false;
        }
        if (m_jitterActive)
        {
            double fraction = (m_jitterDuration == 0.0f) ? 0.0 : r(r(D(m_jitterDuration) - D(m_jitterElapsed)) / D(m_jitterDuration));
            const double scaled = r(fraction * D(m_jitterAmplitude));
            const float low = F(r(-0.5 * scaled));                 // stored as a float
            const float high = F(r(scaled * 0.5));                 // stored as a float

            // yaw
            {
                const int random = Random::random();
                const double value = r(r(r(D(random) * r(D(high) - D(low))) * kTwoToMinus31) + D(low));
                const float amount = F(value);                     // stored as a float; the test below uses the unrounded value
                if (value != 0.0 || std::isnan(value))
                    yaw_o(amount);                                 // rotation counter + virtual rotationChanged(false)
            }
            // pitch (the low value is the float stored above)
            {
                const int random = Random::random();
                const double value = r(r(r(D(random) * r(D(high) - D(low))) * kTwoToMinus31) + D(low));
                const float amount = F(value);
                if (value != 0.0 || std::isnan(value))
                    pitch_o(amount);
            }

            t = r(D(elapsedTime) + D(m_jitterElapsed));
            m_jitterElapsed = F(t);
            if (!fcompLess(t, D(m_jitterDuration)))
            {
                m_jitterElapsed = 0.0f;
                m_jitterActive = false;
            }
        }
    }

    if (m_flashActive)
    {
        const double t = r(D(elapsedTime) + D(m_flashElapsed));
        m_flashElapsed = F(t);
        if (!fcompLess(t, D(m_flashDuration)))
        {
            m_flashElapsed = 0.0f;
            m_flashActive = false;
        }
        if (m_flashActive)
        {
            const double fraction = (m_flashDuration == 0.0f) ? 0.0 : r(r(D(m_flashDuration) - D(m_flashElapsed)) / D(m_flashDuration));
            m_flashColor.a = F(r(fraction * 0.5));
        }
    }

    Object::alter(elapsedTime);
    return 0.0f;
}

// Screen colour, flash and screen shader are each drawn as one full viewport triangle fan with the 2d vertex-colour shader
// (ShaderTemplateList, prepareToView = slot 5, Graphics::setStaticShader, Graphics::drawTriangleFan); the screen
// shader replaces the shader and uses solidWhite.
void GameCamera::renderScreenEffects() const
{
    if (!s_screenColorDisabled && 0.0f < s_screenColor.a)
    {
        Graphics::setStaticShader(ShaderTemplateList::get2dVertexColorAStaticShader().prepareToView(), 0);
        drawScreenQuad(s_screenColor);
        Graphics::drawTriangleFan();
    }
    if (m_flashActive)
    {
        Graphics::setStaticShader(ShaderTemplateList::get2dVertexColorAStaticShader().prepareToView(), 0);
        drawScreenQuad(m_flashColor);
        Graphics::drawTriangleFan();
    }
    if (!s_disableScreenShader && s_screenShader)
    {
        Graphics::setStaticShader(s_screenShader->prepareToView(), 0);
        drawScreenQuad(VectorArgb::solidWhite);
        Graphics::drawTriangleFan();
    }
}

// A dynamic vertex buffer of format 0xb (position | transformed | color0) with the four corners of the camera viewport
// (Camera::getViewport(float): x0, y0, x0 + width - 1, y0 + height - 1) in the order (x0,y0) (x1,y0) (x1,y1) (x0,y1), z = oow = 1.0 and
// the colour packed with PackedArgb(VectorArgb).
void GameCamera::drawScreenQuad(const VectorArgb &color) const
{
    VertexBufferFormat format;
    format.setFlags(0xb);
    DynamicVertexBuffer vertexBuffer(format);
    vertexBuffer.lock(4);
    {
        float x0, y0, x1, y1;
        getViewport(x0, y0, x1, y1);
        const PackedArgb packed(color);
        VertexBufferWriteIterator v = vertexBuffer.begin();
        v.setPosition(x0, y0, 1.0f);
        v.setOoz(1.0f);
        v.setColor0(packed);
        ++v;
        v.setPosition(x1, y0, 1.0f);
        v.setOoz(1.0f);
        v.setColor0(packed);
        ++v;
        v.setPosition(x1, y1, 1.0f);
        v.setOoz(1.0f);
        v.setColor0(packed);
        ++v;
        v.setPosition(x0, y1, 1.0f);
        v.setOoz(1.0f);
        v.setColor0(packed);
    }
    vertexBuffer.unlock();
    Graphics::setVertexBuffer(vertexBuffer);
}
