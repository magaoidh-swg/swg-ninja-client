// EnvironmentBlockManager.h -- the (familyId, weatherIndex) -> EnvironmentBlock table of one terrain, loaded from datatables/environment/<terrain>.iff.
//
#ifndef SWG_CLIENT_ENVIRONMENT_ENVIRONMENTBLOCKMANAGER_H
#define SWG_CLIENT_ENVIRONMENT_ENVIRONMENTBLOCKMANAGER_H

#include <map>

class EnvironmentBlock;

// the two EnvironmentGroup (sharedTerrain TerrainGenerator +0x30) queries the manager needs
class EnvironmentFamilyLookup
{
public:
    virtual ~EnvironmentFamilyLookup() {}
    virtual bool hasFamily(const char *familyName) const = 0;
    virtual int getFamilyId(const char *familyName) const = 0;
};

class EnvironmentBlockManager
{
public:
    EnvironmentBlockManager(const EnvironmentFamilyLookup *environmentGroup, const char *fileName);
    virtual ~EnvironmentBlockManager();

    const EnvironmentBlock *getEnvironmentBlock(int familyId, int weatherIndex) const;
    const EnvironmentBlock *getDefaultEnvironmentBlock() const { return m_defaultEnvironmentBlock; }

    // number of blocks loaded from the table (test support)
    int getNumberOfBlocks() const;

private:
    void load(const EnvironmentFamilyLookup *environmentGroup, const char *fileName);

    EnvironmentBlockManager(const EnvironmentBlockManager &);
    EnvironmentBlockManager &operator=(const EnvironmentBlockManager &);

    typedef std::map<int, EnvironmentBlock *> EnvironmentBlockMap;
    EnvironmentBlockMap *m_environmentBlockMap;                     // +4
    EnvironmentBlock *m_defaultEnvironmentBlock;                    // +8
};

#endif
