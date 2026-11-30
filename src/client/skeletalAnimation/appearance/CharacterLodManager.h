// CharacterLodManager.h -- assigns a planned level of detail (and the skinning quality) to the characters rendered in the previous frame, nearest to the camera first.
//
#ifndef SWG_CLIENT_SKELETALANIMATION_APPEARANCE_CHARACTERLODMANAGER_H
#define SWG_CLIENT_SKELETALANIMATION_APPEARANCE_CHARACTERLODMANAGER_H

class Object;
class Vector;

class CharacterLodManager
{
public:
    typedef bool (*ManageLodCallback)(Object &object);   // true: the character takes part in the planning

    static void install();
    static void remove();
    static bool isInstalled();

    static void setManageLodCallback(ManageLodCallback callback);
    static void getConfiguration(bool &enabled, float &firstLodCount, int &everyOtherFrameSkinningCharacterCount, int &hardSkinningCharacterCount);
    static void setConfiguration(bool enabled, float firstLodCount, int everyOtherFrameSkinningCharacterCount, int hardSkinningCharacterCount);
    static bool isEnabled();

    static void addCharacter(Object *object);
    static void planNextFrame(const Vector &cameraPosition_w);

    // test support
    static int  getFirstAssignableLodIndex();
    static float getCharacterLodSum(int index);                                   // [index]
    static int  getPendingCharacterCount();

    static const int cs_characterLodSumEntryCount = 3;
};

#endif
