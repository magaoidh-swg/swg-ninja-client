// SwgCuiCustomizationHost.h -- the seams between the species / appearance screens of character creation (SwgCuiAvatarCreation, SwgCuiAvatarCustomize2 and their base
// SwgCuiAvatarCustomizationBase) and the packages that own the classes they call into.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUICUSTOMIZATIONHOST_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUICUSTOMIZATIONHOST_H

#include "CustomizationManager.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

class CustomizationData;
class CuiColorPicker;
class UIBaseObject;
class UIWidget;

namespace SwgCuiCustomizationHost
{
    // SharedImageDesignerManager::PaletteValues (returns {columns, maxIndex} in edx:eax): how many columns the colour picker shows for a palette and the highest
    // palette index the character may use at the given designer level
    struct PaletteValues
    {
        int columns;
        int maxIndex;
        PaletteValues() : columns(0), maxIndex(0) {}
        PaletteValues(int c, int m) : columns(c), maxIndex(m) {}
    };

    struct Services
    {
        // ---- CuiWidget3dObjectListViewer (handle = the viewer widget) beyond the ones of SwgCuiCreationHost -------------------------------------------------------
        std::function<bool(const UIBaseObject *widget)> isViewerWidget;                     // dynamic_cast<CuiWidget3dObjectListViewer *> succeeds
        std::function<void *(const void *viewer)> viewerGetLastObject;                      // the last object of the viewer's object list, null when empty
        std::function<float(const void *viewer)> viewerGetCameraPitch;                      // viewer +0x128
        std::function<float(const void *viewer)> viewerGetCameraYaw;                        // viewer +0x124
        std::function<void(void *viewer, float yaw, bool stopRotating)> viewerSetCameraYaw;
        std::function<void(void *viewer, float yaw, bool stopRotating)> viewerSetCameraYawTarget;
        std::function<void(void *viewer, bool b)> viewerSetAutoZoomOutOnly;
        std::function<void(void *viewer, bool b)> viewerSetCameraZoomInWhileTurn;           // flag 0x2000000, sets the view dirty
        std::function<void(void *viewer, bool b)> viewerSetCameraTransformToObj;
        std::function<void(void *viewer, bool b)> viewerSetCameraCompensateScale;           // flag 0x4, sets the view dirty and the look-at bone dirty
        std::function<void(void *viewer, bool b)> viewerSetCameraLookAtBoneDirty;
        std::function<void(void *viewer, bool b)> viewerSetAlterObjects;
        std::function<void(void *viewer, const std::string &bone)> viewerSetCameraLookAtBone;
        std::function<std::string(const void *viewer)> viewerGetCameraLookAtBone;           // viewer +0x1d0
        std::function<void(void *viewer, float factor)> viewerSetFitDistanceFactor;
        // CuiWidget3dObjectListViewer::CuiWidget3dObjectListViewer (allocate + construct): a new viewer widget, null when the host has none
        std::function<UIWidget *()> createViewer;
        // CuiIconManager::createObjectIcon(object, 0): a viewer widget that shows `object`
        std::function<UIWidget *(void *object)> createObjectIcon;
        // UIVolumePage::CenterChild (not part of the UIVolumePage class here)
        std::function<void(UIWidget *volumePage, UIWidget *child)> volumePageCenterChild;

        // ---- objects (handle = ClientObject * / CreatureObject * / TangibleObject *) ------------------------------------------------------------------------------
        std::function<CustomizationData *(void *object)> fetchCustomizationData;            // a fetched reference, null when the object has none
        std::function<bool(void *object)> isCreature;                                       // dynamic_cast<CreatureObject *> succeeds
        std::function<void(void *creature)> setMoodUi;                                      // sets the animation mood "ui" of the creature
        std::function<float(const void *pedestal)> getPedestalBoxTop;                       // BoxExtent::getTop of the pedestal's appearance extent; NaN when it has no box
        std::function<void(void *object, float x, float y, float z)> moveInObjectSpace;     // rotate_l2p + Object::move_p: Object::move_o
        std::function<NetworkId(const void *object)> getNetworkId;
        std::function<Unicode::String(const void *object)> getLocalizedName;
        std::function<std::string(const void *object)> getAppearanceTemplateName;           // the appearance's template name, empty when it has none
        std::function<bool(const void *object)> hasAppearance;                              // object +0x28 != null
        std::function<void *(const std::string &sharedTemplateName)> createObject;          // ObjectTemplate::createObject
        std::function<void(void *object)> assignClientNetworkId;                            // the next client side network id
        std::function<void(void *object)> endBaselines;                                     // vtable +0x7c
        // the appearance's detail levels (appearance vtable +0x74 / +0x78: isDetailLevelAvailable(i) for every level); `setHighest` also does
        // setDetailLevel(0)
        std::function<void(void *object, bool setHighest)> preloadDetailLevels;
        std::function<void *(void *player, const std::string &slot)> getObjectInSlot;
        std::function<void *(void *player)> getSlottedContainer;
        std::function<bool(void *container, void *item)> slottedRemove;                     // vtable +0x2c
        std::function<bool(void *container, void *item, int &arrangement)> slottedGetFirstUnoccupiedArrangement;
        std::function<void(void *container, void *item, int arrangement)> slottedAdd;
        // createPlayerModel, the steps between ObjectTemplate::createObject and the loadout
        std::function<bool(const void *creature, float &scaleMin, float &scaleMax)> getScaleRange;    // SharedObjectTemplate::getScaleMin / getScaleMax
        std::function<void(void *creature)> attachCreatureController;                       // new CreatureController + Object::setController

        // ---- hair (CuiCharacterHairManager) --------------------------------------------------------------------------------------------------------------------
        // loadHairStyles(templateName, styles, defaultHair, hairSkillModValue): false when the template has none
        std::function<bool(const std::string &templateName, std::vector<std::string> &styles, std::string &defaultHair, int hairSkillModValue)> loadHairStyles;
        std::function<void(void *creature)> setupDefaultHair;
        std::function<void(void *creature)> setupLoadout;
        std::function<bool()> getCharacterCreationLoadoutsEnabled;

        // the customization group (SwgCuiAvatarCustomizationBase::CustomizationGroup) -
        // fills `*outGroup` (a SwgCuiAvatarCustomizationBase::CustomizationGroup *) for the group `groupName` of `speciesGender`; false when it cannot
        std::function<bool(void *object, CustomizationData &cdata, const std::string &speciesGender, const std::string &groupName,
                           const CustomizationManager::CustomizationVector &data, void *outGroup)> createCustomizationGroup;
        std::function<void(void *group, bool isGroup)> randomizeGroup;                      // randomizes both morph parameter vectors
        std::function<int(void *group, void *object, float increment)> groupIncrementTarget;   // returns the number of changed parameters
        std::function<void(void *morphParameter, void *object, float value)> morphUpdate;   // MorphParameter::update

        // ---- SharedImageDesignerManager / the colour pickers --------------------------------------------------------------------------------------------------
        // for the palette colour picker `picker` (0 or 1) shows; false when it shows none
        std::function<bool(int picker, PaletteValues &values)> pickerPaletteValues;
        // Production lookup requires the actual palette of this picker, not its ordinal in a page.
        std::function<bool(const CuiColorPicker &picker, PaletteValues &values)> pickerPaletteValuesForPicker;
        // CuiColorPicker::setupPaletteColumnData(CustomizationManager::getPaletteColumnData)
        std::function<void(const std::map<std::string, CustomizationManagerPaletteColumns> &columns)> setupPaletteColumnData;

        // ---- skills (the species' starting skill, SwgCuiAvatarCreation) ---------------------------------------------------------------------------------------------
        // SkillManager::getSkill(name) != null and its statistic modifiers (SkillObject::getStatisticModifiers, in order)
        std::function<bool(const std::string &skillName, std::vector<std::pair<std::string, int> > &modifiers)> getSkillStatisticModifiers;
        std::function<Unicode::String(const std::string &skillModName)> localizeSkillModName;   // CuiSkillManager::localizeSkillModName

        // ---- game statics ---------------------------------------------------------------------------------------------------------------------------------------------
        std::function<void(const std::string &name)> playSound;                             // CuiSoundManager::play
        std::function<uint32_t()> getGameFeatureBits;
        std::function<bool(uint32_t gameFeatureBits, uint32_t serverTemplateCrc)> canCreateCharacter;   // SpeciesRestrictions::canCreateCharacter
    };

    Services &services();                       // process-wide; filled in by the application / tests
    void reset();                               // all hooks off
}

#endif
