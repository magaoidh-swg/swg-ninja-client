// SwgCuiAuctionTypeTreeBuilder.cpp -- see SwgCuiAuctionTypeTreeBuilder.h.
#include "SwgCuiAuctionTypeTreeBuilder.h"

#include "AuctionManagerClient.h"
#include "GameObjectTypes.h"
#include "SwgCuiAuctionFilter.h"
#include "SwgCuiAuctionHost.h"
#include "UIBaseObject.h"
#include "UIDataSourceContainer.h"
#include "UIString.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <set>
#include <string>
#include <utility>

namespace
{
    // an entry of the original's set: ((localized name, crc), (game object type, name))
    typedef std::pair<std::pair<Unicode::String, int>, std::pair<int, std::string> > Entry;
    typedef std::set<Entry> EntrySet;

    const UILowerString &propertyText() { static const UILowerString s_property("Text"); return s_property; }
    const UILowerString &propertyItemGot() { static const UILowerString s_property("ItemGot"); return s_property; }
    const UILowerString &propertyItemTemplateCrc() { static const UILowerString s_property("ItemTemplateCrc"); return s_property; }

    std::vector<int> s_alwaysListedTypes;

    // the lower bound test of the original (over a sorted vector): true when `type` is one of the values
    bool contains(const std::vector<int> &sorted, int type)
    {
        const std::vector<int>::const_iterator it = std::lower_bound(sorted.begin(), sorted.end(), type);
        return it != sorted.end() && *it <= type;
    }

    UIDataSourceContainer *addNode(UIDataSourceContainer &parent, const std::string &name, const Unicode::String &text, int got)
    {
        UIDataSourceContainer *const node = new UIDataSourceContainer;
        parent.AddChild(node);                                                 // vtable +0x40
        node->SetName(name);
        node->SetProperty(propertyText(), text);                               // vtable +0x2c
        node->SetPropertyInteger(propertyItemGot(), got);
        return node;
    }
}

const std::vector<int> &SwgCuiAuctionTypeTreeBuilder::getAlwaysListedTypes()
{
    return s_alwaysListedTypes;
}

void SwgCuiAuctionTypeTreeBuilder::buildSubtree(UIDataSourceContainer &node, int parentType)
{
    const std::vector<int> &excluded = SwgCuiAuctionFilter::getExcludedObjectTypes();
    const std::vector<int> &alwaysListed = getAlwaysListedTypes();
    SwgCuiAuctionHost &host = SwgCuiAuctionHost::get();

    EntrySet entries;

    const std::vector<int> types = host.getGameObjectTypeKeys();
    for (std::vector<int>::const_iterator it = types.begin(); it != types.end(); ++it)
    {
        const int type = *it;
        if (type == parentType || !GameObjectTypes::isTypeOf(static_cast<unsigned int>(type), static_cast<unsigned int>(parentType)))
            continue;
        if (contains(excluded, type) || contains(alwaysListed, type))
            continue;
        const int category = static_cast<int>(static_cast<unsigned int>(type) & 0xffffff00u);
        if (category != type && (contains(excluded, category) || contains(alwaysListed, type)))
            continue;
        entries.insert(Entry(std::make_pair(host.getGameObjectTypeLocalizedName(type), 0), std::make_pair(type, host.getGameObjectTypeName(type))));
    }

    // the item types the server listed for this category
    const AuctionManagerClient::ItemTypeNameList &itemTypes = AuctionManagerClient::getItemTypeNameList(parentType);
    for (AuctionManagerClient::ItemTypeNameList::const_iterator it = itemTypes.begin(); it != itemTypes.end(); ++it)
        entries.insert(Entry(std::make_pair(it->first, it->second.first), std::make_pair(parentType, it->second.second)));

    for (EntrySet::const_iterator it = entries.begin(); it != entries.end(); ++it)
    {
        const int crc = it->first.second;
        const int got = it->second.first;
        UIDataSourceContainer *const child = addNode(node, it->second.second, it->first.first, got);
        if (crc != 0)
        {
            child->SetPropertyInteger(propertyItemTemplateCrc(), crc);                                  // a server item type: no further children
        }
        else
        {
            // a game object type: the item types of the server for it
            const AuctionManagerClient::ItemTypeNameList &leaves = AuctionManagerClient::getItemTypeNameList(got);
            for (AuctionManagerClient::ItemTypeNameList::const_iterator leaf = leaves.begin(); leaf != leaves.end(); ++leaf)
            {
                UIDataSourceContainer *const leafNode = addNode(*child, leaf->second.second, leaf->first, got);
                leafNode->SetPropertyInteger(propertyItemTemplateCrc(), leaf->second.first);
            }
        }
    }
}

void SwgCuiAuctionTypeTreeBuilder::buildTree(UIDataSourceContainer &root, bool includeAllNode)
{
    const std::vector<int> &excluded = SwgCuiAuctionFilter::getExcludedObjectTypes();
    const std::vector<int> &alwaysListed = getAlwaysListedTypes();
    SwgCuiAuctionHost &host = SwgCuiAuctionHost::get();

    typedef std::set<std::pair<Unicode::String, int> > TopSet;       // (localized name, type)
    TopSet top;
    const std::vector<int> types = host.getGameObjectTypeKeys();
    for (std::vector<int>::const_iterator it = types.begin(); it != types.end(); ++it)
    {
        const int type = *it;
        if ((!isSubType(type) || contains(alwaysListed, type)) && !contains(excluded, type))
            top.insert(std::make_pair(host.getGameObjectTypeLocalizedName(type), type));
    }

    if (includeAllNode)
        addNode(root, host.getGameObjectTypeName(0), UIUnicode::narrowToWide(std::string("All")), 0);

    for (TopSet::const_iterator it = top.begin(); it != top.end(); ++it)
    {
        const int type = it->second;
        UIDataSourceContainer *const node = addNode(root, host.getGameObjectTypeName(type), it->first, type);
        if (type != 0 && !isSubType(type))
            buildSubtree(*node, type);
    }
}
