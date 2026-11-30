// AssetCustomizationManager.h -- table of the customization variables each asset (appearance / shader / ...) declares.
//
#ifndef SWG_SHARED_GAME_CUSTOMIZATION_ASSETCUSTOMIZATIONMANAGER_H
#define SWG_SHARED_GAME_CUSTOMIZATION_ASSETCUSTOMIZATIONMANAGER_H

class CrcString;
class CustomizationData;
class Iff;

class AssetCustomizationManager
{
public:
    static void install(char const *filename);
    static void remove();
    static bool isInstalled();

    // Adds one customization variable to `customizationData` for every variable the asset (and, recursively, the assets it links to) declares and that is
    // not present yet.  Returns the number of variables added; 0 when the asset is unknown.
    static int addCustomizationVariablesForAsset(CrcString const &assetName, CustomizationData &customizationData, bool skipSharedOwnerVariables);

    // exposed for the tests
    static void load(Iff &iff);
    static int  lookupAssetId(CrcString const &assetName);
    static int  getAssetCount();                                            // number of CIDX entries
};

#endif
