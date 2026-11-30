// CuiSettings.cpp -- see CuiSettings.h.
#include "CuiSettings.h"

#include "ConfigClientUserInterface.h"
#include "CuiSettingsExternals.h"
#include "Fatal.h"
#include "Iff.h"
#include "IffWriter.h"
#include "NetworkId.h"
#include "Report.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <map>
#include <vector>

namespace
{
    // tags ----------------------------------------------------------------------------------------------------------------------------------------------------
    const Tag TAG_UIST = 0x55495354;   // 'UIST'
    const Tag TAG_0003v = 0x30303033;  // '0003'
    const Tag TAG_0000v = 0x30303030;  // '0000'
    const Tag TAG_RESO = 0x5245534f;   // 'RESO'
    const Tag TAG_OWNE = 0x4f574e45;   // 'OWNE'
    const Tag TAG_NAME = 0x4e414d45;   // 'NAME'
    const Tag TAG_SIZE = 0x53495a45;   // 'SIZE'
    const Tag TAG_LOCA = 0x4c4f4341;   // 'LOCA'
    const Tag TAG_STRS = 0x53545253;   // 'STRS'
    const Tag TAG_DATS = 0x44415453;   // 'DATS'
    const Tag TAG_INTS = 0x494e5453;   // 'INTS'
    const Tag TAG_DATA = 0x44415441;   // 'DATA'

    // the Data record: size / location (+ flags), the string, data and integer maps (offsets 0x00 .. 0x38 in the original)
    struct Data
    {
        UISize size;            // +0x00
        UIPoint location;       // +0x08
        bool sizeOk;            // +0x10
        bool locationOk;        // +0x11
        std::map<std::string, Unicode::String> strings;   // +0x14
        std::map<std::string, std::string> data;           // +0x20
        std::map<std::string, int> integers;               // +0x2c

        Data() : size(), location(), sizeOk(false), locationOk(false) {}

        bool findString(const std::string &key, Unicode::String &value) const
        {
            const std::map<std::string, Unicode::String>::const_iterator it = strings.find(key);
            if (it == strings.end())
                return false;
            value = it->second;
            return true;
        }
        void setString(const std::string &key, const Unicode::String &value)    // an empty value erases the key
        {
            if (value.empty())
                strings.erase(key);
            else
                strings[key] = value;
        }
        bool findDataValue(const std::string &key, std::string &value) const
        {
            const std::map<std::string, std::string>::const_iterator it = data.find(key);
            if (it == data.end())
                return false;
            value = it->second;
            return true;
        }
        void setDataValue(const std::string &key, const std::string &value)     // an empty value erases the key
        {
            if (value.empty())
                data.erase(key);
            else
                data[key] = value;
        }
        bool findInteger(const std::string &key, int &value) const
        {
            const std::map<std::string, int>::const_iterator it = integers.find(key);
            if (it == integers.end())
                return false;
            value = it->second;
            return true;
        }
        void setInteger(const std::string &key, int value) { integers[key] = value; }
    };

    typedef std::map<std::string, Data> DataMap;

    DataMap s_dataMaps[4];                // the only one written
    std::string s_prefixString;
    std::string s_currentFilename;
    bool s_isNewPlayer = true;
    bool s_resettingForPlayer = false;
    bool s_dirty = false;
    float s_elapsedSecondsSinceLastSave = 0.0f;
    int s_screenResolutionX = 0;
    int s_screenResolutionY = 0;

    Data *findData(const std::string &owner)
    {
        const std::string key = s_prefixString + owner;
        for (int i = 0; i < 4; ++i)
        {
            const DataMap::iterator it = s_dataMaps[i].find(key);
            if (it != s_dataMaps[i].end())
                return &it->second;
        }
        return nullptr;
    }

    bool clearData(const std::string &owner)
    {
        const std::string key = s_prefixString + owner;
        for (int i = 0; i < 4; ++i)
        {
            const DataMap::iterator it = s_dataMaps[i].find(key);
            if (it != s_dataMaps[i].end())
            {
                s_dataMaps[i].erase(it);
                return true;
            }
        }
        return false;
    }

    Data &findOrInsertData(const std::string &owner)   // the first map only
    {
        const std::string key = s_prefixString + owner;
        return s_dataMaps[0][key];
    }

    // one FORM OWNE; false when the next block is not one
    bool loadOwner(Iff &iff, std::string &owner, Data &data)
    {
        if (!iff.enterForm(TAG_OWNE))
            return false;

        if (iff.enterChunk(TAG_NAME))
        {
            owner = IffRead::cString(iff);
            iff.exitChunk();
        }

        if (iff.enterChunk(TAG_SIZE))
        {
            data.size.x = iff.read_int32();
            data.size.y = iff.read_int32();
            data.sizeOk = true;
            iff.exitChunk();
        }

        if (iff.enterChunk(TAG_LOCA))
        {
            data.location.x = iff.read_int32();
            data.location.y = iff.read_int32();
            data.locationOk = true;
            iff.exitChunk();
        }

        if (iff.enterForm(TAG_STRS))
        {
            while (iff.enterChunk(TAG_DATA))
            {
                const std::string key = IffRead::cString(iff);
                const Unicode::String value = IffRead::unicodeString(iff);
                if (!data.strings.insert(std::make_pair(key, value)).second)
                    Warning("CuiSettings attempt to load duplicate string into [%s] map [%s]:[%s]", owner.c_str(), key.c_str(), Unicode::wideToNarrow(value).c_str());
                iff.exitChunk();
            }
            iff.exitForm();
        }

        if (iff.enterForm(TAG_DATS))
        {
            while (iff.enterChunk(TAG_DATA))
            {
                const std::string key = IffRead::cString(iff);
                const int size = iff.read_int32();
                std::vector<char> buffer(size > 0 ? static_cast<size_t>(size) : 0u);
                if (size > 0)
                    iff.read_bytes(&buffer[0], static_cast<size_t>(size));
                const std::string value(buffer.begin(), buffer.end());
                if (!data.data.insert(std::make_pair(key, value)).second)
                    Warning("CuiSettings attempt to load duplicate data into [%s] map [%s]:[%s]", owner.c_str(), key.c_str(), value.c_str());
                iff.exitChunk();
            }
            iff.exitForm();
        }

        if (iff.enterForm(TAG_INTS))
        {
            while (iff.enterChunk(TAG_DATA))
            {
                const std::string key = IffRead::cString(iff);
                const int value = iff.read_int32();
                if (!data.integers.insert(std::make_pair(key, value)).second)
                    Warning("CuiSettings attempt to load duplicate integer into [%s] map [%s]:[%d]", owner.c_str(), key.c_str(), value);
                iff.exitChunk();
            }
            iff.exitForm();
        }

        iff.exitForm();
        return true;
    }

    void saveOwner(IffWriter &iff, const std::string &owner, const Data &data)
    {
        iff.insertForm(TAG_OWNE);
        iff.insertChunk(TAG_NAME);
        iff.insertChunkString(owner.c_str());
        iff.exitChunk();

        if (data.sizeOk)
        {
            iff.insertChunk(TAG_SIZE);
            iff.insertChunkData(static_cast<int32_t>(data.size.x));
            iff.insertChunkData(static_cast<int32_t>(data.size.y));
            iff.exitChunk();
        }
        if (data.locationOk)
        {
            iff.insertChunk(TAG_LOCA);
            iff.insertChunkData(static_cast<int32_t>(data.location.x));
            iff.insertChunkData(static_cast<int32_t>(data.location.y));
            iff.exitChunk();
        }

        iff.insertForm(TAG_STRS);
        for (std::map<std::string, Unicode::String>::const_iterator it = data.strings.begin(); it != data.strings.end(); ++it)
        {
            iff.insertChunk(TAG_DATA);
            iff.insertChunkString(it->first.c_str());
            iff.insertChunkString(it->second);
            iff.exitChunk();
        }
        iff.exitForm();

        iff.insertForm(TAG_DATS);
        for (std::map<std::string, std::string>::const_iterator it = data.data.begin(); it != data.data.end(); ++it)
        {
            iff.insertChunk(TAG_DATA);
            iff.insertChunkString(it->first.c_str());
            const int32_t size = static_cast<int32_t>(it->second.size());
            iff.insertChunkData(size);
            iff.insertChunkData(it->second.data(), it->second.size());
            iff.exitChunk();
        }
        iff.exitForm();

        iff.insertForm(TAG_INTS);
        for (std::map<std::string, int>::const_iterator it = data.integers.begin(); it != data.integers.end(); ++it)
        {
            iff.insertChunk(TAG_DATA);
            iff.insertChunkString(it->first.c_str());
            iff.insertChunkData(static_cast<int32_t>(it->second));
            iff.exitChunk();
        }
        iff.exitForm();

        iff.exitForm();
    }

    bool readFile(const std::string &fileName, std::vector<uint8_t> &out)
    {
        FILE *const file = std::fopen(fileName.c_str(), "rb");
        if (!file)
            return false;
        std::fseek(file, 0, SEEK_END);
        const long length = std::ftell(file);
        std::fseek(file, 0, SEEK_SET);
        out.resize(length > 0 ? static_cast<size_t>(length) : 0u);
        const size_t bytesRead = out.empty() ? 0 : std::fread(&out[0], 1, out.size(), file);
        std::fclose(file);
        out.resize(bytesRead);
        return true;
    }
}

// =================================================================================================================================================================

void CuiSettings::install()
{
    setDirty(false);
}

void CuiSettings::remove() { clear(); }

void CuiSettings::clear()
{
    for (int i = 0; i < 4; ++i)
        s_dataMaps[i].clear();
    s_currentFilename.clear();
    setDirty(false);
}

bool CuiSettings::createFilename(std::string &filename)
{
    CuiSettingsExternals::PlayerPath path;
    if (!CuiSettingsExternals::hooks().getPlayerPath(path))
        return false;
    if (path.loginId.empty() || path.clusterName.empty() || path.id == NetworkId::cms_invalid)
        return false;
    filename = std::string("profiles/") + path.loginId + "/" + path.clusterName + "/" + path.id.getValueString() + ".uis";
    return true;
}

void CuiSettings::loadVersion0003(Iff &iff)
{
    iff.enterForm(TAG_0003v);

    int currentWidth = 0;
    int currentHeight = 0;
    CuiSettingsExternals::hooks().getScreenResolution(currentWidth, currentHeight);
    bool localSizeLocationOk = true;

    if (iff.enterChunk(TAG_RESO))
    {
        s_screenResolutionX = iff.read_int32();
        s_screenResolutionY = iff.read_int32();
        if (currentWidth == s_screenResolutionX && currentHeight == s_screenResolutionY)
            localSizeLocationOk = true;
        else
        {
            localSizeLocationOk = false;
            Report::setFlags(2);
            Report::printf("Resetting UI due to screen resolution change from (%dx%d) to (%dx%d)\n", s_screenResolutionX, s_screenResolutionY, currentWidth, currentHeight);
        }
        iff.exitChunk();
    }
    else
    {
        s_screenResolutionX = currentWidth;
        s_screenResolutionY = currentHeight;
    }

    for (;;)
    {
        std::string owner;
        Data data;
        if (!loadOwner(iff, owner, data))
            break;
        data.sizeOk = data.sizeOk && localSizeLocationOk;
        data.locationOk = data.locationOk && localSizeLocationOk;
        s_dataMaps[0][owner] = data;
    }
    iff.exitForm();
}

void CuiSettings::saveVersion0003(IffWriter &iff)
{
    iff.insertForm(TAG_UIST);
    iff.insertForm(TAG_0003v);

    int width = 0;
    int height = 0;
    CuiSettingsExternals::hooks().getScreenResolution(width, height);
    iff.insertChunk(TAG_RESO);
    iff.insertChunkData(static_cast<int32_t>(width));
    iff.insertChunkData(static_cast<int32_t>(height));
    iff.exitChunk();

    for (DataMap::const_iterator it = s_dataMaps[0].begin(); it != s_dataMaps[0].end(); ++it)
        saveOwner(iff, it->first, it->second);

    iff.exitForm();
    iff.exitForm();
}

void CuiSettings::load()
{
    s_isNewPlayer = true;
    setDirty(false);
    clear();

    std::string filename;
    if (!createFilename(filename))
        return;
    s_resettingForPlayer = false;
    if (!ConfigClientUserInterface::getSettingsEnabled())
        return;

    s_currentFilename = filename;

    std::vector<uint8_t> bytes;
    if (!readFile(filename, bytes))                          // StdioFile(filename, "rb")->isOpen()
        return;

    if (!IffRead::isStructureValid(bytes.empty() ? nullptr : &bytes[0], bytes.size()))
    {
        Warning("Data file %s is not valid.", filename.c_str());
        return;
    }

    Iff iff(bytes);
    try
    {
        if (iff.enterForm(TAG_UIST))
        {
            const Tag version = iff.atEndOfForm() ? 0 : iff.getCurrentName();
            if (version < TAG_0000v)
                Warning("invalid CuiSettings");
            else if (version < TAG_0003v)
                Warning("CuiSettings version < 0003 no longer supported");
            else if (version != TAG_0003v)
                Warning("invalid CuiSettings");
            else
            {
                loadVersion0003(iff);
                iff.exitForm();
                s_isNewPlayer = false;
            }
            Report::setFlags(3);
            Report::printf("CuiSettings loaded inventory state from %s\n", filename.c_str());
        }
    }
    catch (const std::exception &)
    {
        // a structurally valid file whose content is shorter than the reader expects: the original would run past the chunk; the loaded part is kept
    }
}

void CuiSettings::save()
{
    setDirty(false);
    if (s_currentFilename.empty())
        return;
    if (!ConfigClientUserInterface::getSettingsEnabled())
        return;

    if (s_resettingForPlayer)
    {
        // StdioFile(filename, "wb") and delete: the file is truncated
        FILE *const file = std::fopen(s_currentFilename.c_str(), "wb");
        if (file)
            std::fclose(file);
        return;
    }

    IffWriter iff;
    saveVersion0003(iff);
    if (!iff.write(s_currentFilename.c_str(), true))     // creates the directories first, like Os::createDirectories
        Warning("Unable to write iff: %s", s_currentFilename.c_str());
}

void CuiSettings::update(float deltaTimeSecs)
{
    s_elapsedSecondsSinceLastSave = s_elapsedSecondsSinceLastSave + deltaTimeSecs;
    if (ConfigClientUserInterface::getNumberOfSecondsUntilCuiSave() < s_elapsedSecondsSinceLastSave)
    {
        s_elapsedSecondsSinceLastSave = 0.0f;
        if (s_dirty)
        {
            setDirty(false);
            save();
        }
    }
}

void CuiSettings::setDirty(bool dirty) { s_dirty = dirty; }
bool CuiSettings::isDirty() { return s_dirty; }

void CuiSettings::saveSize(const std::string &owner, const UISize &size)
{
    Data &data = findOrInsertData(owner);
    data.size = size;
    data.sizeOk = true;
}

void CuiSettings::saveLocation(const std::string &owner, const UIPoint &location)
{
    Data &data = findOrInsertData(owner);
    data.location = location;
    data.locationOk = true;
    setDirty(true);
}

void CuiSettings::saveString(const std::string &owner, const std::string &key, const Unicode::String &value)
{
    findOrInsertData(owner).setString(key, value);
    setDirty(true);
}

void CuiSettings::saveData(const std::string &owner, const std::string &key, const std::string &value)
{
    findOrInsertData(owner).setDataValue(key, value);
}

void CuiSettings::saveInteger(const std::string &owner, const std::string &key, int value)
{
    findOrInsertData(owner).setInteger(key, value);
    setDirty(true);
}

void CuiSettings::saveBoolean(const std::string &owner, const std::string &key, bool value)
{
    findOrInsertData(owner).setInteger(key, value ? 1 : 0);
    setDirty(true);
}

bool CuiSettings::loadSize(const std::string &owner, UISize &size)
{
    const Data *const data = findData(owner);
    if (data && data->sizeOk)
    {
        size = data->size;
        return true;
    }
    return false;
}

bool CuiSettings::loadLocation(const std::string &owner, UIPoint &location)
{
    const Data *const data = findData(owner);
    if (data && data->locationOk)
    {
        location = data->location;
        return true;
    }
    return false;
}

bool CuiSettings::loadString(const std::string &owner, const std::string &key, Unicode::String &value)
{
    const Data *const data = findData(owner);
    return data ? data->findString(key, value) : false;
}

bool CuiSettings::loadData(const std::string &owner, const std::string &key, std::string &value)
{
    const Data *const data = findData(owner);
    return data ? data->findDataValue(key, value) : false;
}

bool CuiSettings::loadInteger(const std::string &owner, const std::string &key, int &value)
{
    const Data *const data = findData(owner);
    return data ? data->findInteger(key, value) : false;
}

bool CuiSettings::loadBoolean(const std::string &owner, const std::string &key, bool &value)
{
    const Data *const data = findData(owner);
    if (!data)
        return false;
    int integer = 0;
    if (!data->findInteger(key, integer))
        return false;
    value = integer != 0;
    return true;
}

void CuiSettings::clearDataForOwner(const std::string &owner)
{
    if (clearData(owner))
        setDirty(true);
}

void CuiSettings::resetForPlayer()
{
    if (!s_currentFilename.empty())
    {
        s_resettingForPlayer = true;
        save();
    }
}

bool CuiSettings::isResettingForPlayer() { return s_resettingForPlayer; }

void CuiSettings::setPrefixString(const std::string &prefixString) { s_prefixString = prefixString; }
bool CuiSettings::isNewPlayer() { return s_isNewPlayer; }
const std::string &CuiSettings::getCurrentFilename() { return s_currentFilename; }
