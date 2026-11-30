// ClientImageDesignerManager.h -- the client side of the image designer: reads and writes the customization of a creature by customization name (morph sliders and
// palette indexes), reports the skill mods of a designer, hands out client-only network ids for the hair objects of the preview dolls, and keeps the creature scale in
// step with the scale morph parameter.
//
#ifndef SWG_CLIENT_GAME_IMAGEDESIGNER_CLIENTIMAGEDESIGNERMANAGER_H
#define SWG_CLIENT_GAME_IMAGEDESIGNER_CLIENTIMAGEDESIGNERMANAGER_H

#include "CustomizationManager.h"
#include "NetworkId.h"
#include "SharedImageDesignerManager.h"

#include <string>

class CreatureObject;
class CustomizationData;

class ClientImageDesignerManager
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    // moves the morph slider `customizationName` of the creature (value 0 .. 1; scale customizations change the creature scale through the scale message)
    static void setMorphCustomization(CreatureObject &creature, std::string const &customizationName, float value);
    // sets the palette index of `customizationName`, clamped to the range of the palette variable
    static void setIndexCustomization(CreatureObject &creature, std::string const &customizationName, int value);
    // the normalised value of the ranged variable (0 when the customization / variable does not exist)
    static float getMorphCustomization(CreatureObject &creature, std::string const &customizationName);
    // the palette index (0 when the customization / variable does not exist)
    static int getIndexCustomization(CreatureObject &creature, std::string const &customizationName);

    // the image designer skill mods of the designer object (all 0 when the object is not a creature)
    static SharedImageDesignerManager::SkillMods getSkillModsForDesigner(NetworkId const &designerId);

    // a network id in 1 .. 10,000,000 that is neither cached by the world snapshot nor the id of a live object
    static NetworkId getNextClientNetworkId();
    // test support: back to its initial value 1
    static void resetNextClientNetworkIdForTests();

    // the customization data to query for `customization`: the creature's, or the hair object's for a hair colour customization (NULL without hair).  The caller
    // owns one reference (CustomizationData::release).
    static CustomizationData *fetchCustomizationDataForCustomization(CreatureObject &creature, CustomizationManager::Customization const &customization);

private:
    ClientImageDesignerManager();
    ClientImageDesignerManager(ClientImageDesignerManager const &);
    ClientImageDesignerManager &operator=(ClientImageDesignerManager const &);
};

#endif
