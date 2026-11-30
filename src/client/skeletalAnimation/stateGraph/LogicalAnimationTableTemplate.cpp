// LogicalAnimationTableTemplate.cpp -- see LogicalAnimationTableTemplate.h.  Warning / log texts are the original's own strings.
// A Fatal of the original throws SkeletalAnimationError here (StateGraph::dataFatal).
#include "LogicalAnimationTableTemplate.h"

#include "AnimationStateHierarchyTemplateList.h"
#include "ExitChain.h"
#include "Log.h"
#include "LogicalAnimationTableTemplateList.h"
#include "SkeletalAnimationTemplate.h"
#include "StlportSort.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace
{
    bool s_typeReady = false;

    // cms_defaultEntryName (PersistentCrcString): the name of the entry that a table always has
    const char *const kDefaultEntry = "default";

    LogicalAnimationTableTemplate::CreateAnimationControllerFunction s_controllerFactory = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// AnimationEntry (0x14 bytes in the original: CrcLowerString name, then the animation template it holds a reference on)

class LogicalAnimationTableTemplate::AnimationEntry
{
public:
    // the template (if any) gains a reference
    AnimationEntry(const char *logicalName, const SkeletalAnimationTemplate *animation)
        : m_name(logicalName),
          m_animation(animation)
    {
        if (m_animation != nullptr)
            m_animation->fetch();
    }

    ~AnimationEntry()
    {
        if (m_animation != nullptr)
            m_animation->release();
    }

    const CrcLowerString &getName() const { return m_name; }

    const SkeletalAnimationTemplate *getConstSkeletalAnimationTemplate() const { return m_animation; }

    // a different template replaces the held one (old released, new fetched)
    void setSkeletalAnimationTemplate(const SkeletalAnimationTemplate *animation)
    {
        if (animation == m_animation)
            return;
        if (m_animation != nullptr)
            m_animation->release();
        if (animation != nullptr)
            animation->fetch();
        m_animation = animation;
    }

    // the template's vtable slot 1 (supportsWriting; KFAT and CKAT keep the default "no")
    bool isWritable() const
    {
        return (m_animation != nullptr) && m_animation->supportsWriting();
    }

    // FORM ANIM { INFO { logical name }, the template's own form }, only for a writable entry
    void write(IffWriter &stream) const
    {
        if (!isWritable())
            return;
        stream.insertForm(StateGraph::TAG_ANIM);
        stream.insertChunk(StateGraph::TAG_INFO);
        stream.insertChunkString(m_name.getString());
        stream.exitChunk();
        m_animation->write(stream);
        stream.exitForm();
    }

    // the template's vtable slot 5
    void garbageCollect()
    {
        if (m_animation != nullptr)
            m_animation->garbageCollect();
    }

private:
    AnimationEntry(const AnimationEntry &) = delete;
    AnimationEntry &operator=(const AnimationEntry &) = delete;

    const CrcLowerString             m_name;
    const SkeletalAnimationTemplate *m_animation;
};

namespace
{
    using Entry = LogicalAnimationTableTemplate::AnimationEntry;

    // entries ordered by CrcString operator< of their names
    bool entryOrder(const Entry *left, const Entry *right)
    {
        return left->getName() < right->getName();
    }

    template <typename Iterator>
    Iterator firstEntryNamed(Iterator first, Iterator last, const CrcString &name)
    {
        const auto entryBelow = [](const Entry *entry, const CrcString *key) { return entry->getName() < *key; };
        const auto keyBelow   = [](const CrcString *key, const Entry *entry) { return *key < entry->getName(); };
        return StateGraph::equalRangeFirst(first, last, &name, entryBelow, keyBelow);
    }

    void sortEntries(std::vector<Entry *> &entries)
    {
        StlportSort::sort(entries.data(), entries.data() + entries.size(), entryOrder);
    }

    // the hierarchy reference, then every entry
    void dropContents(const AnimationStateHierarchyTemplate *&hierarchy, std::vector<Entry *> &entries)
    {
        if (const AnimationStateHierarchyTemplate *const held = std::exchange(hierarchy, nullptr))
            held->release();
        for (Entry *entry : entries)
            delete entry;
        entries.clear();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// type registration and reference counting

// Sets the flag and adds the ExitChain entry that clears it (the two memory pools of the original are not used).
void LogicalAnimationTableTemplate::install()
{
    s_typeReady = true;
    ExitChain::add([] { s_typeReady = false; }, "LogicalAnimationTableTemplate");
}

bool LogicalAnimationTableTemplate::isInstalled()
{
    return s_typeReady;
}

// the allocation of LogicalAnimationTableTemplateList::fetch around the private constructor
LogicalAnimationTableTemplate *LogicalAnimationTableTemplate::create(const CrcString &fileName, Iff &stream)
{
    return new LogicalAnimationTableTemplate(fileName, stream);
}

// the last reference takes the table out of the list and destroys it
void LogicalAnimationTableTemplate::release() const
{
    m_referenceCount -= 1;
    if (m_referenceCount >= 1)
        return;
    LogicalAnimationTableTemplateList::stopTracking(*this);
    delete this;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// lookups

// binary search (the original's equal_range) of the name ordered entries; the first match's template, with one more reference
SkeletalAnimationTemplate const *LogicalAnimationTableTemplate::fetchConstAnimationTemplate(CrcString const &animationName) const
{
    const auto hit = firstEntryNamed(m_animationEntries.begin(), m_animationEntries.end(), animationName);
    if (hit == m_animationEntries.end())
        return nullptr;

    SkeletalAnimationTemplate const *const animation = (*hit)->getConstSkeletalAnimationTemplate();
    if (animation != nullptr)
        animation->fetch();
    return animation;
}

// the hierarchy with one more reference (the fetch that does before it builds a controller)
const AnimationStateHierarchyTemplate *LogicalAnimationTableTemplate::fetchConstHierarchyTemplate() const
{
    if (m_hierarchyTemplate != nullptr)
        m_hierarchyTemplate->fetch();
    return m_hierarchyTemplate;
}

LogicalAnimationTableTemplate::CreateAnimationControllerFunction LogicalAnimationTableTemplate::setCreateAnimationControllerFunction(CreateAnimationControllerFunction factory)
{
    const CreateAnimationControllerFunction previous = s_controllerFactory;
    s_controllerFactory = factory;
    return previous;
}

// the original constructs a StateHierarchyAnimationController here; that class lives in the controller library, which registers the factory
TransformAnimationController *LogicalAnimationTableTemplate::createAnimationController(AnimationEnvironment &environment, const TransformNameMap &nameMap, Appearance *, int channel,
                                                                                       AnimationStatePath const &startPath) const
{
    if (s_controllerFactory == nullptr)
        StateGraph::unimplemented("LogicalAnimationTableTemplate::createAnimationController: no StateHierarchyAnimationController factory registered (animation controller package)");
    return s_controllerFactory(*this, environment, nameMap, channel, startPath);
}

int LogicalAnimationTableTemplate::getAnimationCount() const
{
    return static_cast<int>(m_animationEntries.size());
}

// retail indexes without a check
const CrcLowerString &LogicalAnimationTableTemplate::getLogicalAnimationName(int slot) const
{
    if (slot < 0 || slot >= getAnimationCount())
        StateGraph::dataFatal("LogicalAnimationTableTemplate: entry %d requested, the table has %d.", slot, getAnimationCount());
    return m_animationEntries[static_cast<std::size_t>(slot)]->getName();
}

// the entry's template without a new reference; retail indexes without a check
SkeletalAnimationTemplate *LogicalAnimationTableTemplate::fetchAnimationTemplateByIndex(int slot)
{
    if (slot < 0 || slot >= getAnimationCount())
        StateGraph::dataFatal("LogicalAnimationTableTemplate: entry %d requested, the table has %d.", slot, getAnimationCount());
    return const_cast<SkeletalAnimationTemplate *>(m_animationEntries[static_cast<std::size_t>(slot)]->getConstSkeletalAnimationTemplate());
}

// lower bound, then "not greater" (std::binary_search)
bool LogicalAnimationTableTemplate::hasLogicalAnimationName(const CrcLowerString &animationName) const
{
    const auto below = std::lower_bound(m_animationEntries.begin(), m_animationEntries.end(), &animationName,
                                        [](const Entry *entry, const CrcLowerString *key) { return entry->getName() < *key; });
    if (below == m_animationEntries.end())
        return false;
    return !(animationName < (*below)->getName());
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// construction / destruction

// a table for a hierarchy: no name, the hierarchy fetched, one "default" entry without a template
LogicalAnimationTableTemplate::LogicalAnimationTableTemplate(const AnimationStateHierarchyTemplate &hierarchy)
    : m_hierarchyTemplate(&hierarchy),
      m_animationEntries(),
      m_defaultAnimationEntryIndex(-1),
      m_referenceCount(0),
      m_name(CrcLowerString::getEmpty())
{
    m_hierarchyTemplate->fetch();
    m_defaultAnimationEntryIndex = getAnimationCount();
    m_animationEntries.push_back(new AnimationEntry(kDefaultEntry, nullptr));
}

// FORM LATT holding version 0000.  The release code only formats any other version tag and leaves the table empty; the
// reconstruction reports it as a data error.
LogicalAnimationTableTemplate::LogicalAnimationTableTemplate(const CrcString &fileName, Iff &stream)
    : m_hierarchyTemplate(nullptr),
      m_animationEntries(),
      m_defaultAnimationEntryIndex(-1),
      m_referenceCount(0),
      m_name(fileName)
{
    try
    {
        SkelIff::enterForm(stream, StateGraph::TAG_LATT);
        const Tag version = stream.getCurrentName();
        if (version != StateGraph::TAG_0000)
            StateGraph::dataFatal("unsupported LogicalAnimationTableTemplate version [%s].", tagToString(version).c_str());
        load_0000(stream);
        SkelIff::exitForm(stream);
    }
    catch (...)
    {
        dropContents(m_hierarchyTemplate, m_animationEntries);
        throw;
    }
}

// the hierarchy reference, then every entry
LogicalAnimationTableTemplate::~LogicalAnimationTableTemplate()
{
    dropContents(m_hierarchyTemplate, m_animationEntries);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// editing

// an empty entry for every logical animation of the hierarchy (vtable +0x10 count, +0x14 name) the table does not have yet; the new
// entries are appended together, then the whole table is re-sorted
void LogicalAnimationTableTemplate::createUnspecifiedEntries()
{
    if (m_hierarchyTemplate == nullptr)
        return;

    std::vector<AnimationEntry *> missing;
    const int names = m_hierarchyTemplate->getLogicalAnimationCount();
    for (int nameIndex = 0; nameIndex < names; ++nameIndex)
    {
        const CrcLowerString &name = m_hierarchyTemplate->getLogicalAnimationName(nameIndex);
        if (!hasLogicalAnimationName(name))
            missing.push_back(new AnimationEntry(name.getString(), nullptr));
    }

    m_animationEntries.insert(m_animationEntries.end(), missing.begin(), missing.end());
    sortEntries(m_animationEntries);
}

// drops every entry whose name the hierarchy never references (vtable +0x1c), except the "default" entry (CrcString operator!
// against cms_defaultEntryName); both reports go to the log
void LogicalAnimationTableTemplate::removeEntriesNotSpecifiedInAsh()
{
    if (m_hierarchyTemplate == nullptr)
        return;

    CrcLowerStringSet referenced;
    m_hierarchyTemplate->addReferencedLogicalAnimationNames(referenced);

    const CrcLowerString defaultName(kDefaultEntry);
    int dropped = 0;

    auto cursor = m_animationEntries.begin();
    while (cursor != m_animationEntries.end())
    {
        const CrcLowerString &entryName = (*cursor)->getName();
        const bool keep = (referenced.find(entryName) != referenced.end()) || !(entryName != defaultName);
        if (keep)
        {
            ++cursor;
            continue;
        }
        Log::write("removing stale entry from lat: logical animation name = [%s].", entryName.getString());
        delete *cursor;
        cursor = m_animationEntries.erase(cursor);
        ++dropped;
    }

    Log::write("removed [%d] stale logical animation entries from lat [%s].", dropped, getName().getString());
}

// the first entry of the name's equal range decides: none + template -> a new entry and a re-sort; found + null -> the entry goes
// found + template -> the entry's template is replaced
void LogicalAnimationTableTemplate::setAnimationTemplate(const CrcLowerString &animationName, const SkeletalAnimationTemplate *animation)
{
    const auto hit = firstEntryNamed(m_animationEntries.begin(), m_animationEntries.end(), animationName);

    if (hit != m_animationEntries.end())
    {
        if (animation != nullptr)
        {
            (*hit)->setSkeletalAnimationTemplate(animation);
            return;
        }
        delete *hit;
        m_animationEntries.erase(hit);
        return;
    }

    if (animation == nullptr)
        return;
    m_animationEntries.push_back(new AnimationEntry(animationName.getString(), animation));
    sortEntries(m_animationEntries);
}

void LogicalAnimationTableTemplate::garbageCollect()
{
    for (AnimationEntry *entry : m_animationEntries)
    {
        if (entry != nullptr)
            entry->garbageCollect();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// writing

int LogicalAnimationTableTemplate::countWritableAnimationEntries() const
{
    return static_cast<int>(std::count_if(m_animationEntries.begin(), m_animationEntries.end(), [](const AnimationEntry *entry) { return entry->isWritable(); }));
}

// FORM LATT { FORM 0000 { INFO { hierarchy reference, int16 writable entry count }  writable entries } }; a table without a hierarchy
// writes nothing
void LogicalAnimationTableTemplate::write(IffWriter &stream) const
{
    if (m_hierarchyTemplate == nullptr)
        return;

    stream.insertForm(StateGraph::TAG_LATT);
    stream.insertForm(StateGraph::TAG_0000);

    stream.insertChunk(StateGraph::TAG_INFO);
    const std::string reference = getProperAshReferenceName();
    stream.insertChunkString(reference.c_str());
    stream.insertChunkData<int16_t>(static_cast<int16_t>(countWritableAnimationEntries()));
    stream.exitChunk();

    for (const AnimationEntry *entry : m_animationEntries)
    {
        if (entry->isWritable())
            entry->write(stream);
    }

    stream.exitForm();
    stream.exitForm();
}

// the hierarchy's name as it goes into a .lat file, with a ".xml" removed.  The original first asks the TreeFile for the shortest existing
// form of the path and falls back to the stored name when that is empty; the file system layer is not part of this library, so the stored
// name is used directly.
std::string LogicalAnimationTableTemplate::getProperAshReferenceName() const
{
    if (m_hierarchyTemplate == nullptr)
        return "<NULL hierarchy template>";

    std::string reference = m_hierarchyTemplate->getName().getString();
    const std::string::size_type suffix = reference.find(".xml");
    if (suffix != std::string::npos)
        reference.erase(suffix, 4);
    return reference;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// loading

// FORM 0000 { INFO { hierarchy path, int16 entry count }  count x FORM ANIM { INFO { logical name }, animation template form } }
//   * names come from the 2048 byte stack buffer of the loader, trailing spaces removed
//   * the "default" entry's position is the loop counter (an entry whose template fails to load leaves no entry but still counts)
//   * without a "default" entry one without a template is appended; finally the entries are sorted (STLport introsort)
void LogicalAnimationTableTemplate::load_0000(Iff &stream)
{
    SkelIff::enterForm(stream, StateGraph::TAG_0000);

    SkelIff::enterChunk(stream, StateGraph::TAG_INFO);
    const std::string hierarchyPath = StateGraph::readBoundedString(stream, 2048);
    m_hierarchyTemplate = AnimationStateHierarchyTemplateList::fetch(TemporaryCrcString(hierarchyPath.c_str(), true));
    if (m_hierarchyTemplate == nullptr)
        Warning("Lat file (%s): associated hierarchy file [%s] failed to load.", getName().getString(), hierarchyPath.c_str());

    const int declared = stream.read_int16();
    if (declared < 0)
        WarningStrictFatal("bad animation entry count [%d].", declared);
    SkelIff::exitChunk(stream);

    if (declared > 0)
        m_animationEntries.reserve(static_cast<std::size_t>(declared));

    for (int position = 0; position < declared; ++position)
    {
        SkelIff::enterForm(stream, StateGraph::TAG_ANIM);

        SkelIff::enterChunk(stream, StateGraph::TAG_INFO);
        std::string logicalName = StateGraph::readBoundedString(stream, 2048);
        SkelIff::exitChunk(stream);
        StateGraph::trimTrailingSpaces(logicalName);

        if (std::strcmp(logicalName.c_str(), kDefaultEntry) == 0)
            m_defaultAnimationEntryIndex = position;

        const SkeletalAnimationTemplate *const animation = SkeletalAnimationTemplateList::fetch(stream);
        if (animation == nullptr)
        {
            WarningStrictFatal("failed to load SkeletalAnimationTemplate straight from iff.");
        }
        else
        {
            m_animationEntries.push_back(new AnimationEntry(logicalName.c_str(), animation));
            animation->release();
        }

        SkelIff::exitForm(stream);
    }

    SkelIff::exitForm(stream);

    if (m_defaultAnimationEntryIndex < 0)
    {
        m_defaultAnimationEntryIndex = getAnimationCount();
        m_animationEntries.push_back(new AnimationEntry(kDefaultEntry, nullptr));
    }
    sortEntries(m_animationEntries);
}
