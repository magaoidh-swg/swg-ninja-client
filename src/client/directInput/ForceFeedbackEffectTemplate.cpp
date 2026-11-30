// ForceFeedbackEffectTemplate.cpp -- see ForceFeedbackEffectTemplate.h.
#include "ForceFeedbackEffectTemplate.h"

#include "Crc.h"
#include "Fatal.h"
#include "ForceFeedbackEffectTemplateList.h"

#include <algorithm>
#include <list>

namespace
{
    // templates whose reference count dropped to zero, waiting for their effects to stop playing
    std::list<const ForceFeedbackEffectTemplate *> &queuedDeletes()
    {
        static std::list<const ForceFeedbackEffectTemplate *> s_list;
        return s_list;
    }
}

// crc = Crc::calculate(name), then DirectInput::enumForceFeedbackEffectIntoTemplate(name, this)
ForceFeedbackEffectTemplate::ForceFeedbackEffectTemplate(const std::string &name, bool fireAndForget)
: m_referenceCount(0), m_crc(Crc::calculate(name.c_str())), m_effects(), m_fireAndForget(fireAndForget)
{
    DirectInput::enumForceFeedbackEffectIntoTemplate(name, this);
}

// stop a still playing effect (unless fire and forget), destroy every effect, clear
ForceFeedbackEffectTemplate::~ForceFeedbackEffectTemplate()
{
    if (!m_fireAndForget && isPlaying())
        stopEffect();
    for (std::vector<DirectInput::ForceFeedbackEffect *>::iterator i = m_effects.begin(); i != m_effects.end(); ++i)
        DirectInput::destroyForceFeedbackEffect(*i);
    m_referenceCount = 0;
    m_crc = 0;
    m_effects.clear();
}

int ForceFeedbackEffectTemplate::getReferenceCount() const { return m_referenceCount; }
uint32_t ForceFeedbackEffectTemplate::getCrc() const { return m_crc; }

// leaves the release queue (if queued), then ++referenceCount
void ForceFeedbackEffectTemplate::fetch() const
{
    std::list<const ForceFeedbackEffectTemplate *> &q = queuedDeletes();
    std::list<const ForceFeedbackEffectTemplate *>::iterator i = std::find(q.begin(), q.end(), this);
    if (i != q.end())
        q.erase(i);
    ++m_referenceCount;
}

// referenceCount; at zero (or below) the template is queued for deletion (once)
void ForceFeedbackEffectTemplate::release() const
{
    if (--m_referenceCount < 1)
    {
        std::list<const ForceFeedbackEffectTemplate *> &q = queuedDeletes();
        if (std::find(q.begin(), q.end(), this) == q.end())
            q.push_back(this);
    }
}

void ForceFeedbackEffectTemplate::update()
{
    deleteAllQueuedDeletes(false);
}

// after every step the scan restarts at the head of the queue (`mov eax,; mov esi,[eax]`), so a head template that is
// still playing is polled again and again until its effects stop (busy wait, as in the retail binary)
void ForceFeedbackEffectTemplate::deleteAllQueuedDeletes(bool deletePlayingEffects)
{
    std::list<const ForceFeedbackEffectTemplate *> &q = queuedDeletes();
    while (!q.empty())
    {
        std::list<const ForceFeedbackEffectTemplate *>::iterator i = q.begin();
        ForceFeedbackEffectTemplate *const t = const_cast<ForceFeedbackEffectTemplate *>(*i);
        if (!t)
            Fatal("Bad ForceFeedbackEffectTemplate in deleteAllQueuedDeletes");
        else if (deletePlayingEffects || !t->isPlaying())
        {
            ForceFeedbackEffectTemplateList::removeForceFeedbackEffectTemplate(t);
            delete t;                                                                 // vtable[0](1)
            q.erase(i);
        }
    }
}

// vector push_back
void ForceFeedbackEffectTemplate::addEffect(DirectInput::ForceFeedbackEffect *effect)
{
    m_effects.push_back(effect);
}

bool ForceFeedbackEffectTemplate::isPlaying() const
{
    for (std::vector<DirectInput::ForceFeedbackEffect *>::const_iterator i = m_effects.begin(); i != m_effects.end(); ++i)
        if ((*i)->isPlaying())
            return true;
    return false;
}

// false as soon as one effect fails to start; an empty template returns false
bool ForceFeedbackEffectTemplate::playEffect(int iterations) const
{
    if (m_effects.empty())
        return false;
    for (std::vector<DirectInput::ForceFeedbackEffect *>::const_iterator i = m_effects.begin(); i != m_effects.end(); ++i)
        if (!(*i)->play(iterations))
            return false;
    return true;
}

bool ForceFeedbackEffectTemplate::stopEffect() const
{
    if (m_effects.empty())
        return false;
    for (std::vector<DirectInput::ForceFeedbackEffect *>::const_iterator i = m_effects.begin(); i != m_effects.end(); ++i)
        if (!(*i)->stop())
            return false;
    return true;
}
