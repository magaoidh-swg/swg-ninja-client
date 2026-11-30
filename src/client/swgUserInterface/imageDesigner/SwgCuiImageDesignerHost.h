// SwgCuiImageDesignerHost.h -- what the image designer windows (SwgCuiImageDesignerDesigner / SwgCuiImageDesignerRecipient) need from neighbours that are reconstructed
// by other packages or not at all yet.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_SWGCUIIMAGEDESIGNERHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_IMAGEDESIGNER_SWGCUIIMAGEDESIGNERHOST_H

#include "SharedImageDesignerManager.h"
#include "Unicode.h"

#include <functional>
#include <string>

class CreatureObject;
class Object;
class ObjControllerMessage;
class TangibleObject;

class SwgCuiImageDesignerHost
{
public:
    virtual ~SwgCuiImageDesignerHost() {}

    // ---- the player --------------------------------------------------------------------------------------------------------------------------------------
    virtual Object *getPlayer();                               // Game::getPlayer
    virtual CreatureObject *getPlayerCreature();               // Game::getPlayerCreature
    virtual bool getSinglePlayer();                            // Game::getSinglePlayer
    virtual int getRealSystemTime();                           // Os::getRealSystemTime (time(0))

    // ---- the paper dolls ---------------------------------------------------------------------------------------------------------------------------------
    // SwgCuiAvatarCreationHelper::duplicateCreatureWithClothesAndCustomization: a client-only copy of the creature with its worn items and customization data.  NULL
    // when the creation host (SwgCuiCreationHost services) has no creature factory bound.
    virtual CreatureObject *duplicateCreatureWithClothesAndCustomization(CreatureObject &source);
    // CuiCharacterHairManager::replaceHair (doll, new hair or NULL, delete the old hair object)
    virtual void replaceHair(CreatureObject &doll, TangibleObject *newHair, bool deleteOldHair);
    // the destructor code of both windows: every object in the slotted container of the doll is deleted, then the doll itself
    virtual void destroyDoll(CreatureObject *doll);
    // SkeletalAppearance2::setDetailLevel(0) on the appearance of the doll (Appearance::asSkeletalAppearance2, vtable +0x78)
    virtual void setDollMaximumDetail(CreatureObject &doll);

    // ---- messages and state the windows raise ------------------------------------------------------------------------------------------------------
    virtual bool isInCombat(CreatureObject &creature);                         // CuiCombatManager::isInCombat (creature, CachedNetworkId target)
    virtual void showInfoBox(const Unicode::String &text);                     // CuiMessageBox::createInfoBox, modal
    virtual void sendSystemMessage(const Unicode::String &text, bool chatBoxOnly = false);   // CuiSystemMessageManager::sendFakeSystemMessage
    virtual bool getPlayerMoney(int &cash, int &bank);                         // PlayerMoneyManagerClient::getPlayerMoney
    // SkillManager::getInstance.getSkill("social_imagedesigner_novice"): false when the skill exists and the player does not have it (CreatureObject::hasSkill)
    virtual bool hasNoviceImageDesignerSkill(CreatureObject &player);

    // ---- the controller message (message 0x238 ImageDesignChange / 0x239 ImageDesignReject, flags 0x23) -----------------------------------------------------------
    virtual void sendImageDesignMessage(Object &sender, int messageId, ImageDesignChangeFields const &fields);
    typedef std::function<void(ObjControllerMessage const &)> SendSink;
    static void setSendSink(SendSink const &sink);

    static void unimplemented(const char *what);   // logs "UNIMPLEMENTED: <what>" once per distinct text
    static void setHost(SwgCuiImageDesignerHost *host);
    static SwgCuiImageDesignerHost &get();         // the installed host, else the default
};

#endif
