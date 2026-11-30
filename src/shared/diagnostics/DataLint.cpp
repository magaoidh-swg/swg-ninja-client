// DataLint.cpp -- see DataLint.h.
#include "DataLint.h"

#include "ConfigSharedFoundation.h"
#include "ExitChain.h"
#include "Fatal.h"

#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace
{
    typedef std::vector<std::string>                                          StringList;
    typedef std::pair<std::string, std::pair<DataLint::AssetType, StringList> > WarningPair;
    typedef std::vector<WarningPair>                                          WarningList;
    typedef bool (*AssetFunction)(char const *);

    bool                       ms_installed = false;
    bool                       ms_enabled = false;
    DataLint::AssetType        ms_currentAssetType = DataLint::AT_invalid; // initial value 0xffffffff
    WarningList               *ms_warningList = nullptr;
    StringList                *ms_assetStack = nullptr;
    DataLint::StringPairList  *ms_assetList = nullptr;
    bool                       ms_serverMode = false;
    const char                 kCategorizedAssetsFile[] = "DataLint_CategorizedAssets.txt";
    const char                 kUnSupportedAssetsFile[] = "DataLint_UnSupportedAssets.txt";

    const size_t kBufferSize = 4096;

    bool contains(char const *text, char const *needle) { return std::strstr(text, needle) != nullptr; }

    DataLint::StringPairList getListFor(AssetFunction classifier)
    {
        DataLint::StringPairList result;
        if (!ms_assetList)
            return result;
        for (DataLint::StringPairList::const_iterator i = ms_assetList->begin(); i != ms_assetList->end(); ++i)
            if (classifier(i->first.c_str()))
                result.push_back(std::make_pair(i->first, i->second));
        return result;
    }

    std::string formatErrorMessage(WarningPair &warningPair, int &currentErrorCount)
    {
        std::string result;
        char formatedError[kBufferSize];
        char text[kBufferSize];

        std::snprintf(text, kBufferSize, "%s", warningPair.first.c_str());
        DataLint::fixUpSlashes(text);

        char *assetError = std::strstr(text, " : ");
        if (assetError)
            assetError += 3;

        char *lineOfCode = &text[0];
        char *seperator = std::strstr(text, " : ");
        if (seperator)
            *seperator = '\0';

        if (assetError)
        {
            // remove trailing carriage returns
            int assetErrorLength = static_cast<int>(std::strlen(assetError));
            if (assetErrorLength > 0)
            {
                char *walkPtr = assetError + (assetErrorLength - 1);
                while (assetErrorLength > 0 && *walkPtr == '\n')
                {
                    --assetErrorLength;
                    *walkPtr = '\0';
                    --walkPtr;
                }
            }
            std::snprintf(formatedError, kBufferSize, "%3d Error:        %s\n", currentErrorCount, assetError);
            result += formatedError;
        }

        if (lineOfCode)
        {
            std::snprintf(formatedError, kBufferSize, "    Line of Code: %s\n", lineOfCode);
            result += formatedError;
        }

        // the asset stack is printed innermost first
        for (StringList::const_reverse_iterator i = warningPair.second.second.rbegin(); i != warningPair.second.second.rend(); ++i)
        {
            std::string stackString(*i);
            std::snprintf(text, kBufferSize, "    Loaded From:  %s\n", stackString.c_str());
            DataLint::fixUpSlashes(text);
            std::snprintf(formatedError, kBufferSize, "%s", text);
            result += formatedError;
        }

        result += "\n";
        ++currentErrorCount;
        return result;
    }

    void writeError(FILE *fp, WarningPair &warningPair, int &currentErrorCount)
    {
        std::string formatedErrorMessage(formatErrorMessage(warningPair, currentErrorCount));
        if (fp)
            std::fprintf(fp, "%s", formatedErrorMessage.c_str());
    }

    void writeToCategorizedFile(FILE *fp, char const *title, DataLint::AssetType assetType)
    {
        DataLint::StringPairList stringPairlist(DataLint::getList(assetType));
        std::fprintf(fp, "-----------------%s (%d assets)-----------------\n", title, static_cast<int>(stringPairlist.size()));
        std::fprintf(fp, "\n");
        int count = 1;
        for (DataLint::StringPairList::const_iterator i = stringPairlist.begin(); i != stringPairlist.end(); ++i)
        {
            std::fprintf(fp, "%4d %s @ %s\n", count, i->first.c_str(), i->second.c_str());
            ++count;
        }
        std::fprintf(fp, "\n");
    }
}

void DataLint::install()
{
    ms_installed = true;
    ms_enabled = true;

    ms_warningList = new WarningList();
    ms_warningList->reserve(4096);

    ms_assetStack = new StringList();

    ms_assetList = new StringPairList();
    ms_assetList->reserve(4096);

    FoundationDebug::setThrowOnFatal(true);

    ExitChain::add(&DataLint::remove, "DataLint::remove", 0, false);
}

void DataLint::remove()
{
    ms_installed = false;
    ms_enabled = false;
    delete ms_warningList;
    ms_warningList = nullptr;
    delete ms_assetStack;
    ms_assetStack = nullptr;
    delete ms_assetList;
    ms_assetList = nullptr;
    FoundationDebug::setThrowOnFatal(false);
}

bool DataLint::isInstalled() { return ms_installed; }

bool DataLint::isEnabled() { return ms_enabled || ConfigSharedFoundation::getVerboseWarnings(); }

void DataLint::setEnabled(bool enabled) { ms_enabled = enabled; }

void DataLint::pushAsset(char const *assetPath)
{
    if (ms_assetStack)
        ms_assetStack->push_back(std::string(assetPath));
}

void DataLint::logWarning(std::string const &warning)
{
    if (ms_enabled)
        ms_warningList->push_back(std::make_pair(warning, std::make_pair(ms_currentAssetType, *ms_assetStack)));
}

void DataLint::clearAssetStack()
{
    if (ms_assetStack)
        ms_assetStack->clear();
}

void DataLint::addFilePath(char const *filePath)
{
    if (filePath == nullptr || std::strlen(filePath) == 0)
        return;
    if (ms_assetList)
    {
        char text[kBufferSize];
        std::snprintf(text, kBufferSize, "%s", filePath);
        char *seperator = std::strstr(text, " @ ");
        if (!seperator)
            return;   // retail dereferences NULL here
        char *longPath = seperator + 3;
        char *shortPath = &text[0];
        *seperator = '\0';
        ms_assetList->push_back(std::make_pair(std::string(shortPath), std::string(longPath)));
    }
}

void DataLint::removeFilePath(char const *filePath)
{
    if (!ms_assetList)
        return;
    // the original erases and then advances (skipping the element that slid into the erased slot)
    size_t i = 0;
    while (i < ms_assetList->size())
    {
        if (std::strcmp((*ms_assetList)[i].first.c_str(), filePath) == 0)
            ms_assetList->erase(ms_assetList->begin() + static_cast<std::ptrdiff_t>(i));
        ++i;
    }
}

bool DataLint::isAnAppearanceAsset(char const *text)
{
    const bool appearanceAsset = contains(text, "appearance/");
    const bool portalPropertyAsset = contains(text, ".pob");
    return appearanceAsset && !portalPropertyAsset;
}
bool DataLint::isAnArrangementDescriptorAsset(char const *text) { return contains(text, "slot/arrangement/"); }
bool DataLint::isALocalizedStringAsset(char const *text) { return contains(text, ".stf"); }
bool DataLint::isAnObjectTemplateAsset(char const *text)
{
    bool result = false;
    const bool isInTheObjectDirectory = contains(text, "object/");
    const bool isInTheAbstractDirectory = contains(text, "abstract/");
    if (isInTheObjectDirectory || isInTheAbstractDirectory)
    {
        const bool arrangementDescriptorAsset = isAnArrangementDescriptorAsset(text);
        const bool slotDescriptorAsset = isASlotDescriptorAsset(text);
        result = !arrangementDescriptorAsset && !slotDescriptorAsset;
    }
    return result;
}
bool DataLint::isAPortalPropertyAsset(char const *text) { return contains(text, ".pob"); }
bool DataLint::isAShaderTemplateAsset(char const *text) { return contains(text, "shader/"); }
bool DataLint::isASkyBoxAsset(char const *text) { return contains(text, "skybox/"); }
bool DataLint::isASlotDescriptorAsset(char const *text) { return contains(text, "slot/descriptor/"); }
bool DataLint::isASoundAsset(char const *text) { return contains(text, "sound/"); }
bool DataLint::isATerrainAsset(char const *text) { return contains(text, ".trn"); }
bool DataLint::isATextureAsset(char const *text) { return contains(text, ".dds"); }
bool DataLint::isATextureRendererTemplateAsset(char const *text) { return contains(text, ".trt"); }
bool DataLint::isAnUnSupportedAsset(char const *text)
{
    return !(isAnAppearanceAsset(text) || isAnArrangementDescriptorAsset(text) || isALocalizedStringAsset(text) || isAnObjectTemplateAsset(text) ||
             isAPortalPropertyAsset(text) || isAShaderTemplateAsset(text) || isASkyBoxAsset(text) || isASlotDescriptorAsset(text) ||
             isASoundAsset(text) || isATerrainAsset(text) || isATextureAsset(text) || isATextureRendererTemplateAsset(text));
}

DataLint::StringPairList DataLint::getList(AssetType assetType)
{
    switch (assetType)
    {
        case AT_appearance:              return getListFor(isAnAppearanceAsset);
        case AT_arrangementDescriptor:   return getListFor(isAnArrangementDescriptorAsset);
        case AT_localizedStringTable:    return getListFor(isALocalizedStringAsset);
        case AT_objectTemplate:          return getListFor(isAnObjectTemplateAsset);
        case AT_portalProperty:          return getListFor(isAPortalPropertyAsset);
        case AT_shaderTemplate:          return getListFor(isAShaderTemplateAsset);
        case AT_skyBox:                  return getListFor(isASkyBoxAsset);
        case AT_slotDescriptor:          return getListFor(isASlotDescriptorAsset);
        case AT_soundTemplate:           return getListFor(isASoundAsset);
        case AT_terrain:                 return getListFor(isATerrainAsset);
        case AT_texture:                 return getListFor(isATextureAsset);
        case AT_textureRendererTemplate: return getListFor(isATextureRendererTemplateAsset);
        case AT_unSupported:             return getListFor(isAnUnSupportedAsset);
        default:                         break;
    }
    return StringPairList();
}

void DataLint::fixUpSlashes(char *text)
{
    for (char *slashEater = text; *slashEater != '\0'; ++slashEater)
        if (*slashEater == '\\')
            *slashEater = '/';
}

void DataLint::setCurrentAssetType(AssetType assetType) { ms_currentAssetType = assetType; }

void DataLint::report()
{
    if (!ms_enabled)
        return;

    // file names depend on the mode (the mode flag is never set in the retail client: always the client names)
    const bool client = !ms_serverMode;
    const std::string dataLintErrorsAll(client ? "DataLint_Errors_All.txt" : "DataLintServer_Errors_All.txt");
    const std::string dataLintErrorsAllFatal(client ? "DataLint_Errors_All_Fatal.txt" : "DataLintServer_Errors_All_Fatal.txt");
    const std::string dataLintErrorsAllWarning(client ? "DataLint_Errors_All_Warning.txt" : "DataLintServer_Errors_All_Warning.txt");
    const std::string dataLintErrorsAllObjectTemplate(client ? "DataLint_Errors_ObjectTemplate.txt" : "DataLintServer_Errors_ObjectTemplate.txt");

    // client and server
    FILE *assetErrorFileAll = std::fopen(dataLintErrorsAll.c_str(), "wt");
    FILE *assetErrorFileAllFatal = std::fopen(dataLintErrorsAllFatal.c_str(), "wt");
    FILE *assetErrorFileAllWarning = std::fopen(dataLintErrorsAllWarning.c_str(), "wt");
    FILE *assetErrorFileObjectTemplate = std::fopen(dataLintErrorsAllObjectTemplate.c_str(), "wt");

    // client only
    FILE *assetErrorFileAppearance = nullptr;
    FILE *assetErrorFileArrangementDescriptor = nullptr;
    FILE *assetErrorFileLocalizedStringTable = nullptr;
    FILE *assetErrorFilePortalProperty = nullptr;
    FILE *assetErrorFileShaderTemplate = nullptr;
    FILE *assetErrorFileSkyBox = nullptr;
    FILE *assetErrorFileSlotDescriptor = nullptr;
    FILE *assetErrorFileSoundTemplate = nullptr;
    FILE *assetErrorFileTerrain = nullptr;
    FILE *assetErrorFileTexture = nullptr;
    FILE *assetErrorFileTextureRenderer = nullptr;
    if (client)
    {
        assetErrorFileAppearance = std::fopen("DataLint_Errors_Appearance.txt", "wt");
        assetErrorFileArrangementDescriptor = std::fopen("DataLint_Errors_ArrangementDescriptor.txt", "wt");
        assetErrorFileLocalizedStringTable = std::fopen("DataLint_Errors_LocalizedStringTable.txt", "wt");
        assetErrorFilePortalProperty = std::fopen("DataLint_Errors_PortalProperty.txt", "wt");
        assetErrorFileShaderTemplate = std::fopen("DataLint_Errors_ShaderTemplate.txt", "wt");
        assetErrorFileSkyBox = std::fopen("DataLint_Errors_SkyBox.txt", "wt");
        assetErrorFileSlotDescriptor = std::fopen("DataLint_Errors_SlotDescriptor.txt", "wt");
        assetErrorFileSoundTemplate = std::fopen("DataLint_Errors_SoundTemplate.txt", "wt");
        assetErrorFileTerrain = std::fopen("DataLint_Errors_Terrain.txt", "wt");
        assetErrorFileTexture = std::fopen("DataLint_Errors_Texture.txt", "wt");
        assetErrorFileTextureRenderer = std::fopen("DataLint_Errors_TextureRenderer.txt", "wt");
    }

    // running error numbers (they all start at 1)
    int totalErrorCountAll = 1;
    int totalErrorCountAllFatal = 1;
    int totalErrorCountAllWarning = 1;
    int totalErrorCountAppearance = 1;
    int totalErrorCountArrangementDescriptor = 1;
    int totalErrorCountLocalizedStringTable = 1;
    int totalErrorCountObjectTemplate = 1;
    int totalErrorCountPortalProperty = 1;
    int totalErrorCountShaderTemplate = 1;
    int totalErrorCountSkyBox = 1;
    int totalErrorCountSlotDescriptor = 1;
    int totalErrorCountSoundTemplate = 1;
    int totalErrorCountTerrain = 1;
    int totalErrorCountTexture = 1;
    int totalErrorCountTextureRenderer = 1;

    std::set<std::string> duplicateStringSet;

    if (assetErrorFileAll)
    {
        for (WarningList::iterator warningListIter = ms_warningList->begin(); warningListIter != ms_warningList->end(); ++warningListIter)
        {
            // a warning is a duplicate when message + the whole asset stack were already seen
            std::string duplicateString(warningListIter->first);
            for (StringList::const_iterator stringStackIter = warningListIter->second.second.begin(); stringStackIter != warningListIter->second.second.end(); ++stringStackIter)
                duplicateString += *stringStackIter;

            if (duplicateStringSet.find(duplicateString) != duplicateStringSet.end())
                continue;
            duplicateStringSet.insert(duplicateString);

            switch (warningListIter->second.first)
            {
                case AT_appearance:
                    if (client) writeError(assetErrorFileAppearance, *warningListIter, totalErrorCountAppearance);
                    break;
                case AT_arrangementDescriptor:
                    if (client) writeError(assetErrorFileArrangementDescriptor, *warningListIter, totalErrorCountArrangementDescriptor);
                    break;
                case AT_localizedStringTable:
                    if (client) writeError(assetErrorFileLocalizedStringTable, *warningListIter, totalErrorCountLocalizedStringTable);
                    break;
                case AT_objectTemplate:
                    writeError(assetErrorFileObjectTemplate, *warningListIter, totalErrorCountObjectTemplate);
                    break;
                case AT_portalProperty:
                    if (client) writeError(assetErrorFilePortalProperty, *warningListIter, totalErrorCountPortalProperty);
                    break;
                case AT_shaderTemplate:
                    if (client) writeError(assetErrorFileShaderTemplate, *warningListIter, totalErrorCountShaderTemplate);
                    break;
                case AT_skyBox:
                    if (client) writeError(assetErrorFileSkyBox, *warningListIter, totalErrorCountSkyBox);
                    break;
                case AT_slotDescriptor:
                    if (client) writeError(assetErrorFileSlotDescriptor, *warningListIter, totalErrorCountSlotDescriptor);
                    break;
                case AT_soundTemplate:
                    if (client) writeError(assetErrorFileSoundTemplate, *warningListIter, totalErrorCountSoundTemplate);
                    break;
                case AT_terrain:
                    if (client) writeError(assetErrorFileTerrain, *warningListIter, totalErrorCountTerrain);
                    break;
                case AT_texture:
                    if (client) writeError(assetErrorFileTexture, *warningListIter, totalErrorCountTexture);
                    break;
                case AT_textureRendererTemplate:
                    if (client) writeError(assetErrorFileTextureRenderer, *warningListIter, totalErrorCountTextureRenderer);
                    break;
                default:
                    break;
            }

            // every error goes to the master file
            writeError(assetErrorFileAll, *warningListIter, totalErrorCountAll);

            if (std::strstr(warningListIter->first.c_str(), "FATAL:"))
                writeError(assetErrorFileAllFatal, *warningListIter, totalErrorCountAllFatal);
            if (std::strstr(warningListIter->first.c_str(), "WARNING:"))
                writeError(assetErrorFileAllWarning, *warningListIter, totalErrorCountAllWarning);
        }

        if (assetErrorFileAll) std::fclose(assetErrorFileAll);
        if (assetErrorFileAllFatal) std::fclose(assetErrorFileAllFatal);
        if (assetErrorFileAllWarning) std::fclose(assetErrorFileAllWarning);
        if (assetErrorFileObjectTemplate) std::fclose(assetErrorFileObjectTemplate);
        if (client)
        {
            if (assetErrorFileAppearance) std::fclose(assetErrorFileAppearance);
            if (assetErrorFileArrangementDescriptor) std::fclose(assetErrorFileArrangementDescriptor);
            if (assetErrorFileLocalizedStringTable) std::fclose(assetErrorFileLocalizedStringTable);
            if (assetErrorFilePortalProperty) std::fclose(assetErrorFilePortalProperty);
            if (assetErrorFileShaderTemplate) std::fclose(assetErrorFileShaderTemplate);
            if (assetErrorFileSkyBox) std::fclose(assetErrorFileSkyBox);
            if (assetErrorFileSlotDescriptor) std::fclose(assetErrorFileSlotDescriptor);
            if (assetErrorFileSoundTemplate) std::fclose(assetErrorFileSoundTemplate);
            if (assetErrorFileTerrain) std::fclose(assetErrorFileTerrain);
            if (assetErrorFileTexture) std::fclose(assetErrorFileTexture);
            if (assetErrorFileTextureRenderer) std::fclose(assetErrorFileTextureRenderer);
        }
    }

    // unsupported assets
    FILE *fp = std::fopen(kUnSupportedAssetsFile, "wt");
    if (fp)
    {
        StringPairList unSupportedStringPairList(getList(AT_unSupported));
        int count = 1;
        for (StringPairList::const_iterator i = unSupportedStringPairList.begin(); i != unSupportedStringPairList.end(); ++i)
        {
            std::fprintf(fp, "%3d %s @ %s\n", count, i->first.c_str(), i->second.c_str());
            ++count;
        }
        std::fclose(fp);
    }

    // categorised assets
    fp = std::fopen(kCategorizedAssetsFile, "wt");
    if (fp)
    {
        std::fprintf(fp, "This file contains a categorized listing of the linted assets in the game. The categories are as follows:\n");
        std::fprintf(fp, "\n");
        std::fprintf(fp, "1.  Appearances                (%5d)\n", static_cast<int>(getList(AT_appearance).size()));
        std::fprintf(fp, "2.  Arrangement Descriptors    (%5d)\n", static_cast<int>(getList(AT_arrangementDescriptor).size()));
        std::fprintf(fp, "3.  Localized String Tables    (%5d)\n", static_cast<int>(getList(AT_localizedStringTable).size()));
        std::fprintf(fp, "4.  Object Templates           (%5d)\n", static_cast<int>(getList(AT_objectTemplate).size()));
        std::fprintf(fp, "5.  Portal Properties          (%5d)\n", static_cast<int>(getList(AT_portalProperty).size()));
        std::fprintf(fp, "6.  Shader Templates           (%5d)\n", static_cast<int>(getList(AT_shaderTemplate).size()));
        std::fprintf(fp, "7.  SkyBoxes                   (%5d)\n", static_cast<int>(getList(AT_skyBox).size()));
        std::fprintf(fp, "8.  Slot Descriptors           (%5d)\n", static_cast<int>(getList(AT_slotDescriptor).size()));
        std::fprintf(fp, "9.  Sound Templates            (%5d)\n", static_cast<int>(getList(AT_soundTemplate).size()));
        std::fprintf(fp, "10. Terrain                    (%5d)\n", static_cast<int>(getList(AT_terrain).size()));
        std::fprintf(fp, "11. Textures                   (%5d)\n", static_cast<int>(getList(AT_texture).size()));
        std::fprintf(fp, "12. Texture Renderer Templates (%5d)\n", static_cast<int>(getList(AT_textureRendererTemplate).size()));
        std::fprintf(fp, "--------------------------------------\n");
        std::fprintf(fp, "13. Total Linted Assets        (%5d)\n", static_cast<int>(ms_assetList->size() - getList(AT_unSupported).size()));
        std::fprintf(fp, "\n");

        writeToCategorizedFile(fp, "Appearances", AT_appearance);
        writeToCategorizedFile(fp, "Arrangement Descriptors", AT_arrangementDescriptor);
        writeToCategorizedFile(fp, "Localized String Tables", AT_localizedStringTable);
        writeToCategorizedFile(fp, "Object Templates", AT_objectTemplate);
        writeToCategorizedFile(fp, "Portal Properties", AT_portalProperty);
        writeToCategorizedFile(fp, "Shader Templates", AT_shaderTemplate);
        writeToCategorizedFile(fp, "SkyBoxes", AT_skyBox);
        writeToCategorizedFile(fp, "Slot Descriptors", AT_slotDescriptor);
        writeToCategorizedFile(fp, "Sound Templates", AT_soundTemplate);
        writeToCategorizedFile(fp, "Terrain", AT_terrain);
        writeToCategorizedFile(fp, "Textures", AT_texture);
        writeToCategorizedFile(fp, "Texture Renderer Templates", AT_textureRendererTemplate);
        std::fclose(fp);
    }
}

void DataLint::setServerMode(bool serverMode) { ms_serverMode = serverMode; }
size_t DataLint::getNumberOfWarnings() { return ms_warningList ? ms_warningList->size() : 0; }
size_t DataLint::getAssetStackDepth() { return ms_assetStack ? ms_assetStack->size() : 0; }
size_t DataLint::getNumberOfAssets() { return ms_assetList ? ms_assetList->size() : 0; }
