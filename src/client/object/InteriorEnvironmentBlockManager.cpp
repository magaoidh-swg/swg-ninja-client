// InteriorEnvironmentBlockManager.cpp -- InteriorEnvironmentBlockManager; see InteriorEnvironmentBlockManager.h.
// The original's own map / set instantiations are replaced by the std types.
#include "InteriorEnvironmentBlockManager.h"

#include "Colors.h"
#include "CrcStrings.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "Iff.h"
#include "IffSource.h"
#include "InteriorEnvironmentBlock.h"
#include "LessPointerComparator.h"

#include <cstdio>
#include <map>
#include <set>
#include <string>

namespace
{
    typedef std::map<const CrcString *, InteriorEnvironmentBlock *, LessPointerComparator> EnvironmentBlockMap;

    bool s_installed = false;
    EnvironmentBlockMap *s_environmentBlockMap = nullptr;
    InteriorEnvironmentBlock *s_defaultEnvironmentBlock = nullptr;
    std::set<std::string> *s_warningSet = nullptr;
    bool s_defaultDefaultWarning = false;

    // snprintf(buffer, 256, ...) of the original is _snprintf: the buffer is not terminated when the text does not fit; keep it terminated
    void formatName(char (&buffer)[256], const char *pobShortName, const char *cellName)
    {
        std::snprintf(buffer, sizeof(buffer), "%s_%s", pobShortName, cellName);
        buffer[sizeof(buffer) - 1] = '\0';
    }
}

void InteriorEnvironmentBlockManager::install()
{
    s_installed = true;
    s_environmentBlockMap = new EnvironmentBlockMap;

    InteriorEnvironmentBlockData data;
    data.m_name = "_default";
    s_defaultEnvironmentBlock = new InteriorEnvironmentBlock;
    s_defaultEnvironmentBlock->setData(data);

    s_warningSet = new std::set<std::string>;
    s_defaultDefaultWarning = false;

    load("datatables/interior/interior.iff");

    ExitChain::add(remove, "InteriorEnvironmentBlockManager::remove", 0, false);
}

void InteriorEnvironmentBlockManager::remove()
{
    s_installed = false;
    if (s_environmentBlockMap)
    {
        for (EnvironmentBlockMap::iterator i = s_environmentBlockMap->begin(); i != s_environmentBlockMap->end(); ++i)
            delete i->second;
        delete s_environmentBlockMap;
        s_environmentBlockMap = nullptr;
    }
    delete s_defaultEnvironmentBlock;
    s_defaultEnvironmentBlock = nullptr;
    delete s_warningSet;
    s_warningSet = nullptr;
    s_defaultDefaultWarning = false;
}

bool InteriorEnvironmentBlockManager::isInstalled()
{
    return s_installed;
}

int InteriorEnvironmentBlockManager::getNumberOfBlocks()
{
    return s_environmentBlockMap ? static_cast<int>(s_environmentBlockMap->size()) : 0;
}

const InteriorEnvironmentBlock *InteriorEnvironmentBlockManager::getEnvironmentBlock(const char *pobShortName, const char *cellName)
{
    char buffer[256];

    formatName(buffer, pobShortName, cellName);                 // "%s_%s"
    {
        TemporaryCrcString name(buffer, false);
        EnvironmentBlockMap::const_iterator i = s_environmentBlockMap->find(&name);
        if (i != s_environmentBlockMap->end())
            return i->second;
    }

    std::snprintf(buffer, sizeof(buffer), "%s_default", pobShortName);
    buffer[sizeof(buffer) - 1] = '\0';
    {
        TemporaryCrcString name(buffer, false);
        EnvironmentBlockMap::const_iterator i = s_environmentBlockMap->find(&name);
        if (i != s_environmentBlockMap->end())
            return i->second;
    }

    {
        ConstCharCrcString name("default_default");
        EnvironmentBlockMap::const_iterator i = s_environmentBlockMap->find(&name);
        if (i != s_environmentBlockMap->end())
            return i->second;
    }

    return s_defaultEnvironmentBlock;
}

const InteriorEnvironmentBlock *InteriorEnvironmentBlockManager::getDefaultEnvironmentBlock()
{
    return getEnvironmentBlock("default", "default");           // twice
}

void InteriorEnvironmentBlockManager::load(const char *fileName)
{
    Iff iff;
    if (!IffSource::open(fileName, iff, true))                  // Iff::open(fileName, true)
        return;

    DataTable dataTable;
    dataTable.load(iff);

    const int numberOfRows = dataTable.getNumRows();
    for (int row = 0; row < numberOfRows; ++row)
    {
        InteriorEnvironmentBlockData data;
        char buffer[256];
        formatName(buffer, dataTable.getStringValue(CD_pobShortName, row).c_str(), dataTable.getStringValue(CD_cellName, row).c_str());
        data.m_name = buffer;
        data.m_dayAmbientSoundTemplateName = dataTable.getStringValue(CD_dayAmbientSoundTemplateName, row).c_str();
        data.m_nightAmbientSoundTemplateName = dataTable.getStringValue(CD_nightAmbientSoundTemplateName, row).c_str();
        data.m_firstMusicSoundTemplateName = dataTable.getStringValue(CD_firstMusicSoundTemplateName, row).c_str();
        data.m_surfaceType = dataTable.getStringValue(CD_surfaceType, row).c_str();
        data.m_fogEnabled = dataTable.getIntValue(CD_fogEnabled, row) != 0;
        data.m_fogDensity = dataTable.getFloatValue(CD_fogDensity, row);
        data.m_fogColor.a = 1.0f;
        data.m_fogColor.r = dataTable.getFloatValue(CD_fogColorR, row);
        data.m_fogColor.g = dataTable.getFloatValue(CD_fogColorG, row);
        data.m_fogColor.b = dataTable.getFloatValue(CD_fogColorB, row);
        data.m_environmentTextureName = dataTable.getStringValue(CD_environmentTextureName, row).c_str();
        data.m_roomType = dataTable.getIntValue(CD_roomType, row);

        TemporaryCrcString name(buffer, false);
        if (s_environmentBlockMap->find(&name) == s_environmentBlockMap->end())
        {
            InteriorEnvironmentBlock *const environmentBlock = new InteriorEnvironmentBlock;
            environmentBlock->setData(data);
            s_environmentBlockMap->insert(EnvironmentBlockMap::value_type(environmentBlock->getName(), environmentBlock));
        }
        // else: the DEBUG_WARNING "specified %s more than once" is compiled out of the retail build; the duplicate row is ignored
    }
}
