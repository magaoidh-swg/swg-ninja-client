// CustomizationData.cpp -- the per-object customization variable tree (see CustomizationData.h).
//
// Notes on this build of the program:
//   * persistence knows only format version 1 (writes it, accepts nothing else);
//   * the string form is the version-1 bytes with 0x00 written as FF 01, 0xFF as FF 02, and FF 03 appended;
//   * mount / dismount take no "missing leaf is fine" flag;
//   * a persisted variable that the tree does not declare is skipped with a warning and does not fail the restore.
#include "CustomizationData.h"

#include "CustomizationDataDirectory.h"
#include "CustomizationIdManager.h"
#include "CustomizationVariable.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "Object.h"
#include "ObjectExternals.h"

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

const char CustomizationData::cms_directorySeparator = '/';
const char CustomizationData::cms_stringFieldSeparator = '#';
bool CustomizationData::ms_installed;

namespace
{
    using PersistedList = std::vector<std::pair<std::string, const CustomizationVariable *>>;

    // escape bytes of the string form
    const unsigned char kEscape = 0xff;
    const unsigned char kEscapedZero = 0x01;
    const unsigned char kEscapedEscape = 0x02;
    const unsigned char kEndOfData = 0x03;

    CustomizationData::LogFunction g_dataLossLog;

    // collects the variables that persist, with their full path names
    void collectPersisted(const std::string &fullName, const CustomizationVariable *variable, void *context)
    {
        if (variable->doesVariablePersist())
            static_cast<PersistedList *>(context)->emplace_back(fullName, variable);
    }

    void alterOne(const std::string &, CustomizationVariable *variable, void *context)
    {
        variable->alter(*static_cast<CustomizationData *>(context));
    }

    // the original sends these through sharedLog on channel "customization-data-loss"; here a hook takes them
    void reportDataLoss(const char *format, ...)
    {
        if (g_dataLossLog == nullptr)
            return;
        char text[2048];
        va_list arguments;
        va_start(arguments, format);
        std::vsnprintf(text, sizeof(text) - 1, format, arguments);
        va_end(arguments);
        text[sizeof(text) - 1] = '\0';
        g_dataLossLog("customization-data-loss", text);
    }

    std::string idText(const Object &object)
    {
        return object.getNetworkId().getValueString();
    }

    bool endsWithSeparator(const std::string &path)
    {
        return !path.empty() && path[path.size() - 1] == CustomizationData::cms_directorySeparator;
    }

    // index of the next field separator at or after start, -1 when there is none (also when start is past the end)
    int nextSeparator(const std::string &data, int start)
    {
        if (static_cast<std::size_t>(start) >= data.size())
            return -1;
        const std::size_t found = data.find(CustomizationData::cms_stringFieldSeparator, static_cast<std::size_t>(start));
        return found == std::string::npos ? -1 : static_cast<int>(found);
    }

    // previous hooks of sharedObject's CustomizationDataProperty seam, restored by remove()
    CustomizationData *(*g_priorCreate)(Object *);
    void (*g_priorFetch)(CustomizationData *);
    void (*g_priorRelease)(CustomizationData *);

    CustomizationData *createFor(Object *owner)
    {
        return new CustomizationData(*owner);
    }

    void fetchOne(CustomizationData *data)
    {
        data->fetch();
    }

    void releaseOne(CustomizationData *data)
    {
        data->release();
    }
}

void CustomizationData::setLogFunction(LogFunction function)
{
    g_dataLossLog = function;
}

// The original also creates the pools of CustomizationData / LocalDirectory / RemoteDirectory
// objects here come from the normal heap.  Not in the original: sharedObject is built without this library and reaches it
// through ObjectExternals hooks (CustomizationDataProperty), which install binds to this class.
void CustomizationData::install()
{
    ms_installed = true;
    ObjectExternals::Hooks &hooks = ObjectExternals::hooks();
    g_priorCreate = hooks.customizationDataCreate;
    g_priorFetch = hooks.customizationDataFetch;
    g_priorRelease = hooks.releaseCustomizationData;
    hooks.customizationDataCreate = &createFor;
    hooks.customizationDataFetch = &fetchOne;
    hooks.releaseCustomizationData = &releaseOne;
    ExitChain::add(&CustomizationData::remove, "CustomizationData", 0, false);
}

void CustomizationData::remove()
{
    ms_installed = false;
    ObjectExternals::Hooks &hooks = ObjectExternals::hooks();
    if (hooks.customizationDataCreate != &createFor)
        return;
    hooks.customizationDataCreate = g_priorCreate;
    hooks.customizationDataFetch = g_priorFetch;
    hooks.releaseCustomizationData = g_priorRelease;
}

// hex number up to the next '#'.  The original hands sscanf data.substr(start, separatorIndex) -- the absolute index as the
// length -- which reads the same number because "%x" stops at the separator.
int CustomizationData::parseSeparatedHexInt(const std::string &data, int startPosition, int &endPosition)
{
    endPosition = nextSeparator(data, startPosition);
    if (endPosition < 0)
        return -1;

    const std::string field = data.substr(static_cast<std::size_t>(startPosition), static_cast<std::size_t>(endPosition));
    unsigned parsed = 0;
    if (std::sscanf(field.c_str(), "%x", &parsed) != 1)
    {
        endPosition = -1;
        return -1;
    }
    endPosition += 1;
    return static_cast<int>(parsed);
}

// text up to the next '#'
std::string CustomizationData::parseSeparatedString(const std::string &data, int startPosition, int &endPosition)
{
    const int separator = nextSeparator(data, startPosition);
    if (separator < 0)
    {
        endPosition = -1;
        return std::string();
    }
    endPosition = separator + 1;
    return data.substr(static_cast<std::size_t>(startPosition), static_cast<std::size_t>(separator - startPosition));
}

// "length=N: c0, c1, ..." with the characters as signed decimal numbers
std::string CustomizationData::makeSelectDumpFormat(char const *source)
{
    const std::size_t count = std::strlen(source);
    std::string dump;
    dump.reserve(count * 5 + 1);

    char piece[128];
    std::snprintf(piece, sizeof(piece) - 1, "length=%d: ", static_cast<int>(count));
    piece[sizeof(piece) - 1] = '\0';
    dump += piece;

    for (std::size_t index = 0; index < count; ++index)
    {
        const bool last = index + 1 == count;
        std::snprintf(piece, sizeof(piece) - 1, "%d%s", static_cast<int>(source[index]), last ? "" : ", ");
        piece[sizeof(piece) - 1] = '\0';
        dump += piece;
    }
    return dump;
}

// reference count 0, empty listener list, a fresh local root directory
CustomizationData::CustomizationData(Object &owner)
    : m_referenceCount(0), m_owner(owner), m_rootDirectory(nullptr), m_dependentCustomizationDataMap(nullptr),
      m_modificationCallbacks(new ModificationCallbackDataVector)
{
    m_rootDirectory = new LocalDirectory(*this);
}

// the dependents drop their mounts of this data first
CustomizationData::~CustomizationData()
{
    if (m_dependentCustomizationDataMap != nullptr)
    {
        CustomizationDataIntMap::iterator position = m_dependentCustomizationDataMap->begin();
        while (position != m_dependentCustomizationDataMap->end())
        {
            CustomizationData *const dependent = position->first;
            ++position;   // the notification may remove the entry
            dependent->notifyPendingRemoteDestruction(this);
        }
        delete m_dependentCustomizationDataMap;
    }
    delete m_modificationCallbacks;
    delete m_rootDirectory;
}

void CustomizationData::release() const
{
    if (--m_referenceCount < 1)
        delete this;
}

// the directories along the path are created as needed; on failure the variable is deleted
void CustomizationData::addVariableTakeOwnership(const std::string &fullVariablePathName, CustomizationVariable *variable)
{
    if (variable == nullptr)
    {
        Warning("addVariableTakeOwnership() called with null variable.\n");
        return;
    }

    int nameStart = 0;
    Directory *const holder = findDirectoryFromPathName(fullVariablePathName, false, true, nameStart);
    if (holder == nullptr)
    {
        Warning("addVariableTakeOwnership(): failed to resolve full variable pathname [%s] to local customization directory.\n",
                fullVariablePathName.c_str());
        delete variable;
        return;
    }
    if (!holder->addVariableTakeOwnership(fullVariablePathName, nameStart, variable))
    {
        const char *const fullName = fullVariablePathName.c_str();
        Warning("addVariableTakeOwnership(): failed to add variable [%s] to directory for [%s].\n", fullName + nameStart, fullName);
        delete variable;
        return;
    }
    variable->setOwner(this);
}

const CustomizationVariable *CustomizationData::findConstVariable(const std::string &fullVariablePathName) const
{
    int nameStart = 0;
    const Directory *const holder = findConstDirectoryFromPathName(fullVariablePathName, true, nameStart);
    return holder != nullptr ? holder->findConstVariable(fullVariablePathName, nameStart) : nullptr;
}

CustomizationVariable *CustomizationData::findVariable(const std::string &fullVariablePathName)
{
    int nameStart = 0;
    Directory *const holder = findDirectoryFromPathName(fullVariablePathName, true, true, nameStart);
    return holder != nullptr ? holder->findVariable(fullVariablePathName, nameStart) : nullptr;
}

void CustomizationData::iterateOverConstVariables(ConstIteratorCallback callback, void *context, bool includeRemoteVariables) const
{
    const std::string root(1, cms_directorySeparator);
    static_cast<const Directory *>(m_rootDirectory)->iterateOverConstVariables(root, callback, context, includeRemoteVariables);
}

void CustomizationData::iterateOverVariables(IteratorCallback callback, void *context, bool includeRemoteVariables)
{
    const std::string root(1, cms_directorySeparator);
    m_rootDirectory->iterateOverVariables(root, callback, context, includeRemoteVariables);
}

// mounts remoteDirectory of the other data at localDirectory of this one
bool CustomizationData::mountRemoteCustomizationData(CustomizationData &customizationDataToAttach, const std::string &remoteDirectory,
                                                     const std::string &localDirectory)
{
    int mountNameStart = 0;
    Directory *const mountParent = findDirectoryFromPathName(localDirectory, false, true, mountNameStart);
    if (mountParent == nullptr)
    {
        Warning("mountRemoteCustomizationData(): failed to resolve full localDirectoryPath pathname [%s] to local customization directory.\n",
                localDirectory.c_str());
        return false;
    }

    // the remote path is resolved as a directory: it must end in the separator
    std::string remotePath(remoteDirectory);
    if (!endsWithSeparator(remotePath))
        remotePath += cms_directorySeparator;
    int unused = 0;
    Directory *const target = customizationDataToAttach.findDirectoryFromPathName(remotePath, true, false, unused);
    if (target == nullptr)
    {
        Warning("designer bug: /shared_owner/ customization data missing for object template [%s].",
                customizationDataToAttach.getOwnerObject().getObjectTemplateName());
        return false;
    }

    mountParent->replaceOrAddDirectory(localDirectory, mountNameStart, new RemoteDirectory(customizationDataToAttach, *this, *target));
    signalModified();
    return true;
}

bool CustomizationData::dismountRemoteCustomizationData(const std::string &localDirectoryPathName)
{
    const char *const pathText = localDirectoryPathName.c_str();
    if (endsWithSeparator(localDirectoryPathName))
    {
        Warning("dismountRemoteCustomizationData(): localDirectoryPathName arg [%s] must not have a trailing directory separator]", pathText);
        return false;
    }

    int leafStart = 0;
    Directory *const parent = findDirectoryFromPathName(localDirectoryPathName, false, false, leafStart);
    if (parent == nullptr)
    {
        Warning("dismountRemoteCustomizationData(): local parent of directory [%s] does not exist", pathText);
        return false;
    }

    Directory *const leaf = parent->findDirectory(localDirectoryPathName, leafStart);
    if (leaf == nullptr)
    {
        Warning("dismountRemoteCustomizationData(): leaf directory [%s] does not exist.", pathText);
        return false;
    }

    RemoteDirectory *const mount = dynamic_cast<RemoteDirectory *>(leaf);
    if (mount == nullptr)
    {
        Warning("dismountRemoteCustomizationData(): directory [%s] exists but is not a mounted directory.", pathText);
        return false;
    }
    parent->deleteDirectory(mount);
    return true;
}

// the data that owns the directory a "/"-terminated path names (through mounts)
const CustomizationData *CustomizationData::getDirectoryOwner(const std::string &directory) const
{
    if (!endsWithSeparator(directory))
        return nullptr;
    int unused = 0;
    const Directory *const holder = findConstDirectoryFromPathName(directory, true, unused);
    return holder != nullptr ? &holder->getOwner() : nullptr;
}

std::string CustomizationData::writeLocalDataToString() const
{
    ByteVector bytes;
    saveToByteVector(bytes, false);

    std::string encoded;
    for (const std::uint8_t byte : bytes)
    {
        if (byte == 0x00)
        {
            encoded += static_cast<char>(kEscape);
            encoded += static_cast<char>(kEscapedZero);
        }
        else if (byte == kEscape)
        {
            encoded += static_cast<char>(kEscape);
            encoded += static_cast<char>(kEscapedEscape);
        }
        else
            encoded += static_cast<char>(byte);
    }
    encoded += static_cast<char>(kEscape);
    encoded += static_cast<char>(kEndOfData);
    return encoded;
}

// decodes the string form and restores from it; corrupt escapes abort with a warning and a data-loss report
void CustomizationData::loadLocalDataFromString(const std::string &stringData)
{
    const Object &object = getOwnerObject();
    const std::string id = idText(object);
    const char *const templateName = object.getObjectTemplateName();

    ByteVector bytes;
    bytes.reserve(stringData.size());

    const std::size_t length = stringData.size();
    std::size_t index = 0;
    while (index < length)
    {
        const char current = stringData[index];
        if (current != static_cast<char>(kEscape))
        {
            bytes.push_back(static_cast<std::uint8_t>(current));
            ++index;
            continue;
        }

        if (index + 1 == length)
        {
            Warning("object id [%s], template [%s]: corrupt customization data, unexpected end of data, invalid string form [%s].", id.c_str(),
                    templateName, stringData.c_str());
            const std::string dump = makeSelectDumpFormat(stringData.c_str());
            reportDataLoss("corrupt encoded data (expecting escaped char) for id=[%s],template=[%s], corrupt data in SELECT DUMP format:[%s]",
                           id.c_str(), templateName, dump.c_str());
            return;
        }

        const char code = stringData[index + 1];
        if (code == static_cast<char>(kEscapedZero))
            bytes.push_back(0x00);
        else if (code == static_cast<char>(kEscapedEscape))
            bytes.push_back(kEscape);
        else if (code == static_cast<char>(kEndOfData))
        {
            if (index + 2 != length)
                Warning("object id [%s], template [%s]: corrupt customization data, found end-of-data escape sequence while not at end of data, "
                        "invalid string form [%s], ignoring.",
                        id.c_str(), templateName, stringData.c_str());
        }
        else
        {
            const int ordinal = static_cast<int>(code);
            Warning("object id [%s], template [%s]: corrupt customization data, unsupported escape character ord=[%d], invalid string form [%s].",
                    id.c_str(), templateName, ordinal, stringData.c_str());
            const std::string dump = makeSelectDumpFormat(stringData.c_str());
            reportDataLoss("corrupt encoded data (unsupported escaped char: ord=%d) for id=[%s],template=[%s],corrupt data in SELECT DUMP format:[%s]",
                           ordinal, id.c_str(), templateName, dump.c_str());
            return;
        }
        index += 2;
    }

    if (!restoreFromByteVector(bytes))
        Warning("object id [%s], template [%s]: customization data restore error, came from ascii string [%s].", id.c_str(), templateName,
                stringData.c_str());
}

void CustomizationData::registerModificationListener(ModificationCallback modificationCallback, const void *context)
{
    ModificationCallbackData listener;
    listener.m_callback = modificationCallback;
    listener.m_context = context;
    m_modificationCallbacks->push_back(listener);
}

// removes the first registration of exactly this callback / context pair
void CustomizationData::deregisterModificationListener(ModificationCallback modificationCallback, const void *context)
{
    ModificationCallbackDataVector &listeners = *m_modificationCallbacks;
    for (ModificationCallbackDataVector::iterator position = listeners.begin(); position != listeners.end(); ++position)
    {
        if (position->m_callback == modificationCallback && position->m_context == context)
        {
            listeners.erase(position);
            return;
        }
    }
    Warning("specified callback/context pair not registered [0x%08x/0x%08x]",
            static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(modificationCallback)),
            static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(context)));
}

// own listeners, then (recursively) every data that mounts this one.  The listeners run over a snapshot: a callback may
// (de)register listeners, which the original's captured [begin, end) walk does not survive.
void CustomizationData::signalModified() const
{
    const ModificationCallbackDataVector snapshot(*m_modificationCallbacks);
    for (const ModificationCallbackData &listener : snapshot)
        listener.m_callback(*this, listener.m_context);

    if (m_dependentCustomizationDataMap == nullptr)
        return;
    for (const CustomizationDataIntMap::value_type &dependent : *m_dependentCustomizationDataMap)
        dependent.first->signalModified();
}

void CustomizationData::alterLocalVariables()
{
    iterateOverVariables(&alterOne, this, false);
}

// a leading '/' is skipped; an empty path warns
const CustomizationData::Directory *CustomizationData::findConstDirectoryFromPathName(const std::string &variablePathName,
                                                                                      bool traverseRemoteDirectories,
                                                                                      int &directoryEntryStartIndex) const
{
    return const_cast<CustomizationData *>(this)->findDirectoryFromPathName(variablePathName, traverseRemoteDirectories, false,
                                                                            directoryEntryStartIndex);
}

CustomizationData::Directory *CustomizationData::findDirectoryFromPathName(const std::string &variablePathName, bool traverseRemoteDirectories,
                                                                         bool createLocalMissingDirectories, int &directoryEntryStartIndex)
{
    if (variablePathName.empty())
    {
        Warning("findDirectoryFromVariablePath() called with empty variablePathName name.");
        return nullptr;
    }
    const int start = variablePathName[0] == cms_directorySeparator ? 1 : 0;
    Directory *holder = nullptr;
    if (!m_rootDirectory->resolvePathNameToDirectory(variablePathName, start, traverseRemoteDirectories, createLocalMissingDirectories, holder,
                                                     directoryEntryStartIndex))
        return nullptr;
    return holder;
}

// reference-counted set of the data that mount this one
void CustomizationData::addDependentCustomizationData(CustomizationData *customizationData)
{
    if (m_dependentCustomizationDataMap == nullptr)
        m_dependentCustomizationDataMap = new CustomizationDataIntMap;
    ++(*m_dependentCustomizationDataMap)[customizationData];
}

void CustomizationData::removeDependentCustomizationData(CustomizationData *customizationData)
{
    if (m_dependentCustomizationDataMap != nullptr)
    {
        const CustomizationDataIntMap::iterator found = m_dependentCustomizationDataMap->find(customizationData);
        if (found != m_dependentCustomizationDataMap->end())
        {
            if (--found->second < 1)
                m_dependentCustomizationDataMap->erase(found);
            return;
        }
    }
    Warning("removeDependentCustomizationData(): customizationData [0x%08x] not dependent on this instance.",
            static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(customizationData)));
}

void CustomizationData::notifyPendingRemoteDestruction(const CustomizationData *customizationData)
{
    if (customizationData != nullptr)
        m_rootDirectory->deleteLinksTo(*customizationData);
}

// version byte 1, variable count, then per variable its id (bit 0x80 = two-byte value) and its bytes
void CustomizationData::saveToByteVector(ByteVector &data, bool persistRemoteData) const
{
    PersistedList persisted;
    iterateOverConstVariables(&collectPersisted, &persisted, persistRemoteData);

    data.push_back(1);

    const int count = static_cast<int>(persisted.size());
    if (count > 0xff)
        Fatal("CustomizationData persistence format must be upgraded.  version 1 only supports 255 persisted variables but object id [%s] has %d variables.",
              idText(getOwnerObject()).c_str(), count);

    data.reserve(static_cast<std::size_t>(count) * 2 + 3);
    data.push_back(static_cast<std::uint8_t>(count));

    for (const PersistedList::value_type &entry : persisted)
    {
        int id = -1;
        if (!CustomizationIdManager::mapStringToId(entry.first.c_str(), id))
            Fatal("object id [%s] failed to map customization variable name [%s] to a customization variable id. Somebody forgot to run the "
                  "customization id update process. Will not try to save incomplete data.",
                  idText(getOwnerObject()).c_str(), entry.first.c_str());

        std::uint8_t tag = static_cast<std::uint8_t>(id);
        if (entry.second->getPersistedDataByteCount() == 2)
            tag = static_cast<std::uint8_t>(tag | 0x80);
        data.push_back(tag);
        entry.second->saveToByteVector(data);
    }
}

bool CustomizationData::restoreFromByteVector(ByteVector const &data)
{
    const Object &object = getOwnerObject();
    if (data.empty())
    {
        Warning("object id [%s], template [%s] tried to restore customization data from zero-length customization data.", idText(object).c_str(),
                object.getObjectTemplateName());
        return false;
    }

    const int version = data[0];
    if (version != 1)
    {
        Warning("object id [%s], template [%s] tried to restore customization data from unsupported version [%d].", idText(object).c_str(),
                object.getObjectTemplateName(), version);
        return false;
    }

    if (!restoreFromByteVector_1(data))
        return false;
    signalModified();
    return true;
}

bool CustomizationData::restoreFromByteVector_1(ByteVector const &data)
{
    const Object &object = getOwnerObject();
    const int size = static_cast<int>(data.size());
    if (size < 2)
    {
        Warning("object id [%s], template [%s] tried to restore customization data from corrupt customization data version 1.",
                idText(object).c_str(), object.getObjectTemplateName());
        return false;
    }

    const int count = data[1];
    const int smallest = 2 + count * 2;
    if (size < smallest)
    {
        Warning("object id [%s], template [%s] customization data corrupted: must be at least [%d] bytes for [%d] variables but only contains [%d] bytes.",
                idText(object).c_str(), object.getObjectTemplateName(), smallest, count, size);
        return false;
    }

    std::string name;
    int cursor = 2;
    for (int done = 0; done < count; ++done)
    {
        // The size check assumes two bytes per variable while a two-byte value takes three, so with such data the original reads the
        // next id from past the end of its buffer; 0 is read there instead of indexing the vector out of range.
        const unsigned tag = cursor < size ? data[static_cast<std::size_t>(cursor)] : 0u;
        const int valueStart = cursor + 1;
        const int id = static_cast<int>(tag & 0x7f);
        const int width = (tag & 0x80) != 0 ? 2 : 1;

        if (!CustomizationIdManager::mapIdToString(id, name))
        {
            Warning("object id [%s], template [%s] references unmapped variable, id=[%d], variable size = [%d], aborting load.",
                    idText(object).c_str(), object.getObjectTemplateName(), id, width);
            return false;
        }

        CustomizationVariable *const variable = findVariable(name);
        if (variable == nullptr)
            Warning("object id [%s], template [%s] references undeclared variable [%s], ignoring variable.", idText(object).c_str(),
                    object.getObjectTemplateName(), name.c_str());
        else if (!variable->restoreFromByteVector(data, valueStart, width))
        {
            Warning("object id [%s], template [%s] references customization variable [%s]; data restoration failed.", idText(object).c_str(),
                    object.getObjectTemplateName(), name.c_str());
            return false;
        }
        cursor = valueStart + width;
    }
    return true;
}
