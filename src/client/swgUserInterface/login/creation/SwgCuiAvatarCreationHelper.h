// SwgCuiAvatarCreationHelper.h -- the state and the network side of character creation: the creature being customised (plus the pool of duplicates the profession
// and appearance screens show side by side), the chosen profession / starting planet / biography, ClientCreateCharacter, the random name request and the
// create / failed / random name replies.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARCREATIONHELPER_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARCREATIONHELPER_H

#include "Unicode.h"

#include <cstdint>
#include <string>
#include <vector>

class StringId;
namespace MessageDispatch
{
    class Receiver;
}

class SwgCuiAvatarCreationHelper
{
public:
    // The messages the helper emits (process-wide MessageDispatch::Transceivers keyed by these tags).  CreationFinished and Aborted carry a bool; RandomNameChanged
    // carries the new name.
    struct Messages
    {
        struct CreationFinished {};                  // Transceiver<bool, ...>  vtable
        struct Aborted {};                           // Transceiver<bool, ...>  vtable
        struct RandomNameChanged                     // Transceiver<const Unicode::String &, ...>
        {
            typedef Unicode::String Payload;
        };
    };

    typedef std::vector<void *> CreatureVector;      // CreatureObject *

    static void install();
    static void remove();
    static bool isInstalled();

    // single player starts the scene; otherwise sends ClientCreateCharacter and opens the "please wait" box.  Returns true only when the scene started.
    static bool finishCreation(bool automatic = false);

    static void *setCreature(void *creature);                                 // returns the previous creature; the creature joins the pool
    static void *getCreature();
    static void *duplicateCreature(const void *base);
    static void *duplicateCreatureWithClothesAndCustomization(const void *base);

    static const std::string &getProfession();
    static void setProfession(const std::string &profession);

    static const std::string &getStartingPlanet();                            // (a global read, no function of its own)
    static void setStartingPlanet(const std::string &planet);

    static void getCreaturesFromPool(CreatureVector &creatures, int count);
    static void purgePool(bool andThePedestalToo = false);
    static void purgeExtraPoolMembers();
    static void onCompleted(bool success, int64_t networkId);

    static void requestRandomName(bool showDialog);
    static const Unicode::String &getRandomName();
    static void onRandomNameReceived(const std::string &serverTemplateName, const Unicode::String &name, const StringId &errorMessage);

    static bool getCreatureCustomized();
    static void setCreatureCustomized(bool b);

    static void setBiography(const Unicode::String &biography);
    static const Unicode::String &getBiography();

    static bool wasLastCreationAutomatic(Unicode::String &name);

    static void *getPedestal();
    static float getPedestalOffsetFromTop();                                  // -0.102509

    static bool areAllDetailLevelsAvailable(void *creature);

    static bool isCreatingJedi();
    static void setCreatingJedi(bool b);

    static void restartMusic(bool onlyIfNotPlaying);
    static void stopMusic(float fadeout, bool restartMainMusic);

    static std::string convertSharedToServer(const std::string &objectTemplateName);

    // ---- test / host views ---------------------------------------------------------------------------------------------------------------------------------
    // The reaction to a message the game network delivers: the Listener of the original, a MessageDispatch::Receiver connected to ClientCreateCharacterSuccess /
    // ClientCreateCharacterFailed / ClientRandomNameResponse and to the message box messages.  `receiver()` is that Receiver (null while not installed).
    static MessageDispatch::Receiver *receiver();
    static void *getWaitingBox(int which);                                    // 0 = the create box, 1 = the random name box
    static bool isWaitingForCreation();
    static int getPoolSize();
};

#endif
