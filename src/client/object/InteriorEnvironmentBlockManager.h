// InteriorEnvironmentBlockManager.h -- the interior environment blocks of datatables/interior/interior.iff, looked up by building (pob short name) and cell name.
//
//
// Lookup order of getEnvironmentBlock: "<pob>_<cell>", then "<pob>_default", then "default_default", then the built-in "_default" block.  The keys are looked up
// with TemporaryCrcString(buffer, false), i.e. NOT normalised, while the stored names are normalised (lower case): names in the table must already be lower case.
#ifndef SWG_CLIENT_OBJECT_INTERIORENVIRONMENTBLOCKMANAGER_H
#define SWG_CLIENT_OBJECT_INTERIORENVIRONMENTBLOCKMANAGER_H

class InteriorEnvironmentBlock;

class InteriorEnvironmentBlockManager
{
public:
    // the 13 columns of interior.iff
    enum Column
    {
        CD_pobShortName,
        CD_cellName,
        CD_dayAmbientSoundTemplateName,
        CD_nightAmbientSoundTemplateName,
        CD_firstMusicSoundTemplateName,
        CD_surfaceType,
        CD_fogEnabled,
        CD_fogDensity,
        CD_fogColorR,
        CD_fogColorG,
        CD_fogColorB,
        CD_environmentTextureName,
        CD_roomType
    };

    static void install();
    static void remove();
    static bool isInstalled();

    static const InteriorEnvironmentBlock *getEnvironmentBlock(const char *pobShortName, const char *cellName);
    static const InteriorEnvironmentBlock *getDefaultEnvironmentBlock();

    // load is private in the original (called by install only); public here so that a test can load a synthetic table into an installed manager
    static void load(const char *fileName);
    static int getNumberOfBlocks();                         // size of the block map (test / diagnostics)

private:
    InteriorEnvironmentBlockManager();
};

#endif
