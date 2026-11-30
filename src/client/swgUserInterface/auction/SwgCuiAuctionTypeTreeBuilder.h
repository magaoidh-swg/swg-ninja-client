// SwgCuiAuctionTypeTreeBuilder.h -- fills the data source tree behind the object type tree of the bazaar filter ("treeTypes"): one node per GameObjectTypes category with its sub types,
// and under every sub type the item types the server told us about (AuctionManagerClient::getItemTypeNameList).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONTYPETREEBUILDER_H
#define SWG_CLIENT_SWGUSERINTERFACE_AUCTION_SWGCUIAUCTIONTYPETREEBUILDER_H

#include <vector>

class UIDataSourceContainer;

namespace SwgCuiAuctionTypeTreeBuilder
{
    // the top level nodes (and the "All" node first when includeAllNode)
    void buildTree(UIDataSourceContainer &root, bool includeAllNode);

    // the sub types of `gameObjectType` and the item types of the server list under `node`
    void buildSubtree(UIDataSourceContainer &node, int gameObjectType);

    // the sorted vector (always empty in this build)
    const std::vector<int> &getAlwaysListedTypes();

    // GameObjectTypes::isTypeOf lives in game/object/GameObjectTypes.h; is `(char)type != 0`
    inline bool isSubType(int gameObjectType) { return static_cast<char>(gameObjectType) != 0; }
}

#endif
