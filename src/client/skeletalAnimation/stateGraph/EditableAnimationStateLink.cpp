// EditableAnimationStateLink.cpp -- see EditableAnimationStateLink.h.
#include "EditableAnimationStateLink.h"
#include "AnimationStateNameIdManager.h"
#include "AnimationStatePath.h"
#include "EditableAnimationStateHierarchyTemplate.h"

#include <cstring>

#ifdef _MSC_VER
#define SG_STRICMP _stricmp
#else
#define SG_STRICMP strcasecmp
#endif

EditableAnimationStateLink::EditableAnimationStateLink(EditableAnimationStateHierarchyTemplate &hierarchyTemplate, Iff &iff, int versionNumber)
    : m_hierarchyTemplate(hierarchyTemplate), m_destinationPath(new AnimationStatePath()), m_transitionLogicalAnimationName(nullptr)
{
    try
    {
        if (versionNumber == 0 || versionNumber == 1)
            load_0000(iff);
        else if (versionNumber == 2)
            load_0002(iff);
        else
            StateGraph::dataFatal("EditableAnimationStateLink: unsupported version [%d].", versionNumber);
    }
    catch (...)
    {
        delete m_transitionLogicalAnimationName;
        delete m_destinationPath;
        throw;
    }
}

EditableAnimationStateLink::EditableAnimationStateLink(EditableAnimationStateHierarchyTemplate &hierarchyTemplate)
    : m_hierarchyTemplate(hierarchyTemplate), m_destinationPath(new AnimationStatePath()), m_transitionLogicalAnimationName(new CrcLowerString())
{
}

EditableAnimationStateLink::~EditableAnimationStateLink()
{
    delete m_transitionLogicalAnimationName;
    delete m_destinationPath;
}

const AnimationStatePath &EditableAnimationStateLink::getDestinationPath() const { return *m_destinationPath; }

bool EditableAnimationStateLink::hasTransitionLogicalAnimation() const
{
    if (!m_transitionLogicalAnimationName)
        return false;
    const char *const nameString = m_transitionLogicalAnimationName->getString();
    return nameString && *nameString;
}

const CrcLowerString &EditableAnimationStateLink::getTransitionLogicalAnimationName() const
{
    if (m_transitionLogicalAnimationName)
        return *m_transitionLogicalAnimationName;
    return CrcLowerString::getEmpty();
}

void EditableAnimationStateLink::addReferencedLogicalAnimationNames(CrcLowerStringSet &set) const
{
    if (m_transitionLogicalAnimationName && *m_transitionLogicalAnimationName->getString() != '\0')
        set.insert(*m_transitionLogicalAnimationName);
}

void EditableAnimationStateLink::setDestinationPath(const AnimationStatePath &path) { path.copyTo(*m_destinationPath); }

void EditableAnimationStateLink::setTransitionLogicalAnimationName(const CrcLowerString &name)
{
    if (m_transitionLogicalAnimationName)
        m_transitionLogicalAnimationName->set(name.getString(), name.getCrc());
    else
        m_transitionLogicalAnimationName = new CrcLowerString(static_cast<const CrcString &>(name));
}

// chunk LINK { int16 stateCount; stateCount x string stateName; int8 hasTransitionAnimation; string transitionLogicalAnimationName ("" without one) }
void EditableAnimationStateLink::write(IffWriter &iff) const
{
    iff.insertChunk(StateGraph::TAG_LINK);
    const int pathLength = m_destinationPath->getPathLength();
    iff.insertChunkData<int16_t>(static_cast<int16_t>(pathLength));
    for (int i = 0; i < pathLength; ++i)
        iff.insertChunkString(AnimationStateNameIdManager::getNameString(m_destinationPath->getState(i)).getString());
    const bool hasAnimation = hasTransitionLogicalAnimation();
    iff.insertChunkData<int8_t>(static_cast<int8_t>(hasAnimation ? 1 : 0));
    iff.insertChunkString(hasAnimation && m_transitionLogicalAnimationName ? m_transitionLogicalAnimationName->getString() : "");
    iff.exitChunk();
}

// chunk LINK { int16 stateCount; stateCount x string stateName; int8 playLogicalAnimation; int16 logicalAnimationIndex }
// A path that does not start with "root" gets the root prepended; a state count of zero means the root alone.
void EditableAnimationStateLink::load_0000(Iff &iff)
{
    SkelIff::enterChunk(iff, StateGraph::TAG_LINK);
    const int stateCount = iff.read_int16();
    m_destinationPath->clearPath();
    if (stateCount == 0)
    {
        m_destinationPath->appendState(AnimationStateNameIdManager::getRootId());
    }
    else
    {
        for (int i = 0; i < stateCount; ++i)
        {
            const std::string name = StateGraph::readBoundedString(iff);
            if (i == 0 && SG_STRICMP(name.c_str(), "root") != 0)
                m_destinationPath->appendState(AnimationStateNameIdManager::getRootId());
            m_destinationPath->appendState(AnimationStateNameIdManager::createId(CrcLowerString(name.c_str())));
        }
    }
    const bool playLogicalAnimation = iff.read_int8() != 0;
    const int logicalAnimationIndex = iff.read_int16();

    delete m_transitionLogicalAnimationName;
    m_transitionLogicalAnimationName = nullptr;
    if (playLogicalAnimation)
    {
        if (logicalAnimationIndex < 0 || logicalAnimationIndex >= m_hierarchyTemplate.getLogicalAnimationCount())
            StateGraph::dataFatal("EditableAnimationStateLink: logical animation index %d out of range [0, %d)", logicalAnimationIndex,
                                  m_hierarchyTemplate.getLogicalAnimationCount());
        m_transitionLogicalAnimationName = new CrcLowerString(static_cast<const CrcString &>(m_hierarchyTemplate.getLogicalAnimationName(logicalAnimationIndex)));
    }
    SkelIff::exitChunk(iff);
}

// chunk LINK { int16 stateCount; stateCount x string; int8 playLogicalAnimation; string logicalAnimationName }
void EditableAnimationStateLink::load_0002(Iff &iff)
{
    SkelIff::enterChunk(iff, StateGraph::TAG_LINK);
    const int stateCount = iff.read_int16();
    m_destinationPath->clearPath();
    if (stateCount == 0)
    {
        m_destinationPath->appendState(AnimationStateNameIdManager::getRootId());
    }
    else
    {
        for (int i = 0; i < stateCount; ++i)
        {
            const std::string name = StateGraph::readBoundedString(iff);
            m_destinationPath->appendState(AnimationStateNameIdManager::createId(CrcLowerString(name.c_str())));
        }
    }
    const bool playLogicalAnimation = iff.read_int8() != 0;
    const std::string logicalAnimationName = StateGraph::readBoundedString(iff);
    if (playLogicalAnimation)
        m_transitionLogicalAnimationName = new CrcLowerString(logicalAnimationName.c_str());
    SkelIff::exitChunk(iff);
}
