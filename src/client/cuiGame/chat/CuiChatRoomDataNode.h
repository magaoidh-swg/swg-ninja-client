// CuiChatRoomDataNode.h -- one node of the chat room tree: a room (or a pure category such as "SWG" or "SWG.Bria") with its members, invitees,
// moderators and banned avatars.  The tree is keyed by the dotted room path ("SWG.Bria.Tatooine.Chat.myroom").
//
#ifndef SWG_CLIENT_CUIGAME_CHAT_CUICHATROOMDATANODE_H
#define SWG_CLIENT_CUIGAME_CHAT_CUICHATROOMDATANODE_H

#include "CuiChatAvatarId.h"
#include "GameMessageTypes.h"

#include <string>
#include <vector>

class CuiChatRoomDataNode
{
public:
    typedef std::vector<CuiChatRoomDataNode *> NodeVector;
    typedef std::vector<CuiChatAvatarId> AvatarVector;
    typedef std::vector<ChatAvatarId> PlainAvatarVector;

    enum AvatarListType
    {
        ALT_members,
        ALT_invitees,
        ALT_moderators,
        ALT_banned
    };

    std::string name;               // +0x00 the last component of the path
    ChatRoomData data;              // +0x0C
    CuiChatRoomDataNode *parent;    // +0x90

    CuiChatRoomDataNode();
    CuiChatRoomDataNode(CuiChatRoomDataNode *parent, const ChatRoomData &data);
    ~CuiChatRoomDataNode();

    CuiChatRoomDataNode *getOrCreateNode(const std::string &path);
    CuiChatRoomDataNode *getChild(const std::string &path);
    const CuiChatRoomDataNode *getChild(const std::string &path) const;
    CuiChatRoomDataNode *insertData(const ChatRoomData &data);

    bool setMember(const CuiChatAvatarId &avatarId, bool b);
    bool setInvitee(const CuiChatAvatarId &avatarId, bool b);
    bool setModerator(const CuiChatAvatarId &avatarId, bool b);
    bool setBanned(const CuiChatAvatarId &avatarId, bool b);

    const std::string &getFullPath() const;
    bool removeNode(CuiChatRoomDataNode &node);

    static void getParentString(const std::string &path, std::string &parentString);
    static void getBaseName(const std::string &path, std::string &baseName);
    static void getRootName(const std::string &path, std::string &rootname, std::string &subpath);

    const NodeVector &getChildren() const { return children; }
    const AvatarVector &getMembers() const { return members; }
    const AvatarVector &getInvitees() const { return invitees; }
    const AvatarVector &getModerators() const { return moderators; }
    const AvatarVector &getBanned() const { return banned; }
    const std::string &getLowerName() const { return lowerName; }

    void setMembers(const PlainAvatarVector &pav);
    void setInvitees(const PlainAvatarVector &pav);
    void setModerators(const PlainAvatarVector &pav);
    void setBanned(const PlainAvatarVector &pav);

    void invalidateRoom();
    void purge();

    // the avatar `name` ("[[game.]cluster.]name") in one of the lists; `avatar` receives the list's entry
    bool findAvatarInRoom(const std::string &avatarName, CuiChatAvatarId &avatar, AvatarListType list) const;

private:
    CuiChatRoomDataNode(const CuiChatRoomDataNode &);
    CuiChatRoomDataNode &operator=(const CuiChatRoomDataNode &);

    NodeVector children;            // +0x94
    AvatarVector members;           // +0xA0
    AvatarVector invitees;          // +0xAC
    AvatarVector moderators;        // +0xB8
    AvatarVector banned;            // +0xC4
    std::string lowerName;          // +0xD0
};

#endif
