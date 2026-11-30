// CuiCachedAvatarManager.h -- the local cache of the account's characters: the per-account "characterlist_<account>.txt" the launcher reads and the per-character
// "profiles/<account>/<cluster>/<networkId>.ca" Cached Avatar Data files (an IFF with the planet and the worn equipment) that let the character-select screen show
// the avatar without logging in.
//
// Globals: character map (std::map<pair<cluster, networkId>, Entry>, node = 0x48 bytes: key at +0x10, name (Unicode) +0x20, cluster name +0x2c, planet
// 0x38, selected flag +0x44), dirty flag, "profiles/", ".ca", line buffer (1024 bytes).
//
// What is NOT implemented here: reading the equipment of a cached avatar needs the object system (ObjectTemplateList::fetch + container transfer): it goes through
// SwgCuiLoginHost::Services::equipWornItem / getWornItems, which log UNIMPLEMENTED when the application does not install them.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CUICACHEDAVATARMANAGER_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CUICACHEDAVATARMANAGER_H

#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace CuiCachedAvatarManager
{
    // the IFF tags of the Cached Avatar Data file: FORM CADF { FORM 0000 { CHUNK DATA, CHUNK PLAN, FORM WEAR { CHUNK ITEM * } } }
    enum Tags : uint32_t
    {
        TAG_CADF = 0x43414446,       // 'CADF'
        TAG_0000 = 0x30303030,       // '0000'
        TAG_DATA = 0x44415441,       // 'DATA'
        TAG_PLAN = 0x504c414e,       // 'PLAN'
        TAG_WEAR = 0x57454152,       // 'WEAR'
        TAG_ITEM = 0x4954454d        // 'ITEM'
    };

    typedef std::pair<uint32_t, int64_t> Key;       // (cluster id, network id)

    struct Entry
    {
        Unicode::String name;             // +0x20
        std::string clusterName;          // +0x2c (the cluster's name when the entry was registered)
        std::string planet;               // +0x38 ("" until the avatar has been played)
        bool lastPlayed;                  // +0x44 (set by setCharacterLastPlayed: the launcher's "selected" flag)
        Entry() : lastPlayed(false) {}
    };
    typedef std::map<Key, Entry> EntryMap;

    void install();
    void remove();
    bool isInstalled();
    // onPlayerSetup (connected by install to CreatureObject PlayerSetup): dirty.  onAddedToContainer (connected to ClientObject AddedToContainer, whose payload's first object is the container):
    // dirty when `containerIsLocalPlayer` (the container is the local player: its equipment / inventory changed).
    void onPlayerSetup();
    void onAddedToContainer(bool containerIsLocalPlayer);
    bool isDirty();
    void setDirty(bool dirty);
    void update();                                                      // saveCurrentPlayer once when dirty

    // ---- file names -------------------------------------------------------------------------------------------------------------------------------------
    // "profiles/" + account + "/" + clusterName + "/" + id + ".ca", used verbatim (does NOT: only the template names
    // written into / compared with the file are normalized)
    std::string buildFileName(const NetworkId &id, const std::string &account, const std::string &clusterName);
    void normalizePath(std::string &path);                              // backslashes turned into slashes, truncated at the first "//"
    // builds the name, discards it and returns false (both exits are "xor al, al"); the original has no callers
    bool getFileName(const NetworkId &id, const std::string &account, const std::string &clusterName);

    // Directory the relative "profiles/..." / "characterlist_*.txt" paths are resolved against for file access ("" = the working directory, as the original).
    void setRootDirectory(const std::string &root);
    std::string getRootDirectory();

    // ---- Cached Avatar Data file ------------------------------------------------------------------------------------------------------------------------
    struct CachedData
    {
        std::string templateName;         // DATA string 1
        std::string customization;        // DATA string 2
        std::string planet;               // PLAN
        struct Item { std::string templateName; std::string customization; int32_t arrangement; Item() : arrangement(0) {} };
        std::vector<Item> items;          // WEAR / ITEM *
    };
    // reads the file; false (with the Warning of the original) when it does not exist, is not an IFF, is not a CADF form or has another
    // version.  `creature` (may be null) receives the customization and the equipment through the host hooks as.
    bool loadFile(const std::string &fileName, void *creature, std::string &planetOut, CachedData *dataOut = nullptr);
    // writes the file (creating its directory); false with the Warning of the original on failure
    bool saveFile(const std::string &fileName, const CachedData &data);
    // load for a character; save for a character
    bool load(void *creature, std::string &planetOut, const NetworkId &id, const std::string &account, const std::string &clusterName);
    bool save(void *creature, const std::string &planet, const NetworkId &id, const std::string &account, const std::string &clusterName);
    // the planet stored in the character's cached file ("" when there is none)
    std::string getCachedPlanet(const NetworkId &id, const std::string &account, const std::string &clusterName);
    bool saveCurrentPlayer();

    // ---- character list ---------------------------------------------------------------------------------------------------------------------------------
    // inserts or overwrites the entry of (clusterId, id); the cluster name is taken from CuiLoginManager's cluster info (""), `lastPlayed` is cleared
    void setCharacter(uint32_t clusterId, const NetworkId &id, const Unicode::String &name, const std::string &planet);
    void removeCharacter(const NetworkId &id, uint32_t clusterId);      // erases the entry; the file stays
    void setCharacterPlanet(uint32_t clusterId, const NetworkId &id, const std::string &planet);   // Warning when unknown; nothing in single player
    void setCharacterLastPlayed(uint32_t clusterId, const NetworkId &id);                          // flag on the matching entry, off on the others
    void saveCharacterList();
    // the text writes (one line per entry: "<cluster>,<name> (<cluster>),<1 if it is the launcher's avatar>,<clusterId>\n")
    std::string buildCharacterListText();
    std::string getCharacterListFileName();                             // "characterlist_" + account + ".txt"
    const EntryMap &getEntries();
    void clear();
}

#endif
