// CuiInventoryState.cpp -- see CuiInventoryState.h.
#include "CuiInventoryState.h"

#include "Fatal.h"
#include "Iff.h"
#include "Object.h"
#include "Os.h"
#include "Report.h"
#include "Tag.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <stdexcept>

namespace
{
    using namespace CuiInventoryState;

    StateMap s_map;
    bool s_needsSave = false;

    const Tag TAG_INVS = 0x494e5653;   // 'INVS'
    const Tag TAG_0000 = 0x30303030;   // '0000'
    const Tag TAG_DATA = 0x44415441;   // 'DATA'

    // GameDataText::toLower: the narrow ASCII lower case
    std::string lowerCase(const std::string &s)
    {
        std::string r(s);
        for (size_t i = 0; i < r.size(); ++i)
            r[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(r[i])));
        return r;
    }

    void appendBigEndian(std::vector<unsigned char> &out, unsigned value)
    {
        out.push_back(static_cast<unsigned char>(value >> 24));
        out.push_back(static_cast<unsigned char>(value >> 16));
        out.push_back(static_cast<unsigned char>(value >> 8));
        out.push_back(static_cast<unsigned char>(value));
    }

    void appendString(std::vector<unsigned char> &out, const std::string &s)   // Iff::insertChunkString: the characters and the terminating NUL
    {
        out.insert(out.end(), s.begin(), s.end());
        out.push_back(0);
    }

    // write one entry to disk
    void saveEntry(const Key &key, Value &value)
    {
        std::string fileName;
        if (!CuiInventoryState::buildFileName(key, fileName))
        {
            Warning("CuiInventoryState unable to create filename for save.");
            return;
        }
        // everything up to the last '/' is created first (Os::createDirectories); rfind('/') == npos keeps the whole name
        const std::string::size_type slash = fileName.rfind('/');
        const std::string directory = slash == std::string::npos ? fileName : fileName.substr(0, slash);
        Os::createDirectories(directory.c_str());

        const std::vector<unsigned char> image = CuiInventoryState::buildIffImage(key, value);
        std::FILE *const file = std::fopen(fileName.c_str(), "wb");               // Iff::write (optional == true: a failure is a Warning, not a Fatal)
        const bool written = file && std::fwrite(image.data(), 1, image.size(), file) == image.size();
        if (file)
            std::fclose(file);
        if (!written)
            Warning("Unable to write iff: %s", fileName.c_str());
        else
            value.needsSave = false;
    }

    bool readFile(const std::string &fileName, std::vector<unsigned char> &bytes)
    {
        std::FILE *const file = std::fopen(fileName.c_str(), "rb");              // StdioFile(fileName, "rb")
        if (!file)
            return false;
        std::fseek(file, 0, SEEK_END);
        const long length = std::ftell(file);
        std::fseek(file, 0, SEEK_SET);
        bytes.assign(static_cast<size_t>(length > 0 ? length : 0), 0);
        const size_t got = bytes.empty() ? 0 : std::fread(bytes.data(), 1, bytes.size(), file);
        std::fclose(file);
        bytes.resize(got);
        return true;
    }
}

bool CuiInventoryState::Key::operator<(const Key &rhs) const
{
    if (loginId != rhs.loginId)
        return loginId < rhs.loginId;
    if (cluster != rhs.cluster)
        return cluster < rhs.cluster;
    return id < rhs.id;
}

CuiInventoryState::Host &CuiInventoryState::host()
{
    static Host s_host;
    return s_host;
}

CuiInventoryState::Key CuiInventoryState::makeKey()
{
    Key key;
    NetworkId id;                                      // NetworkId::NetworkId == cms_invalid
    if (host().getPlayerPath && host().getPlayerPath(key.loginId, key.cluster, id))
    {
        NetworkId playerId;
        if (host().getPlayerId && host().getPlayerId(playerId))                        // Object::getNetworkId
            id = playerId;
    }
    key.id = id;
    key.loginId = lowerCase(key.loginId);
    key.cluster = lowerCase(key.cluster);
    return key;
}

void CuiInventoryState::watchersToIds(const ObjectWatcherVector &watchers, std::vector<CachedNetworkId> &ids)
{
    ids.clear();
    ids.reserve(watchers.size());
    for (size_t i = 0; i < watchers.size(); ++i)
    {
        Object *const object = watchers[i].getPointer();
        if (!object)
            Warning("CuiInventoryState converting watcher->id vector with null pointer");
        else
            ids.push_back(CachedNetworkId(*object));
    }
}

void CuiInventoryState::idsToWatchers(const std::vector<CachedNetworkId> &ids, ObjectWatcherVector &watchers)
{
    watchers.clear();
    watchers.reserve(ids.size());
    for (size_t i = 0; i < ids.size(); ++i)
    {
        Object *const object = ids[i].getObject();
        if (!object)
            Warning("CuiInventoryState converting (id obj [%s])->watcher vector with null pointer", ids[i].getValueString().c_str());
        else
            watchers.push_back(Watcher<Object>(object));
    }
}

bool CuiInventoryState::buildFileName(const Key &key, std::string &fileName)
{
    if (key.loginId.empty() || key.cluster.empty() || key.id == NetworkId::cms_invalid)
        return false;
    fileName = "profiles/" + key.loginId + "/" + key.cluster + "/" + key.id.getValueString() + ".inv";
    return true;
}

std::vector<unsigned char> CuiInventoryState::buildIffImage(const Key &key, const Value &value)
{
    std::vector<unsigned char> data;                      // the DATA chunk payload
    appendString(data, key.loginId);
    appendString(data, key.cluster);
    appendString(data, key.id.getValueString());
    for (size_t i = 0; i < value.containers.size(); ++i)
        appendString(data, value.containers[i].getValueString());

    std::vector<unsigned char> image;
    const unsigned chunkSize = static_cast<unsigned>(data.size());
    const unsigned innerFormSize = 4 + 8 + chunkSize;                                  // "0000" + chunk header + payload
    const unsigned outerFormSize = 4 + 8 + innerFormSize;                              // "INVS" + inner form header + inner form
    appendBigEndian(image, 0x464f524d); appendBigEndian(image, outerFormSize); appendBigEndian(image, TAG_INVS);
    appendBigEndian(image, 0x464f524d); appendBigEndian(image, innerFormSize); appendBigEndian(image, TAG_0000);
    appendBigEndian(image, TAG_DATA); appendBigEndian(image, chunkSize);
    image.insert(image.end(), data.begin(), data.end());
    return image;
}

bool CuiInventoryState::validateIffStructure(const unsigned char *data, int length)
{
    while (length >= 1)
    {
        if (length < 8)
            return false;                                  // fails when fewer than 4 bytes are left for the tag / size
        const unsigned tag = (static_cast<unsigned>(data[0]) << 24) | (static_cast<unsigned>(data[1]) << 16) | (static_cast<unsigned>(data[2]) << 8) | data[3];
        const int size = static_cast<int>((static_cast<unsigned>(data[4]) << 24) | (static_cast<unsigned>(data[5]) << 16) | (static_cast<unsigned>(data[6]) << 8) | data[7]);
        data += 8;
        length -= 8;
        if (size < 0 || length < size)
            return false;
        if (tag == 0x464f524d && !validateIffStructure(data + 4, size - 4))
            return false;
        data += size;
        length -= size;
    }
    return true;
}

CuiInventoryState::ReadResult CuiInventoryState::readIffImage(const std::vector<unsigned char> &image, const Key &key, Value &value)
{
    if (!validateIffStructure(image.data(), static_cast<int>(image.size())))
        return RR_invalid;
    try
    {
        Iff iff(image);
        if (!iff.enterForm(TAG_INVS))                       // optional: a file without the INVS form is skipped silently
            return RR_notInventoryState;
        if (iff.atEndOfForm() || iff.getCurrentName() != TAG_0000)
            return RR_invalid;                              // "invalid CuiInventoryState"
        iff.enterForm(TAG_0000);
        iff.enterChunk(TAG_DATA);
        const std::string loginId = iff.read_string();
        const std::string cluster = iff.read_string();
        const NetworkId id(iff.read_string());
        if (lowerCase(loginId) != key.loginId || lowerCase(cluster) != key.cluster || !(id == key.id))
            return RR_mismatch;
        while (iff.getChunkLengthLeft() > 0)
            value.containers.push_back(CachedNetworkId(iff.read_string()));
        iff.exitChunk();
        iff.exitForm();
        iff.exitForm();
    }
    catch (const std::exception &)
    {
        return RR_invalid;
    }
    return RR_ok;
}

void CuiInventoryState::saveState(const ObjectWatcherVector &openContainers)
{
    const Key key = makeKey();
    s_needsSave = true;
    Value &value = s_map[key];                      // inserts a default entry when the key is new
    value.needsSave = true;
    watchersToIds(openContainers, value.containers);
}

void CuiInventoryState::loadState(ObjectWatcherVector &openContainers)
{
    const Key key = makeKey();
    StateMap::iterator it = s_map.find(key);
    if (it == s_map.end())
    {
        Value value;
        std::string fileName;
        if (!buildFileName(key, fileName))
            Warning("CuiInventoryState unable to create filename for load.");
        else
        {
            std::vector<unsigned char> image;
            if (readFile(fileName, image))
            {
                if (!validateIffStructure(image.data(), static_cast<int>(image.size())))   // Iff::isValid
                    Warning("Data file %s is not valid.", fileName.c_str());
                else
                {
                    const ReadResult result = readIffImage(image, key, value);
                    if (result == RR_invalid)
                        Warning("invalid CuiInventoryState");               // INVS present, the next block is not FORM 0000
                    else if (result == RR_ok)
                        value.needsSave = false;
                    Report::setFlags(3);
                    Report::printf("loaded inventory state from %s\n", fileName.c_str());
                }
            }
        }
        it = s_map.insert(StateMap::value_type(key, value)).first;
    }
    idsToWatchers(it->second.containers, openContainers);
}

void CuiInventoryState::save()
{
    if (!s_needsSave)
        return;
    s_needsSave = false;
    for (StateMap::iterator it = s_map.begin(); it != s_map.end(); ++it)
        if (it->second.needsSave)
            saveEntry(it->first, it->second);
}

CuiInventoryState::StateMap &CuiInventoryState::stateMapForTesting() { return s_map; }
bool &CuiInventoryState::needsSaveForTesting() { return s_needsSave; }

void CuiInventoryState::clearForTesting()
{
    s_map.clear();
    s_needsSave = false;
}
