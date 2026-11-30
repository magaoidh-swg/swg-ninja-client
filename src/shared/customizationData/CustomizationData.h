// CustomizationData.h -- per-object tree of named CustomizationVariables, with mountable remote directories.
//
#ifndef SWG_SHARED_CUSTOMIZATIONDATA_CUSTOMIZATIONDATA_H
#define SWG_SHARED_CUSTOMIZATIONDATA_CUSTOMIZATIONDATA_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

class CustomizationVariable;
class Object;

class CustomizationData
{
public:
    class Directory;
    class LocalDirectory;
    class RemoteDirectory;
    friend class RemoteDirectory;

    typedef void (*ModificationCallback)(const CustomizationData &customizationData, const void *context);
    typedef void (*ConstIteratorCallback)(const std::string &fullVariablePathName, const CustomizationVariable *customizationVariable, void *context);
    typedef void (*IteratorCallback)(const std::string &fullVariablePathName, CustomizationVariable *customizationVariable, void *context);
    typedef std::vector<uint8_t> ByteVector;

    // The original forwards customization-data-loss reports to sharedLog (channel "customization-data-loss").
    // This library sends them to this hook instead (default: dropped).
    typedef void (*LogFunction)(const char *channel, const char *message);
    static void setLogFunction(LogFunction function);

    static void install();
    static bool isInstalled() { return ms_installed; }
    static void remove();

    static int         parseSeparatedHexInt(const std::string &data, int startPosition, int &endPosition);
    static std::string parseSeparatedString(const std::string &data, int startPosition, int &endPosition);
    static std::string makeSelectDumpFormat(char const *source);

    explicit CustomizationData(Object &owner);

    void addVariableTakeOwnership(const std::string &fullVariablePathName, CustomizationVariable *variable);

    const CustomizationVariable *findConstVariable(const std::string &fullVariablePathName) const;
    CustomizationVariable       *findVariable(const std::string &fullVariablePathName);

    void iterateOverConstVariables(ConstIteratorCallback callback, void *context, bool includeRemoteVariables = true) const;
    void iterateOverVariables(IteratorCallback callback, void *context, bool includeRemoteVariables = true);

    // This build has no nonExistentLeafDirectoryOk parameter: a missing remote directory always warns "designer bug: ...".
    bool mountRemoteCustomizationData(CustomizationData &customizationDataToAttach, const std::string &remoteDirectory, const std::string &localDirectory);
    bool dismountRemoteCustomizationData(const std::string &localDirectoryPathName);

    const CustomizationData *getDirectoryOwner(const std::string &directory) const;

    std::string writeLocalDataToString() const;
    void        loadLocalDataFromString(const std::string &stringData);

    void registerModificationListener(ModificationCallback modificationCallback, const void *context);
    void deregisterModificationListener(ModificationCallback modificationCallback, const void *context);
    void signalModified() const;

    void fetch() const { ++m_referenceCount; }
    void release() const;
    int  getReferenceCount() const { return m_referenceCount; }

    Object       &getOwnerObject() { return m_owner; }
    const Object &getOwnerObject() const { return m_owner; }

    void alterLocalVariables();

    // saveToByteVector / restoreFromByteVector are private in the original (CustomizationData is a friend-less class); the recon exposes them for the
    // differential tests (the byte format is the persisted database format).
    void saveToByteVector(ByteVector &data, bool persistRemoteData = false) const;
    bool restoreFromByteVector(ByteVector const &data);

    static const char cms_directorySeparator;     // '/'
    static const char cms_stringFieldSeparator;   // '#'

private:
    struct ModificationCallbackData
    {
        ModificationCallback m_callback;   // +0
        const void          *m_context;    // +4
        bool operator==(const ModificationCallbackData &rhs) const { return rhs.m_callback == m_callback && rhs.m_context == m_context; }
    };
    typedef std::map<CustomizationData *, int> CustomizationDataIntMap;
    typedef std::vector<ModificationCallbackData> ModificationCallbackDataVector;

    ~CustomizationData();                                                                           // destroyed through release

    const Directory *findConstDirectoryFromPathName(const std::string &variablePathName, bool traverseRemoteDirectories, int &directoryEntryStartIndex) const;
    Directory       *findDirectoryFromPathName(const std::string &variablePathName, bool traverseRemoteDirectories, bool createLocalMissingDirectories, int &directoryEntryStartIndex);

    void addDependentCustomizationData(CustomizationData *customizationData);
    void removeDependentCustomizationData(CustomizationData *customizationData);
    void notifyPendingRemoteDestruction(const CustomizationData *customizationData);

    bool restoreFromByteVector_1(ByteVector const &data);

    CustomizationData();
    CustomizationData(const CustomizationData &);
    CustomizationData &operator=(const CustomizationData &);

    static bool ms_installed;

    mutable int                     m_referenceCount;                // +0
    Object                         &m_owner;                         // +4
    Directory                      *m_rootDirectory;                 // +8
    CustomizationDataIntMap        *m_dependentCustomizationDataMap; // +0xc
    ModificationCallbackDataVector *m_modificationCallbacks;         // +0x10
};

#endif
