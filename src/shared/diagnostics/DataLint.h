// DataLint.h -- sharedDebug DataLint: collects warnings raised while loading data assets and writes categorised report files.
#ifndef SWG_DIAGNOSTICS_DATALINT_H
#define SWG_DIAGNOSTICS_DATALINT_H

#include <string>
#include <utility>
#include <vector>

class DataLint
{
public:
    typedef std::vector<std::pair<std::string, std::string> > StringPairList;

    enum AssetType
    {
        AT_appearance,
        AT_arrangementDescriptor,
        AT_localizedStringTable,
        AT_objectTemplate,
        AT_portalProperty,
        AT_shaderTemplate,
        AT_skyBox,
        AT_slotDescriptor,
        AT_soundTemplate,
        AT_terrain,
        AT_texture,
        AT_textureRendererTemplate,
        AT_unSupported,
        AT_count,
        AT_invalid = -1
    };

    static void install();
    static void remove();
    static bool isInstalled();

    static void addFilePath(char const *filePath);           // "short path @ long path"
    static void removeFilePath(char const *filePath);

    static bool isEnabled();
    static void setEnabled(bool enabled);

    static void clearAssetStack();
    static void logWarning(std::string const &warning);
    static void pushAsset(char const *assetPath);

    static void report();

    static StringPairList getList(AssetType assetType);
    static void setCurrentAssetType(AssetType assetType);

    // asset classifiers (namespace-private in the original)
    static bool isAnAppearanceAsset(char const *text);              // "appearance/" && !".pob"
    static bool isAnArrangementDescriptorAsset(char const *text);   // "slot/arrangement/"
    static bool isALocalizedStringAsset(char const *text);          // ".stf"
    static bool isAnObjectTemplateAsset(char const *text);          // ("object/" || "abstract/") && !arrangement && !slotDescriptor
    static bool isAPortalPropertyAsset(char const *text);           // ".pob"
    static bool isAShaderTemplateAsset(char const *text);           // "shader/"
    static bool isASkyBoxAsset(char const *text);                   // "skybox/"
    static bool isASlotDescriptorAsset(char const *text);           // "slot/descriptor/"
    static bool isASoundAsset(char const *text);                    // "sound/"
    static bool isATerrainAsset(char const *text);                  // ".trn"
    static bool isATextureAsset(char const *text);                  // ".dds"
    static bool isATextureRendererTemplateAsset(char const *text);  // ".trt"
    static bool isAnUnSupportedAsset(char const *text);             // none of the above

    static void fixUpSlashes(char *text);

    // not in the original
    static void setServerMode(bool serverMode);                     // the original never writes the mode flag
    static size_t getNumberOfWarnings();
    static size_t getAssetStackDepth();
    static size_t getNumberOfAssets();
};

#endif
