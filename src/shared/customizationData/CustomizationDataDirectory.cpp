// CustomizationDataDirectory.cpp -- directory nodes of a CustomizationData tree; the layouts are in CustomizationDataDirectory.h.
#include "CustomizationDataDirectory.h"

#include "CustomizationVariable.h"
#include "Fatal.h"

#include <cstdint>
#include <string>
#include <tuple>
#include <utility>

namespace
{
    // the name part of a path: from start to the end of the string (std::string::substr(start), with npos)
    CrcLowerString entryKey(const std::string &path, int start)
    {
        const std::string name = path.substr(static_cast<std::size_t>(start));
        return CrcLowerString(name.c_str());
    }

    unsigned addressOf(const void *pointer)
    {
        return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
    }

    // map lookup returning the mapped pointer or null (lower_bound + "not less" in the original = find)
    template <typename Table>
    typename Table::mapped_type lookup(const Table &table, const CrcLowerString &key)
    {
        const typename Table::const_iterator hit = table.find(key);
        return hit == table.end() ? nullptr : hit->second;
    }

    template <typename Table>
    void insertNamed(Table &table, const char *name, typename Table::mapped_type value)
    {
        table.emplace(std::piecewise_construct, std::forward_as_tuple(name), std::forward_as_tuple(value));
    }
}

// ======================================================================

CustomizationData::Directory::~Directory() = default;

// ======================================================================
// LocalDirectory

CustomizationData::LocalDirectory::LocalDirectory(CustomizationData &owner) : Directory(owner)
{
}

// the variables, then the subdirectories, are deleted through their virtual destructors
CustomizationData::LocalDirectory::~LocalDirectory()
{
    for (VariableTable::value_type &entry : m_variables)
        delete entry.second;
    for (SubdirectoryTable::value_type &entry : m_subdirectories)
        delete entry.second;
}

bool CustomizationData::LocalDirectory::resolvePathNameToDirectory(const std::string &path, int start, bool followRemote, bool createMissing,
                                                                   Directory *&holder, int &entryStart)
{
    const std::size_t from = static_cast<std::size_t>(start);
    const std::size_t slash = from < path.size() ? path.find(CustomizationData::cms_directorySeparator, from) : std::string::npos;
    if (slash == std::string::npos)
    {
        // no further separator: the entry lives here
        holder = this;
        entryStart = start;
        return true;
    }

    const std::string childName = path.substr(from, slash - from);
    const CrcLowerString childKey(childName.c_str());

    Directory *child = nullptr;
    const SubdirectoryTable::iterator found = m_subdirectories.find(childKey);
    if (found != m_subdirectories.end())
        child = found->second;
    else
    {
        if (!createMissing)
            return false;
        child = new LocalDirectory(getOwner());
        insertNamed(m_subdirectories, childName.c_str(), child);
    }

    if (child == nullptr)
    {
        Warning("resolvePathNameToDirectory(): logic failure, subdir is null");
        return false;
    }
    return child->resolvePathNameToDirectory(path, static_cast<int>(slash) + 1, followRemote, createMissing, holder, entryStart);
}

// an existing variable of that name is deleted and replaced
bool CustomizationData::LocalDirectory::addVariableTakeOwnership(const std::string &path, int nameStart, CustomizationVariable *adopted)
{
    if (adopted == nullptr)
    {
        Warning("addVariableTakeOwnership(): caller passed in NULL variable");
        return false;
    }

    const std::string name = path.substr(static_cast<std::size_t>(nameStart));
    const CrcLowerString key(name.c_str());
    const VariableTable::iterator found = m_variables.find(key);
    if (found == m_variables.end())
    {
        insertNamed(m_variables, name.c_str(), adopted);
        return true;
    }

    Warning("addVariableTakeOwnership(): variable %s already exists, replacing old value", key.getString());
    delete found->second;
    found->second = adopted;
    return true;
}

const CustomizationVariable *CustomizationData::LocalDirectory::findConstVariable(const std::string &path, int nameStart) const
{
    return lookup(m_variables, entryKey(path, nameStart));
}

CustomizationVariable *CustomizationData::LocalDirectory::findVariable(const std::string &path, int nameStart)
{
    return lookup(m_variables, entryKey(path, nameStart));
}

CustomizationData::Directory *CustomizationData::LocalDirectory::findDirectory(const std::string &path, int nameStart)
{
    return lookup(m_subdirectories, entryKey(path, nameStart));
}

// searched by value (the first entry holding that directory)
void CustomizationData::LocalDirectory::deleteDirectory(Directory *child)
{
    if (child == nullptr)
    {
        Warning("deleteDirectory(): NULL childDirectory arg");
        return;
    }

    SubdirectoryTable::iterator position = m_subdirectories.begin();
    for (; position != m_subdirectories.end(); ++position)
        if (position->second == child)
            break;

    if (position == m_subdirectories.end())
    {
        Warning("deleteDirectory(): specified directory 0x%08x is not a child of this directory", addressOf(child));
        return;
    }
    delete position->second;
    m_subdirectories.erase(position);
}

// variables of this directory first (full path = prefix + name), then each subdirectory with prefix + name + '/'.
// A null subdirectory stops the walk with a warning (both iterators use the "const" text).
namespace
{
    template <typename VariableTable, typename SubdirectoryTable, typename Visit, typename Descend>
    void walkDirectory(const void *self, VariableTable &variables, SubdirectoryTable &subdirectories, const std::string &prefix, Visit visit,
                       Descend descend)
    {
        for (auto &entry : variables)
            visit(prefix + entry.first.getString(), entry.second);

        for (auto &entry : subdirectories)
        {
            if (entry.second == nullptr)
            {
                Warning("iterateOverConstVariables(): directory 0x%08x has null child directory for [%s].", addressOf(self), entry.first.getString());
                return;
            }
            std::string childPrefix(prefix);
            childPrefix += entry.first.getString();
            childPrefix += '/';
            descend(*entry.second, childPrefix);
        }
    }
}

void CustomizationData::LocalDirectory::iterateOverConstVariables(const std::string &prefix, ConstIteratorCallback visit, void *context,
                                                                  bool followRemote) const
{
    walkDirectory(
        this, m_variables, m_subdirectories, prefix,
        [visit, context](const std::string &fullName, const CustomizationVariable *variable) { visit(fullName, variable, context); },
        [visit, context, followRemote](const Directory &child, const std::string &childPrefix) {
            child.iterateOverConstVariables(childPrefix, visit, context, followRemote);
        });
}

void CustomizationData::LocalDirectory::iterateOverVariables(const std::string &prefix, IteratorCallback visit, void *context, bool followRemote)
{
    walkDirectory(
        this, m_variables, m_subdirectories, prefix,
        [visit, context](const std::string &fullName, CustomizationVariable *variable) { visit(fullName, variable, context); },
        [visit, context, followRemote](Directory &child, const std::string &childPrefix) {
            child.iterateOverVariables(childPrefix, visit, context, followRemote);
        });
}

// replacing a directory deletes the old one; replacing it by itself is refused
void CustomizationData::LocalDirectory::replaceOrAddDirectory(const std::string &path, int nameStart, Directory *replacement)
{
    if (replacement == nullptr)
    {
        Warning("replaceOrAddDirectory(): directory arg is NULL");
        return;
    }

    const std::string name = path.substr(static_cast<std::size_t>(nameStart));
    const CrcLowerString key(name.c_str());
    const SubdirectoryTable::iterator found = m_subdirectories.find(key);
    if (found == m_subdirectories.end())
    {
        insertNamed(m_subdirectories, name.c_str(), replacement);
        return;
    }
    if (found->second == replacement)
    {
        Warning("replaceOrAddDirectory(): attempting to replace directory [%s] with self", key.getString());
        return;
    }
    delete found->second;
    found->second = replacement;
}

bool CustomizationData::LocalDirectory::linksTo(const CustomizationData &) const
{
    return false;
}

// recursively drops every mount of the given data; a subdirectory that itself is such a mount is deleted
void CustomizationData::LocalDirectory::deleteLinksTo(const CustomizationData &other)
{
    SubdirectoryTable::iterator position = m_subdirectories.begin();
    while (position != m_subdirectories.end())
    {
        const SubdirectoryTable::iterator current = position++;
        Directory *const child = current->second;
        if (child == nullptr)
            continue;
        child->deleteLinksTo(other);
        if (child->linksTo(other))
        {
            delete child;
            m_subdirectories.erase(current);
        }
    }
}

bool CustomizationData::LocalDirectory::isLocalDirectory() const
{
    return true;
}

// ======================================================================
// RemoteDirectory: a mount point; the owner (the local data) becomes a dependent of the remote data while the mount exists

CustomizationData::RemoteDirectory::RemoteDirectory(CustomizationData &remoteData, CustomizationData &localData, Directory &target)
    : Directory(localData), m_remoteData(remoteData), m_target(target)
{
    m_remoteData.addDependentCustomizationData(&getOwner());
}

CustomizationData::RemoteDirectory::~RemoteDirectory()
{
    m_remoteData.removeDependentCustomizationData(&getOwner());
}

// only when remote directories may be crossed; never creates anything on the remote side
bool CustomizationData::RemoteDirectory::resolvePathNameToDirectory(const std::string &path, int start, bool followRemote, bool,
                                                                    Directory *&holder, int &entryStart)
{
    return followRemote && m_target.resolvePathNameToDirectory(path, start, followRemote, false, holder, entryStart);
}

bool CustomizationData::RemoteDirectory::addVariableTakeOwnership(const std::string &path, int, CustomizationVariable *)
{
    Warning("addVariableTakeOwnership([%s]): operation makes no sense on RemoteDirectory instances.", path.c_str());
    return false;
}

const CustomizationVariable *CustomizationData::RemoteDirectory::findConstVariable(const std::string &path, int) const
{
    Warning("findConstVariable([%s]): operation makes no sense on RemoteDirectory instances.", path.c_str());
    return nullptr;
}

CustomizationVariable *CustomizationData::RemoteDirectory::findVariable(const std::string &path, int)
{
    Warning("findVariable([%s]): operation makes no sense on RemoteDirectory instances.\n", path.c_str());
    return nullptr;
}

CustomizationData::Directory *CustomizationData::RemoteDirectory::findDirectory(const std::string &path, int)
{
    Warning("findDirectory([%s]): operation makes no sense on RemoteDirectory instances.\n", path.c_str());
    return nullptr;
}

void CustomizationData::RemoteDirectory::deleteDirectory(Directory *)
{
    Warning("deleteDirectory(): operation makes no sense on RemoteDirectory instances.\n");
}

void CustomizationData::RemoteDirectory::iterateOverConstVariables(const std::string &prefix, ConstIteratorCallback visit, void *context,
                                                                   bool followRemote) const
{
    if (followRemote)
        static_cast<const Directory &>(m_target).iterateOverConstVariables(prefix, visit, context, followRemote);
}

void CustomizationData::RemoteDirectory::iterateOverVariables(const std::string &prefix, IteratorCallback visit, void *context,
                                                              bool followRemote)
{
    if (followRemote)
        m_target.iterateOverVariables(prefix, visit, context, followRemote);
}

// refused; the directory handed in is deleted
void CustomizationData::RemoteDirectory::replaceOrAddDirectory(const std::string &path, int, Directory *replacement)
{
    Warning("replaceOrAddDirectory([%s]): operation makes no sense on RemoteDirectory instances.\n", path.c_str());
    delete replacement;
}

bool CustomizationData::RemoteDirectory::linksTo(const CustomizationData &other) const
{
    return &other == &m_remoteData;
}

void CustomizationData::RemoteDirectory::deleteLinksTo(const CustomizationData &)
{
}

bool CustomizationData::RemoteDirectory::isLocalDirectory() const
{
    return false;
}
