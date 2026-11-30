// CustomizationDataDirectory.h -- the directory nodes of a CustomizationData tree.
//
// A LocalDirectory owns named variables and named subdirectories; a RemoteDirectory is a mount point that forwards lookups into a
// directory of another object's CustomizationData (e.g. a rider's view of its mount, "/shared_owner/").  Names are CrcLowerString
// keys, so the maps are ordered by CRC first and by text second, as in the original.
//
#ifndef SWG_SHARED_CUSTOMIZATIONDATA_CUSTOMIZATIONDATADIRECTORY_H
#define SWG_SHARED_CUSTOMIZATIONDATA_CUSTOMIZATIONDATADIRECTORY_H

#include "CrcStrings.h"
#include "CustomizationData.h"

#include <map>
#include <string>

class CustomizationData::Directory
{
public:
    Directory() = delete;
    Directory(const Directory &) = delete;
    Directory &operator=(const Directory &) = delete;
    virtual ~Directory();

    // Walks the directory part of path (from index start; '/' separated) and reports the directory that holds the last entry and
    // where that entry's name starts.  Remote directories are only crossed when followRemote is set; missing local directories are
    // created when createMissing is set.
    virtual bool resolvePathNameToDirectory(const std::string &path, int start, bool followRemote, bool createMissing, Directory *&holder,
                                            int &entryStart) = 0;

    // entries named by path from index nameStart to the end
    virtual bool addVariableTakeOwnership(const std::string &path, int nameStart, CustomizationVariable *adopted) = 0;
    virtual const CustomizationVariable *findConstVariable(const std::string &path, int nameStart) const = 0;
    virtual CustomizationVariable *findVariable(const std::string &path, int nameStart) = 0;
    virtual Directory *findDirectory(const std::string &path, int nameStart) = 0;
    virtual void deleteDirectory(Directory *child) = 0;

    // visits every variable below; prefix is the path of this directory, ending in '/'
    virtual void iterateOverConstVariables(const std::string &prefix, ConstIteratorCallback visit, void *context, bool followRemote) const = 0;
    virtual void iterateOverVariables(const std::string &prefix, IteratorCallback visit, void *context, bool followRemote) = 0;

    virtual void replaceOrAddDirectory(const std::string &path, int nameStart, Directory *replacement) = 0;
    virtual bool linksTo(const CustomizationData &other) const = 0;
    virtual void deleteLinksTo(const CustomizationData &other) = 0;
    virtual bool isLocalDirectory() const = 0;

    CustomizationData &getOwner() { return m_owner; }
    const CustomizationData &getOwner() const { return m_owner; }

protected:
    explicit Directory(CustomizationData &owner) : m_owner(owner) {}

private:
    CustomizationData &m_owner;
};

class CustomizationData::LocalDirectory : public CustomizationData::Directory
{
public:
    explicit LocalDirectory(CustomizationData &owner);
    ~LocalDirectory() override;

    bool resolvePathNameToDirectory(const std::string &path, int start, bool followRemote, bool createMissing, Directory *&holder,
                                    int &entryStart) override;
    bool addVariableTakeOwnership(const std::string &path, int nameStart, CustomizationVariable *adopted) override;
    const CustomizationVariable *findConstVariable(const std::string &path, int nameStart) const override;
    CustomizationVariable *findVariable(const std::string &path, int nameStart) override;
    Directory *findDirectory(const std::string &path, int nameStart) override;
    void deleteDirectory(Directory *child) override;
    void iterateOverConstVariables(const std::string &prefix, ConstIteratorCallback visit, void *context, bool followRemote) const override;
    void iterateOverVariables(const std::string &prefix, IteratorCallback visit, void *context, bool followRemote) override;
    void replaceOrAddDirectory(const std::string &path, int nameStart, Directory *replacement) override;
    bool linksTo(const CustomizationData &other) const override;
    void deleteLinksTo(const CustomizationData &other) override;
    bool isLocalDirectory() const override;

private:
    using VariableTable = std::map<CrcLowerString, CustomizationVariable *>;
    using SubdirectoryTable = std::map<CrcLowerString, Directory *>;

    VariableTable m_variables;          // +8
    SubdirectoryTable m_subdirectories;   // +0x14
};

class CustomizationData::RemoteDirectory : public CustomizationData::Directory
{
public:
    RemoteDirectory(CustomizationData &remoteData, CustomizationData &localData, Directory &target);
    ~RemoteDirectory() override;

    bool resolvePathNameToDirectory(const std::string &path, int start, bool followRemote, bool createMissing, Directory *&holder,
                                    int &entryStart) override;
    bool addVariableTakeOwnership(const std::string &path, int nameStart, CustomizationVariable *adopted) override;
    const CustomizationVariable *findConstVariable(const std::string &path, int nameStart) const override;
    CustomizationVariable *findVariable(const std::string &path, int nameStart) override;
    Directory *findDirectory(const std::string &path, int nameStart) override;
    void deleteDirectory(Directory *child) override;
    void iterateOverConstVariables(const std::string &prefix, ConstIteratorCallback visit, void *context, bool followRemote) const override;
    void iterateOverVariables(const std::string &prefix, IteratorCallback visit, void *context, bool followRemote) override;
    void replaceOrAddDirectory(const std::string &path, int nameStart, Directory *replacement) override;
    bool linksTo(const CustomizationData &other) const override;
    void deleteLinksTo(const CustomizationData &other) override;
    bool isLocalDirectory() const override;

private:
    CustomizationData &m_remoteData;   // +8
    Directory &m_target;               // +0xc
};

#endif
