// Projectile.cpp -- see Projectile.h.
#include "Projectile.h"

#include "AlterResult.h"
#include "AppearanceTemplate.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectTemplate.h"
#include "ClientWorld.h"
#include "ProjectileDynamics.h"
#include "RenderWorld.h"
#include "SimpleDynamics.h"
#include "Transform.h"

Projectile::Projectile(const AppearanceTemplate *appearanceTemplate, const ClientEffectTemplate *fireClientEffectTemplate, const ClientEffectTemplate *missHitNothingClientEffectTemplate)
    : Object(), m_lastCellObject(), m_lastCellProperty(nullptr), m_lastPosition_w(), m_target(), m_speed(0.0f), m_firstAlter(true), m_expirationTime(0.0f), m_elapsedTime(0.0f),
      m_createdFireClientEffect(false), m_fireClientEffectTemplate(fireClientEffectTemplate), m_missHitNothingClientEffectTemplate(missHitNothingClientEffectTemplate), m_unusedDc(0)
{
    setAppearance(appearanceTemplate->createAppearance());                       // vtable +4 of the template (a null template is not tested by the original)
    if (m_fireClientEffectTemplate)
        m_fireClientEffectTemplate->fetch();
    if (m_missHitNothingClientEffectTemplate)
        m_missHitNothingClientEffectTemplate->fetch();
    setDynamics(new ProjectileDynamics(this));                                    // Object::setDynamics
    RenderWorld::addObjectNotifications(*this);
    CellProperty::addPortalCrossingNotification(*this);
    addNotification(ClientWorld::getIntangibleNotification());
}

Projectile::~Projectile()
{
    if (m_fireClientEffectTemplate)
    {
        m_fireClientEffectTemplate->release();
        m_fireClientEffectTemplate = nullptr;
    }
    if (m_missHitNothingClientEffectTemplate)
    {
        m_missHitNothingClientEffectTemplate->release();
        m_missHitNothingClientEffectTemplate = nullptr;
    }
}

// the projectile starts in `startCell` at `startPosition_w` (in the cell's space for an interior cell) looking at `endPosition_w`
void Projectile::setFacing(const CellProperty *startCell, const Vector &startPosition_w, const Vector &endPosition_w)
{
    if (getParentCell() != startCell)
        setParentCell(const_cast<CellProperty *>(startCell));                    // vtable +0x34

    Vector start_p = startPosition_w;
    if (startCell != CellProperty::getWorldCellProperty())
        start_p = startCell->getOwner().getTransform_o2w().rotateTranslate_p2l(startPosition_w);   // the cell owner's space
    CellProperty::setPortalTransitionsEnabled(false);
    setPosition_p(start_p);                                                       // writes +0x5c / +0x6c / +0x7c, vtable +0x50
    CellProperty::setPortalTransitionsEnabled(true);
    lookAt_o(rotateTranslate_w2o(endPosition_w));                                 // looks at the end position in the projectile's object space
}

void Projectile::setExpirationTime(float expirationTime) { m_expirationTime = expirationTime; }

void Projectile::setSpeed(float speed)
{
    m_speed = speed;
    const Transform &o2w = getTransform_o2w();
    const Vector velocity(o2w.getLocalFrameK_p().x * speed, o2w.getLocalFrameK_p().y * speed, o2w.getLocalFrameK_p().z * speed);
    static_cast<SimpleDynamics *>(getDynamics())->setCurrentVelocity_w(velocity);
}

void Projectile::setTarget(const Object *target)
{
    m_target = const_cast<Object *>(target);
}

float Projectile::alter(float elapsedTime)
{
    if (!m_createdFireClientEffect)
    {
        m_createdFireClientEffect = true;
        if (m_fireClientEffectTemplate)
        {
            ClientEffect *const effect = m_fireClientEffectTemplate->createClientEffect(getParentCell(), getPosition_p(), Vector::unitY);
            effect->execute();
            delete effect;
        }
    }

    if (!m_firstAlter)
    {
        m_elapsedTime = elapsedTime + m_elapsedTime;
        if (m_expirationTime <= m_elapsedTime)
        {
            m_elapsedTime = 0.0f;
            if (m_missHitNothingClientEffectTemplate)
            {
                ClientEffect *const effect = m_missHitNothingClientEffectTemplate->createClientEffect(getParentCell(), getPosition_p(), Vector::unitY);
                effect->execute();
                delete effect;
            }
            return AlterResult::cms_kill;
        }
    }
    else
        m_firstAlter = false;

    m_lastCellProperty = getParentCell();
    m_lastCellObject = const_cast<Object *>(&m_lastCellProperty->getOwner());                           // the cell's owner object (CellProperty +4)
    m_lastPosition_w = getTransform_o2w().getPosition_p();
    return Object::alter(elapsedTime);
}
