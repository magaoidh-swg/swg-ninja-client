// CuiChatRoomDataNode.cpp -- see CuiChatRoomDataNode.h.
#include "CuiChatRoomDataNode.h"

#include "Fatal.h"
#include "StlportSort.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <string.h>

namespace
{
    // add (b) or remove (!b) `avatarId`; the list is std::sort-ed (operator<) after an insertion.  true when the list changed.
    bool setAvatarInList(const CuiChatAvatarId &avatarId, bool b, CuiChatRoomDataNode::AvatarVector &av)
    {
        // the search is std::find with (case-insensitive equality)
        const CuiChatRoomDataNode::AvatarVector::iterator it = std::find(av.begin(), av.end(), avatarId);

        if (b)
        {
            if (it != av.end())
                return false;
            av.push_back(avatarId);
            std::sort(av.begin(), av.end());
        }
        else
        {
            if (it == av.end())
                return false;
            av.erase(it);
        }
        return true;
    }

    // the list entry equal to `id`; or, when `id` has no game, the entry with the same name (and the same cluster when `id` names one)
    bool findAvatarInList(const CuiChatAvatarId &id, CuiChatAvatarId &avatar, const CuiChatRoomDataNode::AvatarVector &av)
    {
        for (CuiChatRoomDataNode::AvatarVector::const_iterator it = av.begin(); it != av.end(); ++it)
        {
            const CuiChatAvatarId &avatarInList = *it;

            if (id == avatarInList)
            {
                avatar = avatarInList;
                return true;
            }

            if (id.chatId.game.empty())
            {
                if (_stricmp(id.chatId.name.c_str(), avatarInList.chatId.name.c_str()) == 0)
                {
                    if (id.chatId.galaxy.empty() || _stricmp(id.chatId.galaxy.c_str(), avatarInList.chatId.galaxy.c_str()) == 0)
                    {
                        avatar = avatarInList;
                        return true;
                    }
                }
            }
        }
        return false;
    }

    // replace the list by the plain ids (NetworkId::cms_invalid) and sort it
    void setAvatarList(const CuiChatRoomDataNode::PlainAvatarVector &pav, CuiChatRoomDataNode::AvatarVector &av)
    {
        av.clear();
        av.reserve(pav.size());
        for (CuiChatRoomDataNode::PlainAvatarVector::const_iterator it = pav.begin(); it != pav.end(); ++it)
            av.push_back(CuiChatAvatarId(*it, NetworkId::cms_invalid));
        std::sort(av.begin(), av.end());
    }

    // std::sort(children, NodeSortComparator) (the comparison is std::string operator< on lowerName; called from
    // the constructor).  STLport's introsort: up to 16 children an insertion sort, above that the median of three partition, so children whose lower
    // names are equal ("Foo" and "foo") keep the order of this algorithm only.  StlportSort::sort (the original's algorithm)
    // is used instead of std::stable_sort, which ordered such children differently above 16 children.
    void sortChildren(CuiChatRoomDataNode::NodeVector &children)
    {
        if (children.empty())
            return;
        CuiChatRoomDataNode **const first = children.data();
        StlportSort::sort(first, first + children.size(),
                          [](const CuiChatRoomDataNode *left, const CuiChatRoomDataNode *right) { return left->getLowerName() < right->getLowerName(); });
    }
}

// the root and the default-constructed nodes: empty name, default ChatRoomData, no parent
CuiChatRoomDataNode::CuiChatRoomDataNode() : name(), data(), parent(nullptr), children(), members(), invitees(), moderators(), banned(), lowerName()
{
    data.owner = CuiChatRoomAvatar::empty();
    data.creator = CuiChatRoomAvatar::empty();
}

CuiChatRoomDataNode::CuiChatRoomDataNode(CuiChatRoomDataNode *_parent, const ChatRoomData &_data)
    : name(), data(_data), parent(_parent), children(), members(), invitees(), moderators(), banned(), lowerName()
{
    getBaseName(_data.path, name);
    lowerName = Unicode::toLower(name);

    if (_parent)
    {
        // the original returns early (the node is NOT added) when the parent already has a child of that name: tests first
        if (!name.empty() && _parent->getChild(name))
            return;

        _parent->children.push_back(this);
        sortChildren(_parent->children);
    }
}

// purge, then the members
CuiChatRoomDataNode::~CuiChatRoomDataNode() { purge(); }

// delete every child (the destructor of the child purges its subtree), forget them
void CuiChatRoomDataNode::purge()
{
    for (NodeVector::iterator it = children.begin(); it != children.end(); ++it)
    {
        CuiChatRoomDataNode *const child = *it;
        if (child)
            delete child;
    }
    children.clear();
}

CuiChatRoomDataNode *CuiChatRoomDataNode::insertData(const ChatRoomData &d)
{
    std::string parentPath;
    getParentString(d.path, parentPath);

    CuiChatRoomDataNode *const parentNode = getOrCreateNode(parentPath);

    std::string basename;
    getBaseName(d.path, basename);

    CuiChatRoomDataNode *child = parentNode->getChild(basename);
    if (child)
    {
        child->data = d;
        child->name = basename;
        child->lowerName = Unicode::toLower(basename);
    }
    else
        child = new CuiChatRoomDataNode(parentNode, d);

    return child;
}

// the path up to (not including) the last '.'; empty when there is none or when it is the first character
void CuiChatRoomDataNode::getParentString(const std::string &path, std::string &parentString)
{
    const size_t lastDot = path.rfind('.');
    if (lastDot != std::string::npos && lastDot > 0)
        parentString = path.substr(0, lastDot);
    else
        parentString.clear();
}

CuiChatRoomDataNode *CuiChatRoomDataNode::getOrCreateNode(const std::string &path)
{
    if (path == data.path)
        return this;

    std::string parentPath;
    getParentString(path, parentPath);

    CuiChatRoomDataNode *const parentNode = getOrCreateNode(parentPath);

    std::string basename;
    getBaseName(path, basename);

    CuiChatRoomDataNode *child = parentNode->getChild(basename);
    if (!child)
    {
        ChatRoomData empty;
        empty.owner = CuiChatRoomAvatar::empty();
        empty.creator = CuiChatRoomAvatar::empty();
        child = new CuiChatRoomDataNode(parentNode, empty);     // the name is still empty here: the child is appended and sorted among the unnamed ones
        child->data.path = path;
        child->name = basename;
        child->lowerName = Unicode::toLower(basename);
    }
    return child;
}

// the text after the last '.', or the whole path
void CuiChatRoomDataNode::getBaseName(const std::string &path, std::string &baseName)
{
    const size_t lastDot = path.rfind('.');
    if (lastDot != std::string::npos)
        baseName = path.substr(lastDot + 1);
    else
        baseName = path;
}

// split at the FIRST '.'
void CuiChatRoomDataNode::getRootName(const std::string &path, std::string &rootname, std::string &subpath)
{
    const size_t firstDot = path.find('.');
    rootname = path.substr(0, firstDot);

    if (firstDot != std::string::npos)
        subpath = path.substr(firstDot + 1);
    else
        subpath.clear();
}

// walk the dotted path through the children by lower-cased name; the empty path is this node
CuiChatRoomDataNode *CuiChatRoomDataNode::getChild(const std::string &path)
{
    if (path.empty())
        return this;

    std::string rootname;
    std::string subpath;
    getRootName(path, rootname, subpath);

    const std::string lowerRootname = Unicode::toLower(rootname);

    for (NodeVector::iterator it = children.begin(); it != children.end(); ++it)
    {
        CuiChatRoomDataNode *const node = *it;
        if (node->lowerName == lowerRootname)
            return node->getChild(subpath);
    }
    return nullptr;
}

const CuiChatRoomDataNode *CuiChatRoomDataNode::getChild(const std::string &path) const { return const_cast<CuiChatRoomDataNode *>(this)->getChild(path); }

const std::string &CuiChatRoomDataNode::getFullPath() const { return data.path; }

bool CuiChatRoomDataNode::removeNode(CuiChatRoomDataNode &node)
{
    const NodeVector::iterator it = std::find(children.begin(), children.end(), &node);
    if (it != children.end())
    {
        children.erase(it);
        node.parent = nullptr;
        return true;
    }

    Warning("removeNode invalid child");
    return false;
}

bool CuiChatRoomDataNode::setMember(const CuiChatAvatarId &avatarId, bool b) { return setAvatarInList(avatarId, b, members); }
bool CuiChatRoomDataNode::setInvitee(const CuiChatAvatarId &avatarId, bool b) { return setAvatarInList(avatarId, b, invitees); }
bool CuiChatRoomDataNode::setModerator(const CuiChatAvatarId &avatarId, bool b) { return setAvatarInList(avatarId, b, moderators); }
bool CuiChatRoomDataNode::setBanned(const CuiChatAvatarId &avatarId, bool b) { return setAvatarInList(avatarId, b, banned); }

bool CuiChatRoomDataNode::findAvatarInRoom(const std::string &avatarName, CuiChatAvatarId &avatar, AvatarListType list) const
{
    // the id is parsed from the typed text (no defaults filled in) and wrapped without a NetworkId
    const CuiChatAvatarId id = CuiChatAvatarId(CuiChatRoomAvatar::fromString(avatarName));

    const AvatarVector *searched = nullptr;
    switch (list)
    {
    case ALT_members: searched = &members; break;
    case ALT_invitees: searched = &invitees; break;
    case ALT_moderators: searched = &moderators; break;
    case ALT_banned: searched = &banned; break;
    }
    return searched && findAvatarInList(id, avatar, *searched);
}

void CuiChatRoomDataNode::setMembers(const PlainAvatarVector &pav) { setAvatarList(pav, members); }
void CuiChatRoomDataNode::setInvitees(const PlainAvatarVector &pav) { setAvatarList(pav, invitees); }
void CuiChatRoomDataNode::setModerators(const PlainAvatarVector &pav) { setAvatarList(pav, moderators); }
void CuiChatRoomDataNode::setBanned(const PlainAvatarVector &pav) { setAvatarList(pav, banned); }

// the room is gone but it still has children: keep the path, drop everything else
void CuiChatRoomDataNode::invalidateRoom()
{
    data.roomId = 0;
    members.clear();
    invitees.clear();
    moderators.clear();
    banned.clear();
    data.owner = CuiChatRoomAvatar::empty();
    data.creator = CuiChatRoomAvatar::empty();
    data.title.clear();
    data.moderators.clear();
    data.invitees.clear();
}
