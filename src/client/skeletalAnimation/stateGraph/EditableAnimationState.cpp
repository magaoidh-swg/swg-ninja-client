// EditableAnimationState.cpp -- see EditableAnimationState.h.  Warning / Fatal texts are the original's own strings.
// A Fatal of the original throws SkeletalAnimationError here (StateGraph::dataFatal).
#include "EditableAnimationState.h"

#include "AnimationStateNameIdManager.h"
#include "EditableAnimationStateHierarchyTemplate.h"
#include "EditableAnimationStateLink.h"
#include "EditableBasicAnimationAction.h"
#include "EditableMovementAnimationAction.h"
#include "StlportSort.h"

#include <algorithm>
#include <cstdint>

namespace
{
    // states ordered by name (CrcString operator<), the order of the child list
    bool nameOrder(const EditableAnimationState *left, const EditableAnimationState *right)
    {
        return left->getStateName() < right->getStateName();
    }

    // the ConstCharCrcString "default" that a new state copies as its logical animation name
    const CrcString &defaultAnimationName()
    {
        static const ConstCharCrcString s_name("default");
        return s_name;
    }

    template <typename T>
    void deleteEach(std::vector<T *> &items)
    {
        for (T *item : items)
            delete item;
    }

    // read a reserve count (int16) the way the loaders size their vectors; a negative count reserves nothing here
    std::size_t reserveCount(int count)
    {
        return (count > 0) ? static_cast<std::size_t>(count) : 0u;
    }

    unsigned addressOf(const void *pointer)
    {
        return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// construction / destruction

// an empty state (no name, empty logical animation), then the loader of the format.  The data error of a bad format is thrown after
// the members exist, so the partly built state is cleaned up before the exception leaves.
EditableAnimationState::EditableAnimationState(EditableAnimationStateHierarchyTemplate &owner, Iff &iff, int format)
    : AnimationState(),
      m_owner(owner),
      m_name(nullptr),
      m_pathCache(),
      m_parent(nullptr),
      m_children(),
      m_animationName("", false),
      m_links(),
      m_actionList(nullptr),
      m_granted(nullptr),
      m_denied(nullptr)
{
    try
    {
        if (format != 0 && format != 1 && format != 2)
            StateGraph::dataFatal("EditableAnimationState: unsupported format version [%d].", format);
        readStateForm(iff, format);
    }
    catch (...)
    {
        releaseContents();
        delete m_name;
        m_name = nullptr;
        throw;
    }
}

// a fresh state: its own copy of the name id, the logical animation "default", three empty (allocated) vectors
EditableAnimationState::EditableAnimationState(const AnimationStateNameId &name, EditableAnimationStateHierarchyTemplate &owner)
    : AnimationState(),
      m_owner(owner),
      m_name(new AnimationStateNameId(name)),
      m_pathCache(),
      m_parent(nullptr),
      m_children(),
      m_animationName(defaultAnimationName()),
      m_links(),
      m_actionList(new ActionList()),
      m_granted(new GroupIndices()),
      m_denied(new GroupIndices())
{
}

// what both the destructor and a failed load free: the group vectors, the actions (and their vector), the links and the children
void EditableAnimationState::releaseContents()
{
    delete m_denied;
    m_denied = nullptr;
    delete m_granted;
    m_granted = nullptr;

    if (m_actionList != nullptr)
    {
        deleteEach(*m_actionList);
        delete m_actionList;
        m_actionList = nullptr;
    }

    deleteEach(m_links);
    m_links.clear();

    removeAllChildStates();
}

// the contents, then this state leaves its parent, then the name id
EditableAnimationState::~EditableAnimationState()
{
    releaseContents();

    if (m_parent != nullptr)
    {
        EditableAnimationState *const parent = m_parent;
        m_parent = nullptr;
        parent->removeChildState(this);
    }

    delete m_name;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// the AnimationState interface

// the id is returned through a hidden pointer in the original
const AnimationStateNameId EditableAnimationState::getStateNameId() const
{
    return *m_name;
}

// The path is rebuilt from the root on every call.
const AnimationStatePath &EditableAnimationState::getStatePath() const
{
    appendPathTo(m_pathCache);
    return m_pathCache;
}

const AnimationState *EditableAnimationState::getConstParentState() const
{
    return m_parent;
}

CrcString const &EditableAnimationState::getLogicalAnimationName() const
{
    return m_animationName;
}

int EditableAnimationState::getChildStateCount() const
{
    return static_cast<int>(m_children.size());
}

// retail indexes without a check
const AnimationState &EditableAnimationState::getConstChildState(int childIndex) const
{
    if (childIndex < 0 || childIndex >= getChildStateCount())
        StateGraph::dataFatal("EditableAnimationState: child index %d is outside the %d children.", childIndex, getChildStateCount());
    return *m_children[static_cast<std::size_t>(childIndex)];
}

// the name of the id is searched in the name ordered children with the original's equal_range; the first equal child wins
bool EditableAnimationState::lookupChildStateIndex(const AnimationStateNameId &name, int &childIndex) const
{
    const CrcLowerString &wanted = AnimationStateNameIdManager::getNameString(name);

    const auto childBelow = [](const EditableAnimationState *child, const CrcLowerString *key) { return child->getStateName() < *key; };
    const auto keyBelow   = [](const CrcLowerString *key, const EditableAnimationState *child) { return *key < child->getStateName(); };
    const auto hit = StateGraph::equalRangeFirst(m_children.begin(), m_children.end(), &wanted, childBelow, keyBelow);

    if (hit == m_children.end())
    {
        childIndex = -1;
        return false;
    }
    childIndex = static_cast<int>(hit - m_children.begin());
    return true;
}

int EditableAnimationState::getLinkCount() const
{
    return static_cast<int>(m_links.size());
}

// retail indexes without a check
const AnimationStateLink &EditableAnimationState::getConstLink(int linkIndex) const
{
    if (linkIndex < 0 || linkIndex >= getLinkCount())
        StateGraph::dataFatal("EditableAnimationState: link index %d is outside the %d links.", linkIndex, getLinkCount());
    return *m_links[static_cast<std::size_t>(linkIndex)];
}

int EditableAnimationState::getActionCount() const
{
    return (m_actionList != nullptr) ? static_cast<int>(m_actionList->size()) : 0;
}

// retail indexes without a check
const AnimationAction &EditableAnimationState::getConstAction(int actionIndex) const
{
    if (actionIndex < 0 || actionIndex >= getActionCount())
        StateGraph::dataFatal("EditableAnimationState: action index %d is outside the %d actions.", actionIndex, getActionCount());
    return *(*m_actionList)[static_cast<std::size_t>(actionIndex)];
}

int EditableAnimationState::getGrantedActionGroupCount() const
{
    return (m_granted != nullptr) ? static_cast<int>(m_granted->size()) : 0;
}

// retail indexes without a check
int EditableAnimationState::getGrantedActionGroupIndex(int slot) const
{
    if (slot < 0 || slot >= getGrantedActionGroupCount())
        StateGraph::dataFatal("EditableAnimationState: granted group slot %d is outside the %d entries.", slot, getGrantedActionGroupCount());
    return (*m_granted)[static_cast<std::size_t>(slot)];
}

int EditableAnimationState::getDeniedActionGroupCount() const
{
    return (m_denied != nullptr) ? static_cast<int>(m_denied->size()) : 0;
}

// retail indexes without a check
int EditableAnimationState::getDeniedActionGroupIndex(int slot) const
{
    if (slot < 0 || slot >= getDeniedActionGroupCount())
        StateGraph::dataFatal("EditableAnimationState: denied group slot %d is outside the %d entries.", slot, getDeniedActionGroupCount());
    return (*m_denied)[static_cast<std::size_t>(slot)];
}

// this state's logical animation (unless empty), then what its actions (vtable +0x14), links (+0x10) and children (+0x40) reference
void EditableAnimationState::addReferencedLogicalAnimationNames(CrcLowerStringSet &names) const
{
    const char *const own = m_animationName.getString();
    if (own[0] != '\0')
        names.insert(CrcLowerString(own));

    if (m_actionList != nullptr)
    {
        for (const EditableAnimationAction *action : *m_actionList)
            action->addReferencedLogicalAnimationNames(names);
    }
    for (const EditableAnimationStateLink *link : m_links)
        link->addReferencedLogicalAnimationNames(names);
    for (const EditableAnimationState *child : m_children)
        child->addReferencedLogicalAnimationNames(names);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// editing

CrcString const &EditableAnimationState::getStateName() const
{
    return AnimationStateNameIdManager::getNameString(*m_name);
}

void EditableAnimationState::setStateNameId(const AnimationStateNameId &name)
{
    *m_name = name;
}

// the text and crc are taken as they are (CrcString set(text, crc), vtable +0xc)
void EditableAnimationState::setLogicalAnimationName(CrcString const &animationName)
{
    m_animationName.set(animationName.getString(), animationName.getCrc());
}

void EditableAnimationState::setParentState(EditableAnimationState *parent)
{
    m_parent = parent;
}

// retail indexes without a check
EditableAnimationState &EditableAnimationState::getChildState(int childIndex)
{
    if (childIndex < 0 || childIndex >= getChildStateCount())
        StateGraph::dataFatal("EditableAnimationState: child index %d is outside the %d children.", childIndex, getChildStateCount());
    return *m_children[static_cast<std::size_t>(childIndex)];
}

// appended, adopted, and the list re-sorted by name with the original's STLport introsort
void EditableAnimationState::addChildState(EditableAnimationState *child)
{
    m_children.push_back(child);
    child->setParentState(this);
    StlportSort::sort(m_children.data(), m_children.data() + m_children.size(), nameOrder);
}

// the child is detached, not deleted
void EditableAnimationState::removeChildState(EditableAnimationState *child)
{
    const auto position = std::find(m_children.begin(), m_children.end(), child);
    if (position == m_children.end())
    {
        Warning("removeChildState(): specified child [0x%08x] is not a child.", addressOf(child));
        return;
    }
    m_children.erase(position);
    child->setParentState(nullptr);
}

// every child is detached first, then deleted.  The original keeps the stale pointers in its vector (it only runs on the way to
// the destructor); this code empties the vector as well.
void EditableAnimationState::removeAllChildStates()
{
    ChildList doomed;
    doomed.swap(m_children);
    for (EditableAnimationState *child : doomed)
        child->setParentState(nullptr);
    deleteEach(doomed);
}

// retail indexes without a check
EditableAnimationStateLink &EditableAnimationState::getLink(int linkIndex)
{
    if (linkIndex < 0 || linkIndex >= getLinkCount())
        StateGraph::dataFatal("EditableAnimationState: link index %d is outside the %d links.", linkIndex, getLinkCount());
    return *m_links[static_cast<std::size_t>(linkIndex)];
}

void EditableAnimationState::addLink(EditableAnimationStateLink *link)
{
    m_links.push_back(link);
}

// the link is detached, not deleted.  The original tests the search result against null instead of the end, so an unknown link would make
// it erase past the end; this code reports the unknown link with the original's warning instead.
void EditableAnimationState::removeLink(EditableAnimationStateLink *link)
{
    const auto position = std::find(m_links.begin(), m_links.end(), link);
    if (position == m_links.end())
    {
        Warning("tried to remove EditableAnimationStateLink (0x%08x) but state doesn't know about link.", addressOf(link));
        return;
    }
    m_links.erase(position);
}

// retail indexes without a check
EditableAnimationAction &EditableAnimationState::getAction(int actionIndex)
{
    if (actionIndex < 0 || actionIndex >= getActionCount())
        StateGraph::dataFatal("EditableAnimationState: action index %d is outside the %d actions.", actionIndex, getActionCount());
    return *(*m_actionList)[static_cast<std::size_t>(actionIndex)];
}

// null is ignored; otherwise appended (the vector is made on first use) and the list re-sorted alphabetically with the
// original's STLport introsort
void EditableAnimationState::addAction(EditableAnimationAction *action)
{
    if (action == nullptr)
        return;
    if (m_actionList == nullptr)
        m_actionList = new ActionList();

    m_actionList->push_back(action);

    const AnimationAction::LessNameAbcOrderPointerComparator alphabetical;
    StlportSort::sort(m_actionList->data(), m_actionList->data() + m_actionList->size(),
                      [&alphabetical](const EditableAnimationAction *left, const EditableAnimationAction *right) { return alphabetical(left, right); });
}

// detached, not deleted; an unknown action is reported by name
void EditableAnimationState::removeAction(EditableAnimationAction *action)
{
    if (action == nullptr)
        return;

    if (m_actionList != nullptr)
    {
        const auto position = std::find(m_actionList->begin(), m_actionList->end(), action);
        if (position != m_actionList->end())
        {
            m_actionList->erase(position);
            return;
        }
    }
    Warning("specified action [%s] does not exist for state.", action->getName().getString());
}

// a group that is already granted, or that this state denies, is refused with a warning
void EditableAnimationState::addGrantedActionGroupIndex(int groupIndex)
{
    if (m_granted == nullptr)
        m_granted = new GroupIndices();

    if (std::count(m_granted->begin(), m_granted->end(), groupIndex) != 0)
    {
        Warning("tried to add granted action group [%d] when already exists for this state.", groupIndex);
        return;
    }
    if (m_denied != nullptr && std::count(m_denied->begin(), m_denied->end(), groupIndex) != 0)
    {
        Warning("tried to add granted action group [%d] when action group is denied for this state.", groupIndex);
        return;
    }
    m_granted->push_back(groupIndex);
}

void EditableAnimationState::deleteGrantedActionGroupIndex(int groupIndex)
{
    if (m_granted != nullptr)
    {
        const auto position = std::find(m_granted->begin(), m_granted->end(), groupIndex);
        if (position != m_granted->end())
        {
            m_granted->erase(position);
            return;
        }
    }
    Warning("Tried to delete granted action group [%d] when does not exist for this state.", groupIndex);
}

// a group that this state grants, or already denies, is refused with a warning
void EditableAnimationState::addDeniedActionGroupIndex(int groupIndex)
{
    if (m_denied == nullptr)
        m_denied = new GroupIndices();

    if (m_granted != nullptr && std::count(m_granted->begin(), m_granted->end(), groupIndex) != 0)
    {
        Warning("tried to add denied action group [%d] when exists in granted action group.", groupIndex);
        return;
    }
    if (std::count(m_denied->begin(), m_denied->end(), groupIndex) != 0)
    {
        Warning("tried to add denied action group [%d] multiple times to the same state.", groupIndex);
        return;
    }
    m_denied->push_back(groupIndex);
}

void EditableAnimationState::deleteDeniedActionGroupIndex(int groupIndex)
{
    if (m_denied != nullptr)
    {
        const auto position = std::find(m_denied->begin(), m_denied->end(), groupIndex);
        if (position != m_denied->end())
        {
            m_denied->erase(position);
            return;
        }
    }
    Warning("Tried to delete denied action group [%d] when does not exist for this state.", groupIndex);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// writing (always the 0002 layout)

// chunk { int16 count, count x int16 }, nothing at all for an empty list
void EditableAnimationState::writeGroupChunk(IffWriter &iff, const GroupIndices &indices, Tag chunk)
{
    if (indices.empty())
        return;
    iff.insertChunk(chunk);
    iff.insertChunkData<int16_t>(static_cast<int16_t>(indices.size()));
    for (int value : indices)
        iff.insertChunkData<int16_t>(static_cast<int16_t>(value));
    iff.exitChunk();
}

// FORM STAT { INFO { name, logical animation }  [FORM ACTS]  [GAGR] [DAGR]  [FORM LNKS]  [FORM CHLD] }.  The children are sorted by name
// in place (STLport introsort) before they are written.
void EditableAnimationState::write(IffWriter &iff) const
{
    iff.insertForm(StateGraph::TAG_STAT);

    iff.insertChunk(StateGraph::TAG_INFO);
    iff.insertChunkString(AnimationStateNameIdManager::getNameString(*m_name).getString());
    iff.insertChunkString(m_animationName.getString());
    iff.exitChunk();

    if (m_actionList != nullptr && !m_actionList->empty())
    {
        iff.insertForm(StateGraph::TAG_ACTS);
        iff.insertChunk(StateGraph::TAG_INFO);
        iff.insertChunkData<int16_t>(static_cast<int16_t>(m_actionList->size()));
        iff.exitChunk();
        for (const EditableAnimationAction *action : *m_actionList)
            action->write(iff);
        iff.exitForm();
    }

    if (m_granted != nullptr)
        writeGroupChunk(iff, *m_granted, StateGraph::TAG_GAGR);
    if (m_denied != nullptr)
        writeGroupChunk(iff, *m_denied, StateGraph::TAG_DAGR);

    if (!m_links.empty())
    {
        iff.insertForm(StateGraph::TAG_LNKS);
        iff.insertChunk(StateGraph::TAG_INFO);
        iff.insertChunkData<int16_t>(static_cast<int16_t>(m_links.size()));
        iff.exitChunk();
        for (const EditableAnimationStateLink *link : m_links)
            link->write(iff);
        iff.exitForm();
    }

    if (!m_children.empty())
    {
        ChildList &ordered = const_cast<ChildList &>(m_children);
        StlportSort::sort(ordered.data(), ordered.data() + ordered.size(), nameOrder);

        iff.insertForm(StateGraph::TAG_CHLD);
        iff.insertChunk(StateGraph::TAG_INFO);
        iff.insertChunkData<int16_t>(static_cast<int16_t>(ordered.size()));
        iff.exitChunk();
        for (const EditableAnimationState *child : ordered)
            child->write(iff);
        iff.exitForm();
    }

    iff.exitForm();
}

// the ancestors' part first (the root clears the path), then this state's id
void EditableAnimationState::appendPathTo(AnimationStatePath &path) const
{
    if (m_parent == nullptr)
        path.clearPath();
    else
        m_parent->appendPathTo(path);
    path.appendState(*m_name);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------
// loading: FORM STAT of the formats 0, 1 and 2
//   INFO   state name; formats 0/1: int16 index into the hierarchy's logical animation table, format 2: the logical animation name itself
//   LOCA   formats 0/1 only, optional: one int16, unused
//   ACTS   optional form: INFO { int16 count }, then count actions (ACTN basic; MVAC movement aware from format 1)
//   GAGR / DAGR   optional chunks: int16 count, count x int16 action group index (granted / denied)
//   LNKS   optional form: INFO { int16 count }, then count LINK chunks
//   CHLD   optional form: INFO { int16 count }, then count child STAT forms of the same format

void EditableAnimationState::readStateForm(Iff &iff, int format)
{
    SkelIff::enterForm(iff, StateGraph::TAG_STAT);

    readStateInfo(iff, format);

    if (format < 2 && SkelIff::enterOptionalChunk(iff, StateGraph::TAG_LOCA))
    {
        static_cast<void>(iff.read_int16());
        SkelIff::exitChunk(iff);
    }

    if (SkelIff::enterOptionalForm(iff, StateGraph::TAG_ACTS))
        readActionForm(iff, format);

    if (SkelIff::enterOptionalChunk(iff, StateGraph::TAG_GAGR))
        readGroupChunk(iff, m_granted);
    if (SkelIff::enterOptionalChunk(iff, StateGraph::TAG_DAGR))
        readGroupChunk(iff, m_denied);

    if (SkelIff::enterOptionalForm(iff, StateGraph::TAG_LNKS))
        readLinkForm(iff, format);
    if (SkelIff::enterOptionalForm(iff, StateGraph::TAG_CHLD))
        readChildForm(iff, format);

    SkelIff::exitForm(iff);
}

// the INFO chunk: a new name id from the state name (1024 byte buffer of the loaders), then the logical animation name
void EditableAnimationState::readStateInfo(Iff &iff, int format)
{
    SkelIff::enterChunk(iff, StateGraph::TAG_INFO);

    const std::string stateName = StateGraph::readBoundedString(iff);
    delete m_name;
    m_name = nullptr;
    m_name = new AnimationStateNameId(AnimationStateNameIdManager::createId(CrcLowerString(stateName.c_str())));

    if (format >= 2)
    {
        const std::string animationName = StateGraph::readBoundedString(iff);
        m_animationName.set(animationName.c_str(), true);        // vtable +0x10: normalised
    }
    else
    {
        // the original looks the index up without a range check (vtable +0x14 of the hierarchy template)
        const int tableIndex = iff.read_int16();
        const int tableSize  = m_owner.getLogicalAnimationCount();
        if (tableIndex < 0 || tableIndex >= tableSize)
            StateGraph::dataFatal("EditableAnimationState: logical animation table index %d is out of range (table size %d).", tableIndex, tableSize);
        setLogicalAnimationName(m_owner.getLogicalAnimationName(tableIndex));
    }

    SkelIff::exitChunk(iff);
}

// FORM ACTS (entered by the caller): any actions already held are deleted first.  Format 0 knows only ACTN and passes over any other tag without a
// Fatal (the strict exitForm then reports the unread action); formats 1 and 2 also take MVAC and treat anything else as fatal.
void EditableAnimationState::readActionForm(Iff &iff, int format)
{
    SkelIff::enterChunk(iff, StateGraph::TAG_INFO);
    const int count = iff.read_int16();
    SkelIff::exitChunk(iff);

    if (m_actionList == nullptr)
    {
        m_actionList = new ActionList();
    }
    else
    {
        deleteEach(*m_actionList);
        m_actionList->clear();
    }
    m_actionList->reserve(reserveCount(count));

    for (int remaining = count; remaining > 0; --remaining)
    {
        const Tag kind = iff.getCurrentName();
        if (kind == StateGraph::TAG_ACTN)
        {
            m_actionList->push_back(new EditableBasicAnimationAction(m_owner, iff, format));
            continue;
        }
        if (format == 0)
            continue;
        if (kind == StateGraph::TAG_MVAC)
        {
            m_actionList->push_back(new EditableMovementAnimationAction(m_owner, iff, format));
            continue;
        }
        StateGraph::dataFatal("Unsupported action type [%s].", tagToString(kind).c_str());
    }

    SkelIff::exitForm(iff);
}

// GAGR / DAGR (entered by the caller): the vector is made on first use, otherwise emptied, then filled
void EditableAnimationState::readGroupChunk(Iff &iff, GroupIndices *&indices)
{
    const int count = iff.read_int16();
    if (indices == nullptr)
        indices = new GroupIndices();
    else
        indices->clear();
    indices->reserve(reserveCount(count));

    for (int remaining = count; remaining > 0; --remaining)
        indices->push_back(iff.read_int16());

    SkelIff::exitChunk(iff);
}

// FORM LNKS (entered by the caller)
void EditableAnimationState::readLinkForm(Iff &iff, int format)
{
    SkelIff::enterChunk(iff, StateGraph::TAG_INFO);
    const int count = iff.read_int16();
    SkelIff::exitChunk(iff);

    m_links.reserve(reserveCount(count));
    for (int remaining = count; remaining > 0; --remaining)
        m_links.push_back(new EditableAnimationStateLink(m_owner, iff, format));

    SkelIff::exitForm(iff);
}

// FORM CHLD (entered by the caller): each child is loaded recursively and adopted in file order (no sort here)
void EditableAnimationState::readChildForm(Iff &iff, int format)
{
    SkelIff::enterChunk(iff, StateGraph::TAG_INFO);
    const int count = iff.read_int16();
    SkelIff::exitChunk(iff);

    m_children.reserve(reserveCount(count));
    for (int remaining = count; remaining > 0; --remaining)
    {
        EditableAnimationState *const child = new EditableAnimationState(m_owner, iff, format);
        m_children.push_back(child);
        child->setParentState(this);
    }

    SkelIff::exitForm(iff);
}
