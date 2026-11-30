// CustomizationIdManager.cpp -- see CustomizationIdManager.h.
#include "CustomizationIdManager.h"
#include "CrcStrings.h"   // sharedFoundation: PersistentCrcString / TemporaryCrcString (the original key objects)
#include "IffSource.h"
#include "Tag.h"
#include "UtilityDiag.h"
#include <cstring>
#include <map>
#include <vector>

namespace
{
    const Tag TAG_CIDM = TAG_STR("CIDM");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_DATA = TAG_STR("DATA");

    bool s_installed = false;
    // vector<CrcString *> (id - 1 -> name), each a heap PersistentCrcString(name, true) (operator new(0x10))
    std::vector<CrcString *> s_idToVariableName;
    // map<CrcString *, int> ordered by CrcString::operator< of the pointees
    struct CrcStringPointerLess
    {
        bool operator()(const CrcString *a, const CrcString *b) const { return *a < *b; }
    };
    std::map<CrcString *, int, CrcStringPointerLess> s_variableNameToId;
}

void CustomizationIdManager::install(const char *dataFilename)
{
    Iff iff;
    if (!IffSource::open(dataFilename, iff, true))
        UtilityDiag::fatal("CustomizationIdManager: could not load initialization data file [%s], are TreeFile paths set correctly?", dataFilename);
    load(iff);
    s_installed = true;
}

bool CustomizationIdManager::isInstalled() { return s_installed; }

// installed flag cleared, every name deleted through its virtual destructor, vector storage released, map cleared
void CustomizationIdManager::remove()
{
    s_installed = false;
    for (size_t i = 0; i < s_idToVariableName.size(); ++i)
        delete s_idToVariableName[i];
    s_idToVariableName.clear();
    std::vector<CrcString *>().swap(s_idToVariableName);
    s_variableNameToId.clear();
}

int CustomizationIdManager::getCount() { return static_cast<int>(s_idToVariableName.size()); }

void CustomizationIdManager::load(Iff &iff)
{
    if (!iff.enterForm(TAG_CIDM)) UtilityDiag::fatal("CustomizationIdManager: expected FORM CIDM");
    const Tag version = iff.getCurrentName();
    if (version == TAG_0001)
    {
        load_0001(iff);
        iff.exitForm();
        return;
    }
    UtilityDiag::fatal("CustomizationIdManager: unsupported data file version [%s].", tagToString(version).c_str());
}

void CustomizationIdManager::load_0001(Iff &iff)
{
    if (!iff.enterForm(TAG_0001)) UtilityDiag::fatal("CustomizationIdManager: expected FORM 0001");
    if (!iff.enterChunk(TAG_DATA)) UtilityDiag::fatal("CustomizationIdManager: expected chunk DATA");

    int expectedId = 1;
    while (iff.getChunkLengthLeft() > 0)
    {
        const int id = static_cast<int>(iff.read_int16());
        const std::string name = iff.read_string();

        if (id != expectedId)
            UtilityDiag::fatal("CustomizationIdManager load error: non-consecutive ids listed: expecting [%d], found [%d] for [%s].", expectedId, id, name.c_str());
        if (id >= 128)
            UtilityDiag::fatal("CustomizationIdManager load error: exceeded limit of supported customization variable IDs [%d] for variable [%s].", id, name.c_str());

        CrcString *const key = new PersistentCrcString(name.c_str(), true);
        s_idToVariableName.push_back(key);
        if (!s_variableNameToId.insert(std::make_pair(key, id)).second)
            UtilityDiag::fatal("CustomizationIdManager: failed to insert variable name [%s], id [%d] into map. Most likely duplicate entries for variabe name.", name.c_str(), id);
        ++expectedId;
    }
    iff.exitChunk();
    iff.exitForm();
}

bool CustomizationIdManager::mapIdToString(int id, std::string &variableName)
{
    const int index = id - 1;
    if (index < 0 || index >= static_cast<int>(s_idToVariableName.size()))
        return false;
    variableName = s_idToVariableName[static_cast<size_t>(index)]->getString();
    return true;
}

bool CustomizationIdManager::mapIdToString(int id, char *variableName, int bufferLength)
{
    const int index = id - 1;
    if (index < 0 || index >= static_cast<int>(s_idToVariableName.size()))
        return false;
    if (bufferLength < 1)
        UtilityDiag::fatal("CustomizationIdManager: bufferLength of [%d] too small to hold anything.", bufferLength);
    std::strncpy(variableName, s_idToVariableName[static_cast<size_t>(index)]->getString(), static_cast<size_t>(bufferLength - 1));
    variableName[bufferLength - 1] = '\0';
    return true;
}

bool CustomizationIdManager::mapStringToId(const char *variableName, int &id)
{
    TemporaryCrcString key(variableName, true);
    std::map<CrcString *, int, CrcStringPointerLess>::const_iterator i = s_variableNameToId.find(&key);
    if (i == s_variableNameToId.end())
        return false;
    id = i->second;
    return true;
}
