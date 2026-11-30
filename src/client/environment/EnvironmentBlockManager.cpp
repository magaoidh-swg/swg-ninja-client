// EnvironmentBlockManager.cpp -- see EnvironmentBlockManager.h.
#include "EnvironmentBlockManager.h"

#include "DataTable.h"
#include "EnvironmentBlock.h"
#include "Iff.h"
#include "IffSource.h"

namespace
{
    enum ColumnData
    {
        CD_name,
        CD_weatherIndex,
        CD_gradientSkyTextureName,
        CD_cloudLayerBottomShaderTemplateName,
        CD_cloudLayerBottomShaderSize,
        CD_cloudLayerBottomSpeed,
        CD_cloudLayerTopShaderTemplateName,
        CD_cloudLayerTopShaderSize,
        CD_cloudLayerTopSpeed,
        CD_colorRampFileName,
        CD_shadowsEnabled,
        CD_fogEnabled,
        CD_minimumFogDensity,
        CD_maximumFogDensity,
        CD_cameraAppearanceTemplateName,
        CD_dayEnvironmentTextureName,
        CD_nightEnvironmentTextureName,
        CD_day1AmbientSoundTemplateName,
        CD_day2AmbientSoundTemplateName,
        CD_night1AmbientSoundTemplateName,
        CD_night2AmbientSoundTemplateName,
        CD_firstMusicSoundTemplateName,
        CD_sunriseMusicSoundTemplateName,
        CD_sunsetMusicSoundTemplateName,
        CD_windSpeedScale
    };
}

EnvironmentBlockManager::EnvironmentBlockManager(const EnvironmentFamilyLookup *environmentGroup, const char *fileName) :
    m_environmentBlockMap(new EnvironmentBlockMap),
    m_defaultEnvironmentBlock(new EnvironmentBlock())
{
    load(environmentGroup, fileName);

    EnvironmentBlockData data;
    data.m_name = "_default";
    m_defaultEnvironmentBlock->setData(data);
}

EnvironmentBlockManager::~EnvironmentBlockManager()
{
    for (EnvironmentBlockMap::iterator i = m_environmentBlockMap->begin(); i != m_environmentBlockMap->end(); ++i)
        delete i->second;
    delete m_environmentBlockMap;
    delete m_defaultEnvironmentBlock;
}

int EnvironmentBlockManager::getNumberOfBlocks() const
{
    return static_cast<int>(m_environmentBlockMap->size());
}

// an unknown weather index falls back to weather 0 of the same family, then to the default block
const EnvironmentBlock *EnvironmentBlockManager::getEnvironmentBlock(int familyId, int weatherIndex) const
{
    for (;;)
    {
        const int key = familyId << 16 | weatherIndex;
        EnvironmentBlockMap::const_iterator i = m_environmentBlockMap->find(key);
        if (i != m_environmentBlockMap->end())
            return i->second;
        if (weatherIndex == 0)
            return m_defaultEnvironmentBlock;
        weatherIndex = 0;
    }
}

void EnvironmentBlockManager::load(const EnvironmentFamilyLookup *environmentGroup, const char *fileName)
{
    Iff iff;
    if (!IffSource::open(fileName, iff, true))
        return;

    DataTable dataTable;
    dataTable.load(iff);

    const int numberOfRows = dataTable.getNumRows();
    for (int row = 0; row < numberOfRows; ++row)
    {
        EnvironmentBlockData data;
        data.m_name = dataTable.getStringValue(CD_name, row).c_str();
        data.m_weatherIndex = dataTable.getIntValue(CD_weatherIndex, row);
        data.m_gradientSkyTextureName = dataTable.getStringValue(CD_gradientSkyTextureName, row).c_str();
        data.m_cloudLayerBottomShaderTemplateName = dataTable.getStringValue(CD_cloudLayerBottomShaderTemplateName, row).c_str();
        data.m_cloudLayerBottomShaderSize = dataTable.getFloatValue(CD_cloudLayerBottomShaderSize, row);
        data.m_cloudLayerBottomSpeed = dataTable.getFloatValue(CD_cloudLayerBottomSpeed, row);
        data.m_cloudLayerTopShaderTemplateName = dataTable.getStringValue(CD_cloudLayerTopShaderTemplateName, row).c_str();
        data.m_cloudLayerTopShaderSize = dataTable.getFloatValue(CD_cloudLayerTopShaderSize, row);
        data.m_cloudLayerTopSpeed = dataTable.getFloatValue(CD_cloudLayerTopSpeed, row);
        data.m_colorRampFileName = dataTable.getStringValue(CD_colorRampFileName, row).c_str();
        data.m_shadowsEnabled = dataTable.getIntValue(CD_shadowsEnabled, row) != 0;
        data.m_fogEnabled = dataTable.getIntValue(CD_fogEnabled, row) != 0;
        data.m_minimumFogDensity = dataTable.getFloatValue(CD_minimumFogDensity, row);
        data.m_maximumFogDensity = dataTable.getFloatValue(CD_maximumFogDensity, row);
        data.m_cameraAppearanceTemplateName = dataTable.getStringValue(CD_cameraAppearanceTemplateName, row).c_str();
        data.m_dayEnvironmentTextureName = dataTable.getStringValue(CD_dayEnvironmentTextureName, row).c_str();
        data.m_nightEnvironmentTextureName = dataTable.getStringValue(CD_nightEnvironmentTextureName, row).c_str();
        data.m_day1AmbientSoundTemplateName = dataTable.getStringValue(CD_day1AmbientSoundTemplateName, row).c_str();
        data.m_day2AmbientSoundTemplateName = dataTable.getStringValue(CD_day2AmbientSoundTemplateName, row).c_str();
        data.m_night1AmbientSoundTemplateName = dataTable.getStringValue(CD_night1AmbientSoundTemplateName, row).c_str();
        data.m_night2AmbientSoundTemplateName = dataTable.getStringValue(CD_night2AmbientSoundTemplateName, row).c_str();
        data.m_firstMusicSoundTemplateName = dataTable.getStringValue(CD_firstMusicSoundTemplateName, row).c_str();
        data.m_sunriseMusicSoundTemplateName = dataTable.getStringValue(CD_sunriseMusicSoundTemplateName, row).c_str();
        data.m_sunsetMusicSoundTemplateName = dataTable.getStringValue(CD_sunsetMusicSoundTemplateName, row).c_str();
        data.m_windSpeedScale = dataTable.getFloatValue(CD_windSpeedScale, row);

        if (environmentGroup->hasFamily(data.m_name))
        {
            data.m_familyId = environmentGroup->getFamilyId(data.m_name);
            const int key = data.m_familyId << 16 | data.m_weatherIndex;

            EnvironmentBlock *const environmentBlock = new EnvironmentBlock();
            environmentBlock->setData(data);
            if (!m_environmentBlockMap->insert(EnvironmentBlockMap::value_type(key, environmentBlock)).second)
                delete environmentBlock;
        }
    }
}
