// WingDynamics.cpp -- see WingDynamics.h.  alter read from the assembly.
#include "WingDynamics.h"
#include "AlterResult.h"
#include "Audio.h"
#include "Object.h"
#include "SoundTemplate.h"
#include "SoundTemplateList.h"
#include "UtilityDiag.h"
#include "X87Math.h"

using X87Math::d;
using X87Math::f;

namespace
{
    bool defaultIsWingsOpened(const Object *)
    {
        UtilityDiag::unimplemented("WingDynamics: TangibleObject::hasCondition(C_wingsOpened) (clientGame TangibleObject) is not installed");
        return false;
    }

    void defaultPlaySound(const SoundTemplate *soundTemplate, const Vector &position_w, Object *)
    {
        // Audio::playSound(name, position, parentCell): Object::getParentCell never returns null.  This default cannot map a CellProperty to
        // its AudioCell (AudioBindings installs the hook that does), so it places the sound in the world cell (exact for the usual case, a ship outside
        // any building)
        UtilityDiag::unimplemented("WingDynamics: owner->getParentCell() for Audio::playSound is not installed (sound played in the world cell)");
        Audio::playSound(soundTemplate->getName(), position_w, &AudioCell::world());
    }
}

WingDynamics::Externals &WingDynamics::externals()
{
    static Externals s_externals = { &defaultIsWingsOpened, &defaultPlaySound };
    return s_externals;
}

WingDynamics::WingDynamics(Object *owner, float rotation, float rotationTime, const SoundTemplate *soundTemplate)
: Dynamics(owner), m_currentState(false), m_desiredState(false), m_initialTransform_p(owner->getTransform_o2p()), m_rotation(rotation),
  m_timerDuration(rotationTime), m_timerElapsed(0.0f), m_transitioning(false),
  m_soundTemplate(soundTemplate ? SoundTemplateList::fetch(soundTemplate) : nullptr)
{
}

WingDynamics::~WingDynamics()
{
    if (m_soundTemplate)
        SoundTemplateList::release(m_soundTemplate);
}

float WingDynamics::alter(float elapsedTime)
{
    const float result = Dynamics::alter(elapsedTime);
    Object *const owner = m_owner;
    if (!owner)
        return result;

    if (m_transitioning)
    {
        // the compare uses the unrounded sum, the stored elapsed time is the float rounding of it
        const double sum = d(elapsedTime) + d(m_timerElapsed);
        m_timerElapsed = f(sum);
        if (sum >= d(m_timerDuration))
        {
            m_timerElapsed = 0.0f;
            m_transitioning = false;
            m_currentState = m_desiredState;
        }
        const float currentRotation = m_currentState ? m_rotation : 0.0f;
        const float desiredRotation = m_desiredState ? m_rotation : 0.0f;
        const double ratio = (m_timerDuration != 0.0f) ? d(m_timerElapsed) / d(m_timerDuration) : 0.0;
        const float rotation = f((d(desiredRotation) - d(currentRotation)) * ratio + d(currentRotation));
        owner->setTransform_o2p(m_initialTransform_p);
        owner->roll_o(rotation);
    }
    else
    {
        const Object *const attachedTo = owner->getAttachedTo();
        if (!attachedTo)
            return result;
        m_desiredState = externals().isWingsOpened(attachedTo);
        if (m_currentState != m_desiredState)
        {
            m_transitioning = true;
            m_timerElapsed = 0.0f;
            if (m_soundTemplate)
                externals().playSound(m_soundTemplate, owner->getTransform_o2w().getPosition_p(), owner);
        }
    }
    return result;
}
