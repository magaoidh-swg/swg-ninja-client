// CuiCachedAvatarManager.cpp -- see CuiCachedAvatarManager.h.
#include "CuiCachedAvatarManager.h"

#include "CuiLoginManager.h"
#include "Fatal.h"
#include "SwgCuiLoginConfig.h"
#include "SwgCuiLoginHost.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace
{
    CuiCachedAvatarManager::EntryMap s_entries;
    bool s_dirty = false;
    bool s_installed = false;
    std::string s_root;

    SwgCuiLoginHost::Services &host() { return SwgCuiLoginHost::services(); }

    std::string accountName()                         // the account name GameNetwork keeps
    {
        return host().getLoginUserName ? host().getLoginUserName() : std::string();
    }

    std::string ioPath(const std::string &relative) { return s_root.empty() ? relative : s_root + "/" + relative; }

    // ---- a minimal IFF writer: tag + big-endian size, FORM = 'FORM' size 'type' children --------------------------------------------------------------------
    void putBE32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunk(uint32_t tag, const std::string &payload)
    {
        std::string s;
        putBE32(s, tag);
        putBE32(s, static_cast<uint32_t>(payload.size()));
        s += payload;
        return s;
    }
    std::string form(uint32_t type, const std::string &children)
    {
        std::string s;
        putBE32(s, 0x464f524d);                       // 'FORM'
        putBE32(s, static_cast<uint32_t>(children.size() + 4));
        putBE32(s, type);
        s += children;
        return s;
    }
    void putString(std::string &s, const std::string &v)                              // Iff::insertChunkString (NUL terminated)
    {
        s += v;
        s += '\0';
    }
    void putInt32(std::string &s, int32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>((static_cast<uint32_t>(v) >> (8 * i)) & 0xff); }   // little endian

    // ---- a minimal IFF reader --------------------------------------------------------------------------------------------------------------------------------
    uint32_t rdBE32(const std::string &bytes, size_t offset)
    {
        return (static_cast<uint32_t>(static_cast<uint8_t>(bytes[offset])) << 24) | (static_cast<uint32_t>(static_cast<uint8_t>(bytes[offset + 1])) << 16) |
               (static_cast<uint32_t>(static_cast<uint8_t>(bytes[offset + 2])) << 8) | static_cast<uint32_t>(static_cast<uint8_t>(bytes[offset + 3]));
    }

    struct Node
    {
        uint32_t tag;        // chunk tag, or the FORM type
        bool isForm;
        size_t begin, end;   // payload range (for a form: after the type)
    };

    // parses the children of [begin, end) into nodes; false on a malformed structure
    bool children(const std::string &bytes, size_t begin, size_t end, std::vector<Node> &out)
    {
        size_t offset = begin;
        while (offset < end)
        {
            if (offset + 8 > end)
                return false;
            const uint32_t tag = rdBE32(bytes, offset);
            const uint32_t size = rdBE32(bytes, offset + 4);
            const size_t payload = offset + 8;
            if (size > end - payload)
                return false;
            Node node;
            if (tag == 0x464f524d && size >= 4)         // 'FORM'
            {
                node.tag = rdBE32(bytes, payload);
                node.isForm = true;
                node.begin = payload + 4;
            }
            else
            {
                node.tag = tag;
                node.isForm = false;
                node.begin = payload;
            }
            node.end = payload + size;
            out.push_back(node);
            offset = payload + size;
        }
        return true;
    }

    bool readString(const std::string &bytes, size_t &pos, size_t end, std::string &out)
    {
        const size_t terminator = bytes.find('\0', pos);
        if (terminator == std::string::npos || terminator >= end)
            return false;
        out.assign(bytes, pos, terminator - pos);
        pos = terminator + 1;
        return true;
    }

    // the DATA / PLAN / WEAR content of the CADF form
    bool parseVersion0000(const std::string &bytes, const Node &version, std::string &planetOut, void *creature, CuiCachedAvatarManager::CachedData *dataOut)
    {
        std::vector<Node> kids;
        if (!children(bytes, version.begin, version.end, kids))
            return false;
        CuiCachedAvatarManager::CachedData data;
        bool haveData = false;
        for (size_t i = 0; i < kids.size(); ++i)
        {
            const Node &kid = kids[i];
            if (!kid.isForm && kid.tag == CuiCachedAvatarManager::TAG_DATA)
            {
                size_t pos = kid.begin;
                std::string tmpl, cust;
                if (!readString(bytes, pos, kid.end, tmpl) || !readString(bytes, pos, kid.end, cust))
                    return false;
                data.templateName = tmpl;
                data.customization = cust;
                haveData = true;
            }
            else if (!kid.isForm && kid.tag == CuiCachedAvatarManager::TAG_PLAN)
            {
                size_t pos = kid.begin;
                std::string planet;
                if (!readString(bytes, pos, kid.end, planet))
                    return false;
                data.planet = planet;
            }
            else if (kid.isForm && kid.tag == CuiCachedAvatarManager::TAG_WEAR)
            {
                std::vector<Node> items;
                if (!children(bytes, kid.begin, kid.end, items))
                    return false;
                for (size_t j = 0; j < items.size(); ++j)
                {
                    if (items[j].isForm || items[j].tag != CuiCachedAvatarManager::TAG_ITEM)
                        continue;
                    size_t pos = items[j].begin;
                    CuiCachedAvatarManager::CachedData::Item item;
                    if (!readString(bytes, pos, items[j].end, item.templateName) || !readString(bytes, pos, items[j].end, item.customization) || pos + 4 > items[j].end)
                        return false;
                    item.arrangement = static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint8_t>(bytes[pos])) | (static_cast<uint32_t>(static_cast<uint8_t>(bytes[pos + 1])) << 8) |
                                                            (static_cast<uint32_t>(static_cast<uint8_t>(bytes[pos + 2])) << 16) | (static_cast<uint32_t>(static_cast<uint8_t>(bytes[pos + 3])) << 24));
                    data.items.push_back(item);
                }
            }
        }
        if (!haveData)
            return false;
        planetOut = data.planet;
        if (creature)
        {
            // with an object: the DATA template must be the creature's own template ("Mismatched object template names."), then the customization is
            // applied and every ITEM is created and transferred into the player's equipment
            std::string ownTemplate = host().getObjectTemplateName ? host().getObjectTemplateName(creature) : std::string();
            CuiCachedAvatarManager::normalizePath(ownTemplate);
            if (data.templateName != ownTemplate)
            {
                Warning("Mismatched object template names.");
                return false;
            }
            if (host().setCustomizationData)
                host().setCustomizationData(creature, data.customization);
            else
                SwgCuiLoginHost::reportUnimplemented("CuiCachedAvatarManager: apply the cached customization data");
            for (size_t i = 0; i < data.items.size(); ++i)
            {
                SwgCuiLoginHost::Services::WornItem wornItem;
                wornItem.templateName = data.items[i].templateName;
                wornItem.customization = data.items[i].customization;
                wornItem.arrangement = data.items[i].arrangement;
                if (host().equipWornItem)
                {
                    if (!host().equipWornItem(creature, wornItem))
                        Warning("Unable to transfer inventory object '%s' to player", wornItem.templateName.c_str());
                }
                else
                    SwgCuiLoginHost::reportUnimplemented("CuiCachedAvatarManager: create and equip a cached inventory item");
            }
        }
        if (dataOut)
            *dataOut = data;
        return true;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiCachedAvatarManager::install()
{
    s_installed = true;
}

void CuiCachedAvatarManager::remove()
{
    s_installed = false;
}

bool CuiCachedAvatarManager::isInstalled()
{
    return s_installed;
}

void CuiCachedAvatarManager::onPlayerSetup()                                  // connected to CreatureObject::Messages::PlayerSetup
{
    s_dirty = true;
}

void CuiCachedAvatarManager::onAddedToContainer(bool containerIsLocalPlayer) // connected to ClientObject::Messages::AddedToContainer
{
    if (containerIsLocalPlayer)
        s_dirty = true;
}

bool CuiCachedAvatarManager::isDirty()
{
    return s_dirty;
}

void CuiCachedAvatarManager::setDirty(bool dirty)
{
    s_dirty = dirty;
}

void CuiCachedAvatarManager::update()
{
    if (s_dirty)
    {
        saveCurrentPlayer();
        s_dirty = false;
    }
}

void CuiCachedAvatarManager::setRootDirectory(const std::string &root)
{
    s_root = root;
}

std::string CuiCachedAvatarManager::getRootDirectory()
{
    return s_root;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiCachedAvatarManager::normalizePath(std::string &path)
{
    // every backslash becomes a slash (the loop at the top searches '\\' from the last position)
    for (size_t i = 0; i < path.size(); ++i)
        if (path[i] == '\\')
            path[i] = '/';
    // then the string is searched for "//"; the original "erases" from there with the default count, i.e. it TRUNCATES the path at the first "//"
    // (a path with an empty component is cut off; the loop then finds nothing more)
    size_t from = 0;
    for (;;)
    {
        const size_t pos = path.find("//", from);
        if (pos == std::string::npos)
            return;
        path.erase(pos);
        from = pos;
    }
}

std::string CuiCachedAvatarManager::buildFileName(const NetworkId &id, const std::string &account, const std::string &clusterName)
{
    std::string s = "profiles/";
    s += account;
    s += "/";
    s += clusterName;
    s += "/";
    s += id.getValueString();                                                 // the id as decimal text ("%I64i")
    s += ".ca";
    return s;                                                                 // the name is used verbatim
}

bool CuiCachedAvatarManager::getFileName(const NetworkId &id, const std::string &account, const std::string &clusterName)
{
    const std::string unused = buildFileName(id, account, clusterName);      // built and freed; the original returns false on both exits
    (void)unused;
    return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool CuiCachedAvatarManager::loadFile(const std::string &fileName, void *creature, std::string &planetOut, CachedData *dataOut)
{
    std::ifstream in(ioPath(fileName).c_str(), std::ios::binary);
    if (!in.is_open())
    {
        Warning("Data file %s does not exist for reading.", fileName.c_str());
        return false;
    }
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.size() < 12 || rdBE32(bytes, 0) != 0x464f524d)                  // Iff::isValid
    {
        Warning("Data file %s is not valid.", fileName.c_str());
        return false;
    }
    std::vector<Node> top;
    if (!children(bytes, 0, bytes.size(), top) || top.empty() || !top[0].isForm || top[0].tag != TAG_CADF)
    {
        Warning("Data file %s is not a Cached Avatar Data file.", fileName.c_str());
        return false;
    }
    std::vector<Node> kids;
    if (!children(bytes, top[0].begin, top[0].end, kids) || kids.empty() || !kids[0].isForm)
    {
        Warning("Unable to load Cached Avatar Data %s.", fileName.c_str());
        return false;
    }
    if (kids[0].tag != TAG_0000)
    {
        // the version tag is printed with every byte that is not printable replaced by '?' (ctype mask 0x157 = isprint, so a space stays)
        char version[5];
        for (int i = 0; i < 4; ++i)
        {
            const unsigned c = (kids[0].tag >> (24 - 8 * i)) & 0xff;
            version[i] = (c >= 0x20 && c < 0x7f) ? static_cast<char>(c) : '?';
        }
        version[4] = '\0';
        Warning("unsupported Cached Avatar Data version [%s]", version);
        return false;
    }
    if (!parseVersion0000(bytes, kids[0], planetOut, creature, dataOut))
    {
        Warning("Unable to load Cached Avatar Data %s.", fileName.c_str());
        return false;
    }
    return true;
}

bool CuiCachedAvatarManager::saveFile(const std::string &fileName, const CachedData &data)
{
    std::string dataChunk;
    putString(dataChunk, data.templateName);
    putString(dataChunk, data.customization);
    std::string plan;
    putString(plan, data.planet);
    std::string wear;
    for (size_t i = 0; i < data.items.size(); ++i)
    {
        std::string item;
        putString(item, data.items[i].templateName);
        putString(item, data.items[i].customization);
        putInt32(item, data.items[i].arrangement);
        wear += chunk(TAG_ITEM, item);
    }
    const std::string image = form(TAG_CADF, form(TAG_0000, chunk(TAG_DATA, dataChunk) + chunk(TAG_PLAN, plan) + form(TAG_WEAR, wear)));

    const std::string path = ioPath(fileName);
    const size_t slash = path.find_last_of('/');
    if (slash != std::string::npos)
    {
        std::error_code ec;
        std::filesystem::create_directories(path.substr(0, slash), ec);
    }
    std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!out.is_open())
    {
        Warning("Unable to write iff: %s", fileName.c_str());
        return false;
    }
    out.write(image.data(), static_cast<std::streamsize>(image.size()));
    return out.good();
}

bool CuiCachedAvatarManager::load(void *creature, std::string &planetOut, const NetworkId &id, const std::string &account, const std::string &clusterName)
{
    return loadFile(buildFileName(id, account, clusterName), creature, planetOut);
}

bool CuiCachedAvatarManager::save(void *creature, const std::string &planet, const NetworkId &id, const std::string &account, const std::string &clusterName)
{
    CachedData data;
    if (creature)
    {
        if (host().getObjectTemplateName)
            data.templateName = host().getObjectTemplateName(creature);
        normalizePath(data.templateName);
        if (host().getCustomizationData)
            data.customization = host().getCustomizationData(creature);
        if (host().getWornItems)
        {
            const std::vector<SwgCuiLoginHost::Services::WornItem> items = host().getWornItems(creature);
            for (size_t i = 0; i < items.size(); ++i)
            {
                CachedData::Item item;
                item.templateName = items[i].templateName;
                normalizePath(item.templateName);
                item.customization = items[i].customization;
                item.arrangement = items[i].arrangement;
                data.items.push_back(item);
            }
        }
        else
            SwgCuiLoginHost::reportUnimplemented("CuiCachedAvatarManager: walk the player's equipment");
    }
    data.planet = planet;
    return saveFile(buildFileName(id, account, clusterName), data);
}

std::string CuiCachedAvatarManager::getCachedPlanet(const NetworkId &id, const std::string &account, const std::string &clusterName)
{
    std::string planet;
    if (!load(nullptr, planet, id, account, clusterName))
        planet.clear();
    return planet;
}

bool CuiCachedAvatarManager::saveCurrentPlayer()
{
    // Game::getPlayerCreature: without a player object nothing is saved and the character list is not touched
    if (!host().getPlayerCreature)
    {
        SwgCuiLoginHost::reportUnimplemented("CuiCachedAvatarManager::saveCurrentPlayer: Game::getPlayerCreature (hook not installed)");
        return false;
    }
    void *const creature = host().getPlayerCreature();
    if (!creature)
        return false;
    if (!host().getPlayerLoginInfo)
    {
        SwgCuiLoginHost::reportUnimplemented("CuiCachedAvatarManager::saveCurrentPlayer: Game::getPlayerLoginInfo (hook not installed)");
        return false;
    }
    std::string account, cluster;
    int64_t idValue = 0;
    if (!host().getPlayerLoginInfo(account, cluster, idValue))
        return false;
    const std::string planet = host().getSceneId ? host().getSceneId() : std::string();
    const NetworkId id(idValue);
    const bool ok = save(creature, planet, id, account, cluster);
    const uint32_t clusterId = CuiLoginManager::getPreviousClusterId();
    setCharacterPlanet(clusterId, id, planet);
    setCharacterLastPlayed(clusterId, id);
    saveCharacterList();
    return ok;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void CuiCachedAvatarManager::setCharacter(uint32_t clusterId, const NetworkId &id, const Unicode::String &name, const std::string &planet)
{
    std::string clusterName;
    if (const CuiLoginManagerClusterInfo *const ci = CuiLoginManager::findClusterInfo(clusterId))
        clusterName = ci->name;
    Entry &e = s_entries[Key(clusterId, id.getValue())];
    e.name = name;
    e.clusterName = clusterName;
    e.planet = planet;
    e.lastPlayed = false;
}

void CuiCachedAvatarManager::removeCharacter(const NetworkId &id, uint32_t clusterId)
{
    s_entries.erase(Key(clusterId, id.getValue()));
}

void CuiCachedAvatarManager::setCharacterPlanet(uint32_t clusterId, const NetworkId &id, const std::string &planet)
{
    if (host().getSinglePlayer && host().getSinglePlayer())
        return;
    EntryMap::iterator it = s_entries.find(Key(clusterId, id.getValue()));
    if (it == s_entries.end())
    {
        Warning("CuiCachedAvatarManager setCharacterPlanet [%d] [%s] could not find character in list", static_cast<int>(clusterId), id.getValueString().c_str());
        return;
    }
    it->second.planet = planet;
}

void CuiCachedAvatarManager::setCharacterLastPlayed(uint32_t clusterId, const NetworkId &id)
{
    if (host().getSinglePlayer && host().getSinglePlayer())
        return;
    bool matched = false;
    for (EntryMap::iterator it = s_entries.begin(); it != s_entries.end(); ++it)
    {
        if (it->first.first == clusterId && it->first.second == id.getValue())
        {
            it->second.lastPlayed = true;
            matched = true;
        }
        else
            it->second.lastPlayed = false;
    }
    if (!matched)
        Warning("CuiCachedAvatarManager setCharacterLastPlayed [%d] [%s] could not find character in list", static_cast<int>(clusterId), id.getValueString().c_str());
}

std::string CuiCachedAvatarManager::getCharacterListFileName()
{
    return "characterlist_" + accountName() + ".txt";
}

std::string CuiCachedAvatarManager::buildCharacterListText()
{
    const std::string &launcherAvatar = SwgCuiLoginConfig::get().launcherAvatarName;
    std::string text;
    for (EntryMap::const_iterator it = s_entries.begin(); it != s_entries.end(); ++it)
    {
        const std::string narrowName = Unicode::wideToNarrow(it->second.name);
        bool match = false;
        if (!launcherAvatar.empty())
            match = launcherAvatar.size() >= narrowName.size() && std::memcmp(launcherAvatar.data(), narrowName.data(), narrowName.size()) == 0;
        char line[1024];
        std::snprintf(line, sizeof(line), "%s,%s (%s),%d,%d\n", it->second.clusterName.c_str(), narrowName.c_str(), it->second.clusterName.c_str(), match ? 1 : 0,
                      static_cast<int>(it->first.first));
        text += line;
    }
    return text;
}

void CuiCachedAvatarManager::saveCharacterList()
{
    const std::string fileName = getCharacterListFileName();
    const std::string text = buildCharacterListText();
    std::ofstream out(ioPath(fileName).c_str(), std::ios::binary | std::ios::trunc);
    if (!out.is_open())
    {
        Warning("CuiCachedAvatarManager::saveCharacterList () failed to open [%s]", fileName.c_str());
        return;
    }
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

const CuiCachedAvatarManager::EntryMap &CuiCachedAvatarManager::getEntries()
{
    return s_entries;
}

void CuiCachedAvatarManager::clear()
{
    s_entries.clear();
}
