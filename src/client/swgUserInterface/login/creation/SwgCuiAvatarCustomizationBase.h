// SwgCuiAvatarCustomizationBase.h -- the base of the appearance customization screens of character creation (and of the image designer): the 3D viewer with the
// avatar on its pedestal, one tab (button) per customization group of the species / gender, the morph sliders of the group, the hair style volume page and the two colour
// pickers of the group's colour variables.
//
// Original layout (x86): CuiMediator 0x84 | +0x84 UIEventCallback | +0x88 hairVolumePage | +0x8c / +0x90 colorPicker[2] | +0x94 pagesH | +0x98 slidersH | +0x9c pagesV
//   | +0xa0 slidersV | +0xa4 compositeGroups | +0xa8 sampleGroupButton | +0xac pageMorph | +0xb0 compositeColorPicker | +0xb4 pageHair | +0xb8 objectViewer | +0xbc dataFolder
//   | +0xc8 hairStyleVector * | +0xcc patternVar | +0xd0 cdata | +0xd4 customizationGroups * | +0xd8 morphParameterModificationMap * | +0xdc morphInProgress | +0xdd ignoreHairChange
//   | +0xe0 currentGroup | +0xec curMorphParameter | +0xf0 lastModifiedMorphParameter | +0xf4 sampleHairBox | +0xf8 defaultCameraYaw | +0xfc textCurrentGroup | +0x100 allowBald
//   | +0x104 defaultHairIndex | +0x108 ownedHairSet * | +0x10c transitionFinished | +0x110 lastShouldUpdateYawFromColorIndex | +0x114 customizationGroupNameVisible
//   | +0x115 disableSubPagesWhenNotSelected | +0x118 groupButtons * | +0x11c creation | +0x11d yawOnCustomizationSelection.
//   (This reconstruction keeps the member ORDER, not the binary layout; CustomizationGroup (0xcc bytes) and MorphParameter (0x54 bytes) keep their member order and are
//   checked with static_asserts on the field offsets of the members that have a fixed size.)
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARCUSTOMIZATIONBASE_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUIAVATARCUSTOMIZATIONBASE_H
#include "CustomizationMorphParameter.h"

#include "CuiMediator.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <map>
#include <set>
#include <string>
#include <vector>

class CuiColorPicker;
class CustomizationData;
class UIButton;
class UIComposite;
class UIPage;
class UISliderbar;
class UIText;
class UIVolumePage;
class UIWidget;

class SwgCuiAvatarCustomizationBase : public CuiMediator, public UIEventCallback
{
public:
    // Reuse the verified CustomizationManager::MorphParameter (original size 0x54); UI services call its update/interpolation methods.
    typedef CustomizationMorphParameter MorphParameter;
    typedef std::vector<MorphParameter> MorphParameterVector;

    // SwgCuiAvatarCustomizationBase::CustomizationGroup (0xcc bytes; constructed by -- a SwgCuiCustomizationHost hook -- copied, assigned
    // destroyed by which is claimed here)
    struct CustomizationGroup
    {
        Unicode::String name;                          // +0x00  (group names are localized text ids: "@ui_cust:" + name)
        MorphParameterVector horizontal;               // +0x0c
        MorphParameterVector vertical;                 // +0x18
        Unicode::String varColorNames[2];              // +0x24
        std::string varColors[2];                      // +0x3c
        std::string varColorLinkedToHair[2];           // +0x54
        std::string varColorLinkedToSelf[2][2];        // +0x6c
        bool isVarColorHair[2];                        // +0x9c
        bool isColorRandomizable[2];                   // +0x9e
        bool isColorRandomizableGroup[2];              // +0xa0
        bool isHair;                                   // +0xa2
        bool isMarking;                                // +0xa3
        bool isColorLinkedToHair;                      // +0xa4
        bool isColorLinkedToBody;                      // +0xa5
        std::string pictureName;                       // +0xa8
        std::string cameraLookAtBone;                  // +0xb4
        float cameraYaw;                               // +0xc0
        bool cameraYawValid;                           // +0xc4
        float cameraZoomFactor;                        // +0xc8
        CustomizationGroup()
            : isHair(false), isMarking(false), isColorLinkedToHair(false), isColorLinkedToBody(false), cameraYaw(0.0f), cameraYawValid(false), cameraZoomFactor(0.0f)
        {
            for (int i = 0; i < 2; ++i)
            {
                isVarColorHair[i] = false;
                isColorRandomizable[i] = false;
                isColorRandomizableGroup[i] = false;
            }
        }
    };
    typedef std::vector<CustomizationGroup> CustomizationGroupVector;

    typedef std::vector<std::string> HairStyleVector;
    typedef std::vector<UIPage *> PageVector;
    typedef std::vector<UISliderbar *> SliderVector;
    typedef std::map<MorphParameter *, float> MorphParameterModificationMap;
    typedef std::vector<void *> ObjectVector;            // ClientObject *
    typedef std::set<void *> ObjectSet;                  // ClientObject *
    typedef std::vector<UIButton *> ButtonVector;

    // "@ui_cust:" (initialised): the string id prefix of the group and slider names
    static const Unicode::String &textPrefix();

    SwgCuiAvatarCustomizationBase(const std::string &className, UIPage &page);

    // ---- UIEventCallback ----------------------------------------------------------------------------------------------------------------------------------------
    virtual void OnButtonPressed(UIWidget *context);
    virtual void OnSliderbarChanged(UIWidget *context);
    virtual void OnVolumePageSelectionChanged(UIWidget *context);
    virtual void OnHoverIn(UIWidget *context);
    virtual void OnHoverOut(UIWidget *context);
    virtual void update(float deltaTimeSecs);

    // the creature the viewer shows last
    void *getObject();
    // sets up the groups, hair styles and sliders for `obj` and "presses" the first group button; nothing happens for a null object
    void setObject(void *obj, int hairSkillModValue);
    void setYawOnCustomizationSelection(bool b) { m_yawOnCustomizationSelection = b; }

    // ---- test / host views ---------------------------------------------------------------------------------------------------------------------------------------
    UIWidget *getObjectViewer() const { return m_objectViewer; }
    UIVolumePage *getHairVolumePage() const { return m_hairVolumePage; }
    CuiColorPicker *getColorPicker(int i) const { return m_colorPicker[i]; }
    UIComposite *getCompositeGroups() const { return m_compositeGroups; }
    UIPage *getPageMorph() const { return m_pageMorph; }
    UIPage *getPageHair() const { return m_pageHair; }
    UIComposite *getCompositeColorPicker() const { return m_compositeColorPicker; }
    const CustomizationGroupVector &getCustomizationGroups() const { return m_customizationGroups; }
    CustomizationGroupVector &getCustomizationGroupsForTest() { return m_customizationGroups; }
    const HairStyleVector &getHairStyleVector() const { return m_hairStyleVector; }
    const ButtonVector &getGroupButtons() const { return m_groupButtons; }
    const PageVector &getMorphSliderPagesH() const { return m_morphSliderPagesH; }
    const PageVector &getMorphSliderPagesV() const { return m_morphSliderPagesV; }
    const SliderVector &getMorphSlidersH() const { return m_morphSlidersH; }
    const SliderVector &getMorphSlidersV() const { return m_morphSlidersV; }
    const ObjectSet &getOwnedHairSet() const { return m_ownedHairSet; }
    const MorphParameterModificationMap &getMorphParameterModificationMap() const { return m_morphParameterModificationMap; }
    CustomizationData *getCustomizationData() const { return m_cdata; }
    bool getAllowBald() const { return m_allowBald; }
    bool isMorphInProgress() const { return m_morphInProgress; }
    void setMorphInProgress(bool b) { m_morphInProgress = b; }
    bool isTransitionFinished() const { return m_transitionFinished; }
    const MorphParameter *getCurMorphParameter() const { return m_curMorphParameter; }
    float getDefaultCameraYaw() const { return m_defaultCameraYaw; }
    bool getCreation() const { return m_creation; }
    bool getCustomizationGroupNameVisible() const { return m_customizationGroupNameVisible; }
    bool getDisableSubPagesWhenNotSelected() const { return m_disableSubPagesWhenNotSelected; }
    UIText *getTextCurrentGroup() const { return m_textCurrentGroup; }
    const Unicode::String &getDataFolder() const { return m_dataFolder; }
    const std::string &peekGroup() const { return m_currentGroup; }

    // value / (range converted to float), evaluated in extended precision and stored as float
    static float dataValueToFloat(long value, float range);

    // the comparison of a group / morph parameter name (wide) with a narrow name: equal length, never empty, ASCII case insensitive
    static bool nameMatches(const Unicode::String &wideName, const std::string &narrowName);
    static MorphParameter *findMorphParam(const std::string &paramName, MorphParameterVector &v);

    // the DebugFlags of the translation unit ("SwgClientUserInterface" / "customizationGroups" and "customizationPaths"), both off by default
    static void setDebugFlags(bool printCustomizationGroups, bool showCustomizationPaths);

protected:
    virtual ~SwgCuiAvatarCustomizationBase();                         // deleting destructor, mediator slot 8
    virtual void performActivate();
    virtual void performDeactivate();

    // randomizes the groups (all = every group, otherwise the current one) and the hair colours
    void randomize(bool all);
    void setCustomizationGroupNameVisible(bool visible) { m_customizationGroupNameVisible = visible; }
    void SetDisableSubPagesWhenNotSelected(bool disableSubPages) { m_disableSubPagesWhenNotSelected = disableSubPages; }
    // the slider (and its morph parameter) a UI widget belongs to; NULL when it is none of the morph pages / sliders
    UISliderbar *findMorphSlider(UIWidget &widget, bool &isMorphH, bool &isMorphV, MorphParameter *&morphParam, bool outputWarning = true);
    void *getCurrentHair();
    const std::string &getGroup() { return m_currentGroup; }
    virtual void setGroup(const std::string &groupName);              // mediator-callback vtable slot 12
    virtual void updateSelectedHairColorState();
    void updateMorphSliders(bool notify);
    const CustomizationGroup *findHairCustomizationGroup() const;
    CustomizationGroup *findHairCustomizationGroup();
    void resetDefaults();
    void setIsCreation(bool isCreation) { m_creation = isCreation; }

    UIVolumePage *m_hairVolumePage;                                   // +0x88  "hairVolumePage"
    CuiColorPicker *m_colorPicker[2];                                 // +0x8c  picker0 / picker1 of "compositeColorPicker"
    PageVector m_morphSliderPagesH;                                   // +0x94
    SliderVector m_morphSlidersH;                                     // +0x98
    PageVector m_morphSliderPagesV;                                   // +0x9c
    SliderVector m_morphSlidersV;                                     // +0xa0
    UIWidget *m_objectViewer;                                         // +0xb8  "viewer" (CuiWidget3dObjectListViewer)

private:
    SwgCuiAvatarCustomizationBase();
    SwgCuiAvatarCustomizationBase(const SwgCuiAvatarCustomizationBase &);
    SwgCuiAvatarCustomizationBase &operator=(const SwgCuiAvatarCustomizationBase &);

    void setupCustomizationData(void *object, int hairSkillModValue);
    void setupHairStyles(const std::string &templateName, int hairSkillModValue);
    void setupCustomizationGroups(void *object);
    void setupCustomizationGroupButtons();
    const CustomizationGroup *findCustomizationGroup(const std::string &groupName) const;
    CustomizationGroup *findCustomizationGroup(const std::string &groupName);
    void setupPageMorph();
    void attachToMorphWidgets(PageVector &pages, SliderVector &sliders, const UIPage &pageMorph) const;
    void manageMorphSliderCallbacks(bool onOff);
    void manageMorphSliderCallbacks(SliderVector &sliders, PageVector &pages, bool onOff);
    void detachFromMorphWidgets();
    void findHairObjects(ObjectVector &cov) const;
    void randomizeHairColors(const std::string &varName, int value = -1);
    void createCustomizationLink(void *wearable);

    UIComposite *m_compositeGroups;                                   // +0xa4  "compositeGroups"
    UIButton *m_sampleGroupButton;                                    // +0xa8  "sampleGroupButton"
    UIPage *m_pageMorph;                                              // +0xac  "pageMorph"
    UIComposite *m_compositeColorPicker;                              // +0xb0  "compositeColorPicker"
    UIPage *m_pageHair;                                               // +0xb4  "pageHair"
    Unicode::String m_dataFolder;                                     // +0xbc  "parameterDataFolder" with a trailing '.'
    HairStyleVector m_hairStyleVector;                                // +0xc8
    void *m_patternVar;                                               // +0xcc  (never set in this build)
    CustomizationData *m_cdata;                                       // +0xd0
    CustomizationGroupVector m_customizationGroups;                   // +0xd4
    MorphParameterModificationMap m_morphParameterModificationMap;    // +0xd8
    bool m_morphInProgress;                                           // +0xdc
    bool m_ignoreHairChange;                                          // +0xdd
    std::string m_currentGroup;                                       // +0xe0
    MorphParameter *m_curMorphParameter;                              // +0xec
    MorphParameter *m_lastModifiedMorphParameter;                     // +0xf0
    UIWidget *m_sampleHairBox;                                        // +0xf4  "sampleHairBox"
    float m_defaultCameraYaw;                                         // +0xf8
    UIText *m_textCurrentGroup;                                       // +0xfc  "textCurrentGroup"
    bool m_allowBald;                                                 // +0x100
    int m_defaultHairIndex;                                           // +0x104
    ObjectSet m_ownedHairSet;                                         // +0x108
    bool m_transitionFinished;                                        // +0x10c
    int m_lastShouldUpdateYawFromColorIndex;                          // +0x110
    bool m_customizationGroupNameVisible;                             // +0x114
    bool m_disableSubPagesWhenNotSelected;                            // +0x115
    ButtonVector m_groupButtons;                                      // +0x118
    bool m_creation;                                                  // +0x11c
    bool m_yawOnCustomizationSelection;                               // +0x11d
};

#endif
