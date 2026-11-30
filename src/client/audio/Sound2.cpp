// Sound2.cpp -- see Sound2.h.
#include "Sound2.h"

#include "Audio.h"
#include "SoundTemplateList.h"

namespace
{
    bool s_warnOnMissingHardpoints = true;             // the "warnOnMissingHardpoints" DebugFlag of the original, default 1
}

bool Sound2::getWarnOnMissingHardpoints() { return s_warnOnMissingHardpoints; }

// The original registers the flag as DebugFlag "ClientAudio" / "warnOnMissingHardpoints", sets it to 1 and adds the ExitChain entry "Sound2".
// The DebugFlags registry (sharedDebug) is not part of this package, so only the flag value is kept.
void Sound2::install()
{
    s_warnOnMissingHardpoints = true;
}

int Sound2::ms_unreferencedGlobalA = 0;
int Sound2::ms_unreferencedGlobalB = 0;

Sound2::Sound2(const SoundTemplate *soundTemplate, const SoundId &soundId)
    : m_template(SoundTemplateList::fetch(soundTemplate))         // reference
    , m_soundId(soundId)
    , m_autoDelete(true)
    , m_callBack(nullptr)
    , m_sampleId()
    , m_sampleIndex(-1)
    , m_loopCount(0)
    , m_positionSpecified(false)
    , m_wasParented(false)
    , m_object()
    , m_hardPointName()
    , m_samplePreviousTime(0.0f)
    , m_userVolume(1.0f)
    , m_userPitchDelta(0.0f)
    , m_obstructionPercent(0.0f)
    , m_occlusionPercent(0.0f)
    , m_position_w(Vector())
    , m_parentCell(nullptr)
{
}

Sound2::~Sound2()
{
    if (m_template != nullptr)
    {
        SoundTemplateList::release(m_template);
        m_template = nullptr;
    }
    m_callBack = nullptr;
    m_parentCell = nullptr;
}

const CrcString *Sound2::getSamplePath() const
{
    if (-1 < m_sampleIndex)
    {
        const SoundTemplate::StringList &list = m_template->getSampleList();
        if (m_sampleIndex < static_cast<int>(list.size()))
            return list[static_cast<size_t>(m_sampleIndex)];
    }
    return nullptr;
}

void Sound2::setPosition_w(const Vector &position_w)
{
    m_positionSpecified = true;
    m_position_w = position_w;
}

void Sound2::setObject(const AudioObject *object)
{
    m_positionSpecified = true;
    if (m_object.getPointer() != object)
        m_object = const_cast<AudioObject *>(object);             // Watcher re-registration
    m_wasParented = (object != nullptr);
    if (object == nullptr)
        m_hardPointName.clear();                                  // vtable slot 2
}

void Sound2::setHardPointName(const char *hardPointName)
{
    if (hardPointName != nullptr)
        m_hardPointName.set(hardPointName, true);                 // vtable slot 4: set(string, applyNormalize)
    else
        m_hardPointName.clear();
}

Vector Sound2::getPosition_w() const
{
    if (!m_positionSpecified)
    {
        m_position_w = Audio::getListenerPosition();
    }
    else if (m_object.getPointer() != nullptr)
    {
        const AudioObject *object = m_object.getPointer();
        if (!m_hardPointName.isEmpty() && object->hasHardpoints())
        {
            Transform hardpoint(Transform::IF_none);              // identity 3x4
            hardpoint.resetRotateTranslate_l2p();
            if (object->getHardpointTransform(m_hardPointName, hardpoint))
            {
                const float lx = hardpoint.matrix[0][3];
                const float ly = hardpoint.matrix[1][3];
                const float lz = hardpoint.matrix[2][3];
                const Transform &t = object->getTransform_o2w();
                // x = ((lz*m02 + ly*m01) + lx*m00) + m03 (and the same for y / z) -- the x87 sums z, y, x
                m_position_w.x = lz * t.matrix[0][2] + ly * t.matrix[0][1] + lx * t.matrix[0][0] + t.matrix[0][3];
                m_position_w.y = lz * t.matrix[1][2] + ly * t.matrix[1][1] + lx * t.matrix[1][0] + t.matrix[1][3];
                m_position_w.z = lz * t.matrix[2][2] + ly * t.matrix[2][1] + lx * t.matrix[2][0] + t.matrix[2][3];
                return m_position_w;
            }
        }
        const Transform &t = object->getTransform_o2w();
        m_position_w.x = t.matrix[0][3];
        m_position_w.y = t.matrix[1][3];
        m_position_w.z = t.matrix[2][3];
    }
    return m_position_w;
}

void Sound2::kill(float fadeOutTime)
{
    stop(fadeOutTime, false);
}

const AudioCell *Sound2::getParentCell() const
{
    if (m_object.getPointer() != nullptr)
        return m_object.getPointer()->getParentCell();
    return m_parentCell;
}

// both ends in cells, different cells, same owner (building) -> the walls obstruct
bool Sound2::isObstructed() const
{
    if (m_template->getAttenuationMethod() == Audio::AM_none)
        return false;
    const AudioCell *soundCell = getParentCell();
    if (soundCell == nullptr)
        return false;
    const AudioObject *listener = Audio::getListener();
    if (listener == nullptr)
        return false;
    const AudioCell *listenerCell = listener->getParentCell();
    if (listenerCell == nullptr)
        return false;
    if (soundCell != listenerCell)
        return soundCell->ownerBuilding == listenerCell->ownerBuilding;
    return false;
}

// both ends in cells, different cells, different owners -> occluded
bool Sound2::isOccluded() const
{
    if (m_template->getAttenuationMethod() == Audio::AM_none)
        return false;
    const AudioCell *soundCell = getParentCell();
    if (soundCell == nullptr)
        return false;
    const AudioObject *listener = Audio::getListener();
    if (listener == nullptr)
        return false;
    const AudioCell *listenerCell = listener->getParentCell();
    if (listenerCell == nullptr)
        return false;
    if (soundCell != listenerCell)
        return soundCell->ownerBuilding != listenerCell->ownerBuilding;
    return false;
}

float Sound2::getOcclusion() const { return Audio::getOcclusion() * m_occlusionPercent; }
float Sound2::getObstruction() const { return Audio::getObstruction() * m_obstructionPercent; }
