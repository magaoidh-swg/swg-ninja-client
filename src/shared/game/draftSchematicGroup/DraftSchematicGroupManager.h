// DraftSchematicGroupManager.h -- the schematic groups of the crafting UI ("schematic_group" datatable): group name -> draft schematics.
//
#ifndef SWG_SHARED_GAME_DRAFTSCHEMATICGROUP_DRAFTSCHEMATICGROUPMANAGER_H
#define SWG_SHARED_GAME_DRAFTSCHEMATICGROUP_DRAFTSCHEMATICGROUPMANAGER_H

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class DraftSchematicGroupManager
{
public:
    typedef std::vector<std::string> StringVector;
    typedef std::vector<std::pair<uint32_t, uint32_t> > SchematicVector;

    static void getGroups(StringVector &sv);
    static bool getSchematicsForGroup(const std::string &group, SchematicVector &sv);

    // Reconstruction support (the original has no remove): forgets the loaded groups so the table is read again by the next call.
    static void resetForTesting();
    static bool isInstalledForTesting();
};

#endif
