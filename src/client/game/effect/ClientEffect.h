// ClientEffect.h -- a running instance of a ClientEffectTemplate: ClientEffect (abstract), PositionClientEffect (a point in a cell) and
// ObjectClientEffect (an object, optionally on a hardpoint or with a transform).
//
#ifndef SWG_CLIENT_GAME_EFFECT_CLIENTEFFECT_H
#define SWG_CLIENT_GAME_EFFECT_CLIENTEFFECT_H

#include "CrcStrings.h"
#include "Transform.h"
#include "Vector.h"

class CellProperty;
class ClientEffectTemplate;
class ForceFeedbackEffectTemplate;
class Object;

class ClientEffect
{
public:
    virtual ~ClientEffect();
    virtual void execute() = 0;                               // PositionClientEffect / ObjectClientEffect

    void setUniformScale(float scale);
    void setUseRenderEnableFlags(bool use);

    float getScaleOverride() const { return m_scaleOverride; }
    bool  getUseRenderEnableFlags() const { return m_useRenderEnableFlags; }

protected:
    explicit ClientEffect(const ClientEffectTemplate *clientEffectTemplate);

    // shakes the game camera when `objectPosition_w` is within `falloff` meters of it (and the screen shake preference is on)
    void shakeCamera(const Vector &objectPosition_w, float falloff, float time, float magnitude, float frequency);
    // plays the force feedback effect when the effect is within `range` of the player
    void playForceFeedbackEffect(const Vector &effectPosition, const Vector &playerPosition, const ForceFeedbackEffectTemplate *forceFeedbackTemplate, int iterations, float range) const;

    const ClientEffectTemplate *const m_clientEffectTemplate;   // +4
    float m_scaleOverride;                                       // +8
    bool  m_useRenderEnableFlags;                                // +0xc

private:
    ClientEffect(const ClientEffect &);
    ClientEffect &operator=(const ClientEffect &);
};

class PositionClientEffect : public ClientEffect
{
    friend class ClientEffectTemplate;

public:
    virtual ~PositionClientEffect();
    virtual void execute();

    const CellProperty *getCell() const { return m_cell; }
    const Vector &getPosition() const { return m_position; }
    const Vector &getUp() const { return m_up; }

    PositionClientEffect(const ClientEffectTemplate *clientEffectTemplate, const CellProperty *cell, const Vector &position, const Vector &up);

private:
    const CellProperty *const m_cell;     // +0x10
    const Vector              m_position; // +0x14
    const Vector              m_up;       // +0x20
};

class ObjectClientEffect : public ClientEffect
{
    friend class ClientEffectTemplate;

public:
    virtual ~ObjectClientEffect();
    virtual void execute();

    Object *getObject() const { return m_object; }
    const CrcLowerString &getHardpoint() const { return m_hardPoint; }
    const Transform &getTransform() const { return m_transform; }

    ObjectClientEffect(const ClientEffectTemplate *clientEffectTemplate, Object *object, const CrcLowerString &hardpoint);
    ObjectClientEffect(const ClientEffectTemplate *clientEffectTemplate, Object *object, const Transform &transform);

private:
    Object *const         m_object;       // +0x10
    const CrcLowerString &m_hardPoint;    // +0x14
    Transform             m_transform;    // +0x18
};

#endif
