// GameCamera.h -- the camera of the game scene: a RenderWorldCamera with a screen jitter (shake), a screen flash and the screen colour / shader
// effects that are drawn over the scene.
//
#ifndef SWG_CLIENT_GAME_CAMERA_GAMECAMERA_H
#define SWG_CLIENT_GAME_CAMERA_GAMECAMERA_H

#include "RenderWorldCamera.h"
#include "Colors.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Shader;

#pragma pack(push, 4)
class GameCamera : public RenderWorldCamera
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static void setScreenColor(const VectorArgb &color);
    static void setScreenColorDisabled(bool disabled);
    static const VectorArgb &getScreenColor();
    static bool getScreenColorDisabled();
    static const Shader *getScreenShader();
    static void setDisableCameraJitter(bool disable);            // DebugFlags "ClientObject/GameCamera disableCameraJitter"
    static void setDisableScreenShader(bool disable);            // DebugFlags "ClientObject/GameCamera disableScreenShader"

    GameCamera();
    virtual ~GameCamera();

    void shake(const Vector &vector, float duration, float amplitude, float parameter);
    void flash(const VectorArgb &color, float duration);
    void setFlag208(bool flag);
    bool getFlag208() const { return m_flag208; }
    virtual float alter(float elapsedTime);

    // draws the screen colour, the flash colour and the screen shader as full viewport quads (called by the game scene after the world)
    void renderScreenEffects() const;
    // one viewport sized quad with `color` (the 2d vertex-colour shader / screen shader must already be set)
    void drawScreenQuad(const VectorArgb &color) const;

    bool isJitterActive() const { return m_jitterActive; }
    bool isFlashActive() const { return m_flashActive; }

protected:
    // slot 24 is RenderWorldCamera::drawScene

private:
    GameCamera(const GameCamera &);
    GameCamera &operator=(const GameCamera &);

    int      m_padding204;       // +0x204 alignment gap of the original (the class is 8 byte aligned in the binary, the members start at +0x208)
    bool     m_flag208;          // +0x208
    bool     m_jitterActive;     // +0x209
    Vector   m_jitterVector;     // +0x20c
    float    m_jitterDuration;   // +0x218
    float    m_jitterElapsed;    // +0x21c
    float    m_jitterAmplitude;  // +0x220
    float    m_jitterParameter;  // +0x224
    bool     m_flashActive;      // +0x228
    float    m_flashDuration;    // +0x22c
    float    m_flashElapsed;     // +0x230
    VectorArgb m_flashColor;     // +0x234
    int      m_padding244;       // +0x244 tail padding (sizeof 0x248)
};
#pragma pack(pop)

SWG_ORIGINAL_LAYOUT(sizeof(GameCamera) == 0x248, "GameCamera is 0x248 bytes");

#endif
