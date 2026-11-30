// CelestialObject.h -- a sun / moon / planet billboard object with an optional glow child.
//
#ifndef SWG_CLIENT_ENVIRONMENT_CELESTIALOBJECT_H
#define SWG_CLIENT_ENVIRONMENT_CELESTIALOBJECT_H

#include "Colors.h"
#include "Object.h"

#include <cstdint>

class Appearance;

class CelestialObject : public Object
{
public:
    typedef bool (*CollideFunction)(const void *startCell, const Vector &start_w, const Vector &end_w, uint16_t flags);
    typedef void (*NotificationFunction)(Object &object);

    static void install();
    static void remove();
    static void setCollideFunction(CollideFunction collideFunction, uint16_t flags);
    static void setNotificationFunction(NotificationFunction notificationFunction);
    static void setDisableCollide(bool disable);                    // the DebugFlag
    static bool getDisableCollide();

    CelestialObject(const char *shaderTemplateName, float size, const char *glowShaderTemplateName, float glowSize, bool space = false);
    virtual ~CelestialObject();

    virtual void setActive(bool active);

    void setAlpha(float alpha);
    void setColor(const VectorArgb &color);
    // cameraFarPlane is Camera+0xfc (Camera::getFarPlane)
    void update(float elapsedTime, const Object &camera, float cameraFarPlane);
    float getGlowAlpha() const { return m_glowAlpha; }
    float getAlpha() const { return m_alpha; }
    bool isSpace() const { return m_space; }
    Object *getGlowObject() const { return m_glowObject; }

private:
    CelestialObject(const CelestialObject &);
    CelestialObject &operator=(const CelestialObject &);

    bool m_space;                                                   // +0xa0
    Appearance *m_celestialAppearance;                              // +0xa4
    float m_alpha;                                                  // +0xa8
    Object *m_glowObject;                                           // +0xac
    Appearance *m_glowCelestialAppearance;                          // +0xb0
    float m_glowAlpha;                                              // +0xb4
};

#if defined(_M_IX86)
static_assert(sizeof(CelestialObject) == 0xb8, "CelestialObject is 0xb8 bytes (operator new)");
#endif

#endif
