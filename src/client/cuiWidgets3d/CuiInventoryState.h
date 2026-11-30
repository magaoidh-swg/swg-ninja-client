// CuiInventoryState.h -- the per-character "which containers were open" state of the inventory screens, kept in a process-wide map and persisted as
//   profiles/<login id>/<cluster>/<player id>.inv   (an Iff: FORM INVS { FORM 0000 { CHUNK DATA { login id, cluster, player id, container id ... } } }).
#ifndef SWG_CLIENT_CUIWIDGETS3D_CUIINVENTORYSTATE_H
#define SWG_CLIENT_CUIWIDGETS3D_CUIINVENTORYSTATE_H

#include "CachedNetworkId.h"
#include "NetworkId.h"
#include "Watcher.h"

#include <map>
#include <string>
#include <vector>

class Object;

namespace CuiInventoryState
{
    // The map key (pair first, 0x20 bytes in the original: string +0, string +0xc, NetworkId +0x18).  Both strings are stored lower case.
    struct Key
    {
        std::string loginId;      // Game::getPlayerPath first output
        std::string cluster;      // its second output
        NetworkId id;
        bool operator<(const Key &rhs) const;
    };

    // pair second: +0 bool "needs saving", +4 vector<CachedNetworkId> (0x10 bytes per element in the original)
    struct Value
    {
        Value() : needsSave(false) {}
        bool needsSave;
        std::vector<CachedNetworkId> containers;
    };

    typedef std::map<Key, Value> StateMap;
    typedef std::vector<Watcher<Object>> ObjectWatcherVector;

    // The player identity of the running client.  getPlayerPath mirrors Game::getPlayerPath (false when there is no player; login id, cluster and the
    // player's NetworkId are filled in, the first two possibly empty); the default host reports no player.
    struct Host
    {
        Host() : getPlayerPath(nullptr), getPlayerId(nullptr) {}
        bool (*getPlayerPath)(std::string &loginId, std::string &cluster, NetworkId &id);
        // Game::getPlayer -> Object::getNetworkId; returns false when there is no player object
        bool (*getPlayerId)(NetworkId &id);
    };
    Host &host();

    // The key of the current player (prologue): getPlayerPath, the id of the player object when there is one, both strings lower cased.
    Key makeKey();

    void saveState(const ObjectWatcherVector &openContainers);
    void loadState(ObjectWatcherVector &openContainers);
    void save();

    bool buildFileName(const Key &key, std::string &fileName);

    // The .inv file image.  The reconstruction's Iff (src/shared/file) is read-only and the writer of the bound sharedFile library (Iff::insertForm / insertChunk /
    // write) cannot be linked next to it, so the byte image the writer produces is built directly
    //   "FORM" size "INVS" { "FORM" size "0000" { "DATA" size { loginId\0 cluster\0 player id\0 container id\0 ... } } }   (sizes big endian, no padding)
    std::vector<unsigned char> buildIffImage(const Key &key, const Value &value);
    // Iff::validateStructure: every block fits in its parent, forms are checked recursively
    bool validateIffStructure(const unsigned char *data, int length);
    // the version check: fills `value` from a validated image whose stored identity is `key`; false when the image is for another key
    enum ReadResult { RR_ok, RR_mismatch, RR_invalid, RR_notInventoryState };   // RR_invalid: INVS without "0000" (Warning); RR_notInventoryState: no INVS form (silent)
    ReadResult readIffImage(const std::vector<unsigned char> &image, const Key &key, Value &value);

    // the conversions (also used by the tests)
    void watchersToIds(const ObjectWatcherVector &watchers, std::vector<CachedNetworkId> &ids);
    void idsToWatchers(const std::vector<CachedNetworkId> &ids, ObjectWatcherVector &watchers);

    // test access to the process-wide map
    StateMap &stateMapForTesting();
    bool &needsSaveForTesting();
    void clearForTesting();
}

#endif
