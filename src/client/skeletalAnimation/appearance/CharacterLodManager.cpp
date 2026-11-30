// CharacterLodManager.cpp -- see CharacterLodManager.h.
#include "CharacterLodManager.h"

#include "Appearance.h"
#include "ConfigClientSkeletalAnimation.h"
#include "ExitChain.h"
#include "Object.h"
#include "SkeletalAppearance2.h"
#include "Vector.h"

#include <cmath>
#include <map>
#include <vector>

namespace
{
    bool s_installed = false;
    CharacterLodManager::ManageLodCallback s_manageLodCallback = nullptr;
    std::vector<Watcher<Object> > s_characters;                            // ObjectWatcherList: a vector of object watchers
    std::multimap<float, Object *> s_charactersByDistanceSquared;
    bool s_isEnabled = false;
    float s_firstLodCount = 0.0f;
    int s_firstAssignableLodIndex = 0;
    int s_everyOtherFrameSkinningCharacterCount = 0;
    int s_hardSkinningCharacterCount = 0;
    float s_characterLodSumTable[CharacterLodManager::cs_characterLodSumEntryCount] = {0.0f, 0.0f, 0.0f};

    void computeCharacterLodSumTable()
    {
        float lodAllowCount = s_firstLodCount;
        float allowSum = lodAllowCount;
        s_characterLodSumTable[0] = static_cast<float>(std::floor(static_cast<double>(allowSum)));
        for (int i = 1; i < CharacterLodManager::cs_characterLodSumEntryCount; ++i)
        {
            lodAllowCount = static_cast<float>(static_cast<double>(lodAllowCount) + static_cast<double>(lodAllowCount));
            const double sum = static_cast<double>(allowSum) + static_cast<double>(lodAllowCount);   // x87: the floor sees this value, the float below only the stored sum
            allowSum = static_cast<float>(sum);
            s_characterLodSumTable[i] = static_cast<float>(std::floor(sum));
        }

        s_firstAssignableLodIndex = 0;
        while (s_firstAssignableLodIndex < CharacterLodManager::cs_characterLodSumEntryCount && !(s_characterLodSumTable[s_firstAssignableLodIndex] > 0.0f))
            ++s_firstAssignableLodIndex;
    }
}

void CharacterLodManager::install()
{
    setConfiguration(ConfigClientSkeletalAnimation::getLodManagerEnable(), ConfigClientSkeletalAnimation::getLodManagerFirstLodCount(),
                     ConfigClientSkeletalAnimation::getLodManagerEveryOtherFrameSkinningCharacterCount(), ConfigClientSkeletalAnimation::getLodManagerHardSkinningCharacterCount());
    s_installed = true;
    ExitChain::add(CharacterLodManager::remove, "CharacterLodManager");
}

void CharacterLodManager::remove()
{
    s_installed = false;
    s_characters.clear();
    s_charactersByDistanceSquared.clear();
    s_manageLodCallback = nullptr;
}

bool CharacterLodManager::isInstalled() { return s_installed; }

void CharacterLodManager::setManageLodCallback(ManageLodCallback callback) { s_manageLodCallback = callback; }

void CharacterLodManager::getConfiguration(bool &enabled, float &firstLodCount, int &everyOtherFrameSkinningCharacterCount, int &hardSkinningCharacterCount)
{
    enabled = s_isEnabled;
    firstLodCount = s_firstLodCount;
    everyOtherFrameSkinningCharacterCount = s_everyOtherFrameSkinningCharacterCount;
    hardSkinningCharacterCount = s_hardSkinningCharacterCount;
}

void CharacterLodManager::setConfiguration(bool enabled, float firstLodCount, int everyOtherFrameSkinningCharacterCount, int hardSkinningCharacterCount)
{
    s_firstLodCount = firstLodCount;
    s_isEnabled = enabled;
    s_everyOtherFrameSkinningCharacterCount = everyOtherFrameSkinningCharacterCount;
    s_hardSkinningCharacterCount = hardSkinningCharacterCount;
    if (enabled)
        computeCharacterLodSumTable();
}

bool CharacterLodManager::isEnabled() { return s_isEnabled; }

void CharacterLodManager::addCharacter(Object *object) { s_characters.push_back(Watcher<Object>(object)); }

void CharacterLodManager::planNextFrame(const Vector &cameraPosition_w)
{
    // sort the characters submitted since the last plan by their squared distance from the camera (a multimap: equal distances keep their submission order)
    const size_t objectCount = s_characters.size();
    for (size_t i = 0; i < objectCount; ++i)
    {
        Object *const object = s_characters[i].getPointer();
        if (object && s_manageLodCallback && s_manageLodCallback(*object))
        {
            const Transform &transform = object->getTransform_o2w();
            const double dx = static_cast<double>(cameraPosition_w.x) - static_cast<double>(transform.getPosition_p().x);
            const double dy = static_cast<double>(cameraPosition_w.y) - static_cast<double>(transform.getPosition_p().y);
            const double dz = static_cast<double>(cameraPosition_w.z) - static_cast<double>(transform.getPosition_p().z);
            const float separationSquared = static_cast<float>(dx * dx + dy * dy + dz * dz);
            s_charactersByDistanceSquared.insert(std::make_pair(separationSquared, object));
        }
    }
    s_characters.clear();

    int currentAssignedLodIndex = s_firstAssignableLodIndex;
    int assignedCount = 0;
    for (std::multimap<float, Object *>::iterator it = s_charactersByDistanceSquared.begin(); it != s_charactersByDistanceSquared.end(); ++it)
    {
        Appearance *const baseAppearance = it->second->getAppearance();   // (the original dereferences it without a check)
        SkeletalAppearance2 *const appearance = baseAppearance ? static_cast<SkeletalAppearance2 *>(baseAppearance->asSkeletalAppearance2()) : nullptr;
        if (appearance)
        {
            ++assignedCount;
            const int lastLod = appearance->getDetailLevelCount() - 1;
            appearance->setPlannedLodIndex(currentAssignedLodIndex < lastLod ? currentAssignedLodIndex : lastLod);
            appearance->setEveryOtherFrameSkinningEnabled(s_everyOtherFrameSkinningCharacterCount <= assignedCount);
            appearance->setForceHardSkinningEnabled(s_hardSkinningCharacterCount <= assignedCount);

            if (currentAssignedLodIndex < cs_characterLodSumEntryCount && s_characterLodSumTable[currentAssignedLodIndex] <= static_cast<float>(assignedCount))
                ++currentAssignedLodIndex;
        }
    }
    s_charactersByDistanceSquared.clear();
}

int CharacterLodManager::getFirstAssignableLodIndex() { return s_firstAssignableLodIndex; }
float CharacterLodManager::getCharacterLodSum(int index) { return s_characterLodSumTable[index]; }
int CharacterLodManager::getPendingCharacterCount() { return static_cast<int>(s_characters.size()); }
