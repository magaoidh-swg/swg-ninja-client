// SwgCuiAvatarCustomizationBase.cpp -- see SwgCuiAvatarCustomizationBase.h.
#include "SwgCuiAvatarCustomizationBase.h"

#include "Clock.h"
#include "CuiColorPicker.h"
#include "CustomizationData.h"
#include "CustomizationManager.h"
#include "Fatal.h"
#include "NetworkId.h"
#include "PaletteArgb.h"
#include "PaletteColorCustomizationVariable.h"
#include "Random.h"
#include "SharedImageDesignerManager.h"
#include "SwgCuiAvatarCreationHelper.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCreationUtil.h"
#include "SwgCuiCustomizationHost.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginUtil.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UIVolumePage.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace
{
    SwgCuiCustomizationHost::Services &chost() { return SwgCuiCustomizationHost::services(); }
    SwgCuiCreationHost::Services &host() { return SwgCuiCreationHost::services(); }

    typedef SwgCuiAvatarCustomizationBase::CustomizationGroup CustomizationGroup;
    typedef SwgCuiAvatarCustomizationBase::MorphParameter MorphParameter;

    const UILowerString kPropDefaultViewerPitch("DefaultViewerPitch");
    const UILowerString kPropDefaultViewerYaw("DefaultViewerYaw");
    const UILowerString kPropIsOnHair("IsOnHair");

    const char *const kSlotHair = "hair";
    const char *const kBoneRoot = "root";
    const char *const kSoundButtonRandom = "button_random";                   // CuiSounds::button_random

    // extended-precision arithmetic of the x87 code in a double: every operand is a float or an int
    inline long truncateToLong(double d) { return static_cast<long>(d); }     // __ftol

    void unimplemented(const char *what) { SwgCuiCreationHost::unimplemented(what); }

    // the CRT tolower of the "C" locale
    inline int lowerAscii(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

    // the group / morph parameter name `wide` equals the narrow text `narrow` ignoring case (a name never matches an empty text)
    bool equalsNoCase(const Unicode::String &wide, const std::string &narrow)
    {
        if (wide.empty() || narrow.empty() || wide.size() != narrow.size())
            return false;
        for (size_t i = 0; i < wide.size(); ++i)
            if (lowerAscii(static_cast<int>(wide[i])) != lowerAscii(static_cast<int>(static_cast<char>(narrow[i]))))
                return false;
        return true;
    }

    // CustomizationGroup::findMorphParam (the same translation unit as the group constructor, called by findMorphSlider)
    MorphParameter *findMorphParam(const std::string &paramName, SwgCuiAvatarCustomizationBase::MorphParameterVector &v)
    {
        for (size_t i = 0; i < v.size(); ++i)
            if (equalsNoCase(v[i].name, paramName))
                return &v[i];
        return nullptr;
    }

    bool isViewer(const UIBaseObject *widget)
    {
        if (!chost().isViewerWidget)
        {
            unimplemented("SwgCuiAvatarCustomizationBase: the hair viewer widgets (CuiWidget3dObjectListViewer) (SwgCuiCustomizationHost::Services::isViewerWidget)");
            return false;
        }
        return chost().isViewerWidget(widget);
    }

    void *viewerLastObject(const void *viewer)
    {
        if (!viewer)
            return nullptr;
        if (chost().viewerGetLastObject)
            return chost().viewerGetLastObject(viewer);
        unimplemented("CuiWidget3dObjectListViewer::getLastObject (SwgCuiCustomizationHost::Services::viewerGetLastObject)");
        return nullptr;
    }

    // the hair viewer of `page` that shows `object` and its position among the viewers; (nullptr, -1) when there is none
    UIWidget *findViewer(UIPage *page, void *object, int &index)
    {
        index = 0;
        UIBaseObject::UIObjectList children;
        page->GetChildren(children);
        for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
        {
            if (!isViewer(*it))
                continue;
            UIWidget *const viewer = static_cast<UIWidget *>(*it);
            if (viewerLastObject(viewer) == object)
                return viewer;
            ++index;
        }
        index = -1;
        return nullptr;
    }

    // one page per morph parameter, named after it; the pages beyond the parameters are hidden
    void setupPageMorphWidgets(SwgCuiAvatarCustomizationBase::PageVector &pages, const SwgCuiAvatarCustomizationBase::MorphParameterVector &v)
    {
        for (size_t index = 0; index < pages.size(); ++index)
        {
            UIPage *const page = pages[index];
            if (index < v.size())
            {
                page->SetName(Unicode::wideToNarrow(v[index].name));
                page->SetVisible(true);
            }
            else
                page->SetVisible(false);
        }
    }

    // the slider of each morph parameter: its label ("@ui_cust:" + name) and, for a discrete parameter, the range [0, discreteRange] and the step the current value
    // falls in, otherwise [0, 100] and current * discreteRange
    void updateSliderVector(SwgCuiAvatarCustomizationBase::SliderVector &sliders, const SwgCuiAvatarCustomizationBase::MorphParameterVector &v, bool notify)
    {
        static const UILowerString prop_ptt("parent.text.text");
        const size_t numSliders = sliders.size();
        for (size_t index = 0; index < v.size() && index < numSliders; ++index)
        {
            const MorphParameter &morph = v[index];
            UISliderbar *const slider = sliders[index];
            const UIString label = SwgCuiLoginUtil::toUIString(SwgCuiAvatarCustomizationBase::textPrefix() + morph.name);
            slider->SetProperty(prop_ptt, label);
            if (morph.isDiscrete)
            {
                slider->SetUpperLimit(morph.discreteRange, notify);
                const long step = truncateToLong(static_cast<double>(morph.current) * static_cast<double>(morph.discreteRange + 1));
                slider->SetValue(std::min<long>(step, morph.discreteRange), notify);
            }
            else
            {
                slider->SetUpperLimit(100, notify);
                slider->SetValue(truncateToLong(static_cast<double>(morph.discreteRange) * static_cast<double>(morph.current)), notify);
            }
        }
    }

    int randomInt()                                                          // Random::random
    {
        if (!Random::isInstalled())
        {
            unimplemented("Random::random (Random::install has not run)");
            return 0;
        }
        return static_cast<int>(Random::random());
    }

    void playSound(const char *name)                                         // CuiSoundManager::play
    {
        if (chost().playSound)
            chost().playSound(name);
        else
            unimplemented("CuiSoundManager::play (SwgCuiCustomizationHost::Services::playSound)");
    }

    // getPaletteValuesForPaletteAndLevel(palette, 0 = not a designer)
    SharedImageDesignerManager::PaletteValues paletteValuesNotADesigner(const PaletteArgb *palette)
    {
        return SharedImageDesignerManager::getPaletteValuesForPaletteAndLevel(palette, SharedImageDesignerManager::IDPL_NOT_A_DESIGNER);
    }

    bool s_debugPrintCustomizationGroups = false;                            // DebugFlags "SwgClientUserInterface" / "customizationGroups"
    bool s_debugShowCustomizationPaths = false;                              // "customizationPaths"
    bool debugShowCustomizationPaths() { return s_debugShowCustomizationPaths; }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
const Unicode::String &SwgCuiAvatarCustomizationBase::textPrefix()                // initialises the global with "@ui_cust:"
{
    static const Unicode::String s_prefix = Unicode::narrowToWide(std::string("@ui_cust:"));
    return s_prefix;
}

bool SwgCuiAvatarCustomizationBase::nameMatches(const Unicode::String &wideName, const std::string &narrowName)
{
    return equalsNoCase(wideName, narrowName);
}

SwgCuiAvatarCustomizationBase::MorphParameter *SwgCuiAvatarCustomizationBase::findMorphParam(const std::string &paramName, MorphParameterVector &v)
{
    return ::findMorphParam(paramName, v);
}

void SwgCuiAvatarCustomizationBase::setDebugFlags(bool printCustomizationGroups, bool showCustomizationPaths)
{
    s_debugPrintCustomizationGroups = printCustomizationGroups;
    s_debugShowCustomizationPaths = showCustomizationPaths;
}

float SwgCuiAvatarCustomizationBase::dataValueToFloat(long value, float range)
{
    return static_cast<float>(static_cast<double>(value) / static_cast<double>(range));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiAvatarCustomizationBase::SwgCuiAvatarCustomizationBase(const std::string &className, UIPage &page)
: CuiMediator(className.c_str(), page),
  UIEventCallback(),
  m_hairVolumePage(nullptr),
  m_objectViewer(nullptr),
  m_compositeGroups(nullptr),
  m_sampleGroupButton(nullptr),
  m_pageMorph(nullptr),
  m_compositeColorPicker(nullptr),
  m_pageHair(nullptr),
  m_dataFolder(),
  m_hairStyleVector(),
  m_patternVar(nullptr),
  m_cdata(nullptr),
  m_customizationGroups(),
  m_morphParameterModificationMap(),
  m_morphInProgress(false),
  m_ignoreHairChange(false),
  m_currentGroup(),
  m_curMorphParameter(nullptr),
  m_lastModifiedMorphParameter(nullptr),
  m_sampleHairBox(nullptr),
  m_defaultCameraYaw(0.0f),
  m_textCurrentGroup(nullptr),
  m_allowBald(true),
  m_defaultHairIndex(0),
  m_ownedHairSet(),
  m_transitionFinished(false),
  m_lastShouldUpdateYawFromColorIndex(-1),
  m_customizationGroupNameVisible(false),
  m_disableSubPagesWhenNotSelected(false),
  m_groupButtons(),
  m_creation(true),
  m_yawOnCustomizationSelection(false)
{
    m_colorPicker[0] = nullptr;
    m_colorPicker[1] = nullptr;

    // the composite colour picker must be sized prior to setting a palette in it
    getPage().ForcePackChildren();

    // DebugFlags "SwgClientUserInterface" / "customizationGroups" and "customizationPaths": plain flags here, off

    // the data folder of the parameter data, with a trailing '.'
    if (const UIBaseObject *const codeData = getCodeData())
    {
        UIString folder;
        codeData->GetProperty(UILowerString("parameterDataFolder"), folder);       // vtable +0x34
        m_dataFolder = SwgCuiLoginUtil::toUnicodeString(folder);
    }
    if (!m_dataFolder.empty() && m_dataFolder[m_dataFolder.size() - 1] != static_cast<Unicode::unicode_char_t>('.'))
        m_dataFolder.push_back(static_cast<Unicode::unicode_char_t>('.'));

    getCodeDataObject(TUIComposite, m_compositeGroups, "compositeGroups", false);
    getCodeDataObject(TUIButton, m_sampleGroupButton, "sampleGroupButton", false);
    getCodeDataObject(TUIVolumePage, m_hairVolumePage, "hairVolumePage", false);
    getCodeDataObject(TUIPage, m_pageMorph, "pageMorph", false);
    getCodeDataObject(TUIPage, m_pageHair, "pageHair", false);
    getCodeDataObject(TUIComposite, m_compositeColorPicker, "compositeColorPicker", false);
    getCodeDataObject(TUIText, m_textCurrentGroup, "textCurrentGroup", false);
    getCodeDataObject(TUIWidget, m_sampleHairBox, "sampleHairBox", false);

    UIPage *const pageColorPicker0 = dynamic_cast<UIPage *>(m_compositeColorPicker->GetObjectFromPath("picker0", TUIPage));
    UIPage *const pageColorPicker1 = dynamic_cast<UIPage *>(m_compositeColorPicker->GetObjectFromPath("picker1", TUIPage));

    getCodeDataObject(TUIWidget, m_objectViewer, "viewer", false);
    m_objectViewer->SetLocalTooltip(SwgCuiLoginUtil::uiTextUI("tooltip_viewer_3d_controls"));
    m_objectViewer->SetPropertyFloat(kPropDefaultViewerPitch, chost().viewerGetCameraPitch ? chost().viewerGetCameraPitch(m_objectViewer) : 0.0f);      // viewer +0x128
    m_objectViewer->SetPropertyFloat(kPropDefaultViewerYaw, chost().viewerGetCameraYaw ? chost().viewerGetCameraYaw(m_objectViewer) : 0.0f);            // viewer +0x124
    if (chost().viewerSetCameraZoomInWhileTurn)
        chost().viewerSetCameraZoomInWhileTurn(m_objectViewer, true);
    if (chost().viewerSetAutoZoomOutOnly)
        chost().viewerSetAutoZoomOutOnly(m_objectViewer, true);

    // the two colour pickers (CuiColorPicker on picker0 / picker1 with "AutoSizePaletteCells" = true)
    UIPage *const pickerPages[2] = { pageColorPicker0, pageColorPicker1 };
    for (int i = 0; i < 2; ++i)
    {
        if (!pickerPages[i])
        {
            Fatal("Unable to find CodeData object '%s' from '%s'", i == 0 ? "picker0" : "picker1", "compositeColorPicker");
            continue;
        }
        pickerPages[i]->SetProperty(UILowerString("AutoSizePaletteCells"), SwgCuiLoginUtil::narrowToUI("true"));      // CuiColorPicker::Properties
        m_colorPicker[i] = new CuiColorPicker(*pickerPages[i]);
        m_colorPicker[i]->setText(Unicode::String());
        m_colorPicker[i]->setAutoColumns(true);
        m_colorPicker[i]->fetch();
    }

    m_sampleGroupButton->SetVisible(false);
    m_sampleHairBox->SetVisible(false);

    m_defaultCameraYaw = chost().viewerGetCameraYaw ? chost().viewerGetCameraYaw(m_objectViewer) : 0.0f;       // viewer +0x124

    UIPage *const pageH = dynamic_cast<UIPage *>(m_pageMorph->GetChild("h"));
    UIPage *const pageV = dynamic_cast<UIPage *>(m_pageMorph->GetChild("v"));
    if (pageH)
        attachToMorphWidgets(m_morphSliderPagesH, m_morphSlidersH, *pageH);
    if (pageV)
        attachToMorphWidgets(m_morphSliderPagesV, m_morphSlidersV, *pageV);

    if (chost().setupPaletteColumnData)
        chost().setupPaletteColumnData(CustomizationManager::getPaletteColumnData());
    else
        unimplemented("CuiColorPicker::setupPaletteColumnData (SwgCuiCustomizationHost::Services::setupPaletteColumnData)");

    // setup the customization data (no object yet)
    setupCustomizationData(nullptr, 0);

    registerMediatorObject(*m_hairVolumePage, true);
}

SwgCuiAvatarCustomizationBase::~SwgCuiAvatarCustomizationBase()
{
    detachFromMorphWidgets();
    m_morphParameterModificationMap.clear();
    m_customizationGroups.clear();
    m_hairStyleVector.clear();
    for (int i = 0; i < 2; ++i)
    {
        if (m_colorPicker[i])
            m_colorPicker[i]->release();
        m_colorPicker[i] = nullptr;
    }
    m_curMorphParameter = nullptr;
    m_objectViewer = nullptr;
    m_ownedHairSet.clear();
    m_groupButtons.clear();
    if (m_hairVolumePage)
        m_hairVolumePage->Clear();                                                                    // vtable +0xf0
    m_hairVolumePage = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCustomizationBase::performActivate()
{
    setGroup(std::string());                                                                          // vtable +0x30

    manageMorphSliderCallbacks(true);

    float f = 0.0f;
    if (m_objectViewer->GetPropertyFloat(kPropDefaultViewerPitch, f) && host().viewerSetCameraPitch)
        host().viewerSetCameraPitch(m_objectViewer, f);
    if (m_objectViewer->GetPropertyFloat(kPropDefaultViewerYaw, f) && chost().viewerSetCameraYaw)
        chost().viewerSetCameraYaw(m_objectViewer, f, true);

    SwgCuiCreationUtil::viewerSetPaused(m_objectViewer, false);
    m_colorPicker[0]->activate();
    m_colorPicker[1]->activate();

    if (!m_disableSubPagesWhenNotSelected)
        m_compositeColorPicker->SetVisible(false);

    if (m_cdata)
    {
        m_cdata->release();
        m_cdata = nullptr;
    }

    setIsUpdating(true);

    if (!m_customizationGroups.empty())
        setGroup(Unicode::wideToNarrow(m_customizationGroups.front().name));

    // the hair styles are laid out in square cells as wide as the page's cells (ForcePackChildren, then SetCellSize with
    // the cell size whose height is replaced by its width)
    m_hairVolumePage->ForcePackChildren();
    UISize cellSize = m_hairVolumePage->GetCellSize();                                                // +0x12c / +0x130
    cellSize.y = cellSize.x;
    m_hairVolumePage->SetCellSize(cellSize);

    m_transitionFinished = false;
}

void SwgCuiAvatarCustomizationBase::performDeactivate()
{
    for (ObjectSet::iterator it = m_ownedHairSet.begin(); it != m_ownedHairSet.end(); ++it)
        if (*it && host().destroyCreature)
            host().destroyCreature(*it);                                                              // deleting destructor
    m_ownedHairSet.clear();

    m_colorPicker[0]->deactivate();
    m_colorPicker[1]->deactivate();

    manageMorphSliderCallbacks(false);

    SwgCuiCreationUtil::viewerSetPaused(m_objectViewer, true);

    setIsUpdating(false);

    SwgCuiCreationUtil::viewerClearObjects(m_objectViewer);

    m_hairStyleVector.clear();
    m_compositeGroups->Clear();                                                                       // vtable +0xf0

    if (m_cdata)
    {
        m_cdata->release();
        m_cdata = nullptr;
    }

    m_patternVar = nullptr;

    setObject(nullptr, 0);                                                                            // nothing for a null object
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCustomizationBase::OnButtonPressed(UIWidget *context)
{
    if (context->GetParent() != m_compositeGroups)
        return;

    // a group button (tab): it alone is shown in capitals
    for (ButtonVector::const_iterator it = m_groupButtons.begin(); it != m_groupButtons.end(); ++it)
        if (*it)
            (*it)->SetTextCapital(false);
    if (UIButton *const button = dynamic_cast<UIButton *>(context))
        button->SetTextCapital(true);

    setGroup(context->GetName());                                                                     // vtable +0x30
}

void SwgCuiAvatarCustomizationBase::setupCustomizationData(void *object, int hairSkillModValue)
{
    m_patternVar = nullptr;
    if (m_cdata)
    {
        m_cdata->release();
        m_cdata = nullptr;
    }

    SwgCuiCreationUtil::viewerClearObjects(m_objectViewer);
    m_customizationGroups.clear();

    std::string templateName;
    if (object)
    {
        if (chost().isCreature && chost().isCreature(object))
        {
            if (chost().fetchCustomizationData)
                m_cdata = chost().fetchCustomizationData(object);
            else
                unimplemented("CreatureObject::fetchCustomizationData (SwgCuiCustomizationHost::Services::fetchCustomizationData)");
            if (chost().setMoodUi)
                chost().setMoodUi(object);                                                            // sets the animation mood "ui"
        }

        // the creatures in the pool may have been moved around by other screens
        if (host().resetRotateTranslate)
            host().resetRotateTranslate(object);

        void *const pedestal = SwgCuiAvatarCreationHelper::getPedestal();
        if (!pedestal)
            Warning("No pedestal for SwgCuiAvatarCustomizationBase");
        else
        {
            if (host().resetRotateTranslate)
                host().resetRotateTranslate(pedestal);
            SwgCuiCreationUtil::viewerAddObject(m_objectViewer, pedestal);
            // the avatar stands on top of the pedestal's box extent
            const float top = chost().getPedestalBoxTop ? chost().getPedestalBoxTop(pedestal) : std::numeric_limits<float>::quiet_NaN();
            if (top == top && chost().moveInObjectSpace)
            {
                const float height = static_cast<float>(static_cast<double>(static_cast<float>(top)) + static_cast<double>(SwgCuiAvatarCreationHelper::getPedestalOffsetFromTop()));
                chost().moveInObjectSpace(object, 0.0f * height, 1.0f * height, 0.0f * height);        // Vector::unitY * (top + offset)
            }
        }

        if (chost().viewerSetCameraTransformToObj)
            chost().viewerSetCameraTransformToObj(m_objectViewer, true);
        SwgCuiCreationUtil::viewerAddObject(m_objectViewer, object);
        if (chost().viewerSetCameraLookAtBone)
            chost().viewerSetCameraLookAtBone(m_objectViewer, kBoneRoot);
        if (chost().viewerSetCameraCompensateScale)
            chost().viewerSetCameraCompensateScale(m_objectViewer, true);
        SwgCuiCreationUtil::viewerRefreshZoom(m_objectViewer);

        setupCustomizationGroups(object);
        setupCustomizationGroupButtons();

        templateName = SwgCuiCreationUtil::objectTemplateName(object);
    }

    setupHairStyles(templateName, hairSkillModValue);
}

void SwgCuiAvatarCustomizationBase::OnSliderbarChanged(UIWidget *context)
{
    if (!context->IsA(TUISliderbar))
        return;

    UISliderbar *const slider = static_cast<UISliderbar *>(context);
    bool isMorphH = false;
    bool isMorphV = false;
    MorphParameter *morphParam = nullptr;
    if (findMorphSlider(*slider, isMorphH, isMorphV, morphParam, true) && morphParam)
        m_morphParameterModificationMap[morphParam] = dataValueToFloat(slider->GetValue(), static_cast<float>(morphParam->discreteRange));
}

void SwgCuiAvatarCustomizationBase::OnVolumePageSelectionChanged(UIWidget *context)
{
    if (context != m_hairVolumePage)
        return;
    if (m_ignoreHairChange || !m_hairVolumePage->IsVisible())
        return;

    void *const player = viewerLastObject(m_objectViewer);
    if (!player)
        return;
    if (!m_cdata)
        return;

    void *const oldHair = getCurrentHair();
    void *const slotted = chost().getSlottedContainer ? chost().getSlottedContainer(player) : nullptr;
    if (!slotted)
    {
        Warning("no slotted container for player");
        return;
    }

    if (oldHair)
    {
        if (!(chost().slottedRemove && chost().slottedRemove(slotted, oldHair)))                      // vtable +0x2c
        {
            Warning("Failed to remove hair from player model\n");
            return;
        }
        // it probably shouldn't be necessary to do this: it forces TangibleObject's m_containerChangeMap to be correct for the next alter of the creature
        if (host().alterCreature && host().alterCreature(oldHair, 1.0f) && host().concludeCreature)      // vtable +0x10(1.0) / +0x14
            host().concludeCreature(oldHair);
    }

    int index = 0;
    UIWidget *const oldViewer = findViewer(m_hairVolumePage, oldHair, index);
    if (oldViewer)
        m_ownedHairSet.insert(oldHair);

    UIWidget *const viewer = m_hairVolumePage->GetLastSelectedChild();
    if (viewer && isViewer(viewer))
    {
        void *const hairToWear = viewerLastObject(viewer);
        m_ownedHairSet.erase(hairToWear);
        if (hairToWear)
        {
            int arrangementIndex = 0;
            if (chost().slottedGetFirstUnoccupiedArrangement && chost().slottedGetFirstUnoccupiedArrangement(slotted, hairToWear, arrangementIndex))
                if (chost().slottedAdd)
                    chost().slottedAdd(slotted, hairToWear, arrangementIndex);
        }
    }

    // we removed some hair.  It needs to be re-linked to the player model or destroyed
    if (oldHair)
    {
        // the removal of the objects must be processed before the customization is re-linked
        if (host().alterCreature && host().alterCreature(player, 0.0f) && host().concludeCreature)
            host().concludeCreature(player);
        createCustomizationLink(oldHair);
        // none of the hair widgets own it, so destroy it
        if (!oldViewer && host().destroyCreature)
            host().destroyCreature(oldHair);                                                          // deleting destructor
    }

    updateSelectedHairColorState();                                                                   // vtable +0x34
}

void SwgCuiAvatarCustomizationBase::updateSelectedHairColorState()
{
    const CustomizationGroup *const group = findCustomizationGroup(m_currentGroup);
    if (!group || !group->isHair)
        return;                                                                                       // another group: nothing (setGroup lays the pickers out itself)
    {
        void *hair = getCurrentHair();
        if (!hair)
        {
            ObjectVector cov;
            findHairObjects(cov);
            if (!cov.empty())
                hair = cov.front();
        }

        CustomizationData *const cdata = hair && chost().fetchCustomizationData ? chost().fetchCustomizationData(hair) : nullptr;
        if (hair && cdata)
        {
            if (!group->varColors[0].empty())
            {
                // the objects the pickers are linked to now, to be linked again once they have a new target
                const std::vector<NetworkId> idv[2] = { m_colorPicker[0]->getRelated(), m_colorPicker[1]->getRelated() };       // 0xbc vectors
                for (int i = 0; i < 2; ++i)
                {
                    if (!group->isVarColorHair[i] || group->varColors[i].empty())
                        continue;
                    CuiColorPicker *const picker = m_colorPicker[i];
                    CustomizationVariable *const var = CustomizationManager::findVariable(*cdata, group->varColors[i]);
                    picker->getPage().SetVisible(var != nullptr);
                    picker->getPage().SetPropertyBoolean(kPropIsOnHair, true);
                    if (var)
                    {
                        picker->setTarget(chost().getNetworkId ? chost().getNetworkId(hair) : NetworkId(), group->varColors[i], 0, 10000);
                        picker->setText(SwgCuiAvatarCustomizationBase::textPrefix() + group->varColorNames[i]);
                        picker->setRelated(idv[i], true);
                    }
                }
                if (!m_colorPicker[0]->getPage().IsVisible() && !m_colorPicker[1]->getPage().IsVisible())
                    m_compositeColorPicker->SetVisible(false);
                else
                {
                    m_compositeColorPicker->SetVisible(true);
                    m_compositeColorPicker->Pack();                                                     // vtable +0xec
                }
            }
            cdata->release();
        }
    }

    if (m_colorPicker[0])
        m_colorPicker[0]->layoutGrid();
    if (m_colorPicker[1] && m_colorPicker[1]->getPage().IsVisible())
        m_colorPicker[1]->layoutGrid();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCustomizationBase::OnHoverIn(UIWidget *context)
{
    if (context->GetParent() == m_hairVolumePage)
        return;
    if (context->IsA(TUIPage))
    {
        bool isMorphH = false;
        bool isMorphV = false;
        findMorphSlider(*context, isMorphH, isMorphV, m_curMorphParameter, true);                    // a failed search clears m_curMorphParameter
    }
}

void SwgCuiAvatarCustomizationBase::OnHoverOut(UIWidget *context)
{
    if (context->IsA(TUIPage))
    {
        bool isMorphH = false;
        bool isMorphV = false;
        if (findMorphSlider(*context, isMorphH, isMorphV, m_curMorphParameter, true))
            m_curMorphParameter = nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCustomizationBase::update(float deltaTimeSecs)
{
    CuiMediator::update(deltaTimeSecs);

    void *const player = viewerLastObject(m_objectViewer);
    if (!player)
        return;

    if (!m_transitionFinished)
    {
        // the first frame with an avatar: every detail level of the hair and of the avatar is requested, then the transition screen is told that the page is ready
        if (chost().preloadDetailLevels)
        {
            for (ObjectSet::const_iterator it = m_ownedHairSet.begin(); it != m_ownedHairSet.end(); ++it)
                chost().preloadDetailLevels(*it, false);
            chost().preloadDetailLevels(player, true);                                               // and setDetailLevel(0) on the avatar
        }
        else
            unimplemented("SkeletalAppearance2::isDetailLevelAvailable (SwgCuiCustomizationHost::Services::preloadDetailLevels)");
        m_transitionFinished = true;
        SwgCuiLoginHost::signalTransitionReady("AvatarCustomize");
    }

    bool viewDirty = false;

    if (m_morphInProgress)
    {
        const float frameTime = Clock::frameTime();
        int changeCount = 0;
        for (CustomizationGroupVector::iterator it = m_customizationGroups.begin(); it != m_customizationGroups.end(); ++it)
            changeCount += chost().groupIncrementTarget ? chost().groupIncrementTarget(&*it, player, frameTime) : 0;
        m_morphInProgress = (changeCount != 0);

        if (const CustomizationGroup *const group = findCustomizationGroup(m_currentGroup))
        {
            updateSliderVector(m_morphSlidersH, group->horizontal, false);
            updateSliderVector(m_morphSlidersV, group->vertical, false);
        }
        viewDirty = (changeCount != 0);
    }

    if (m_morphParameterModificationMap.empty())
    {
        for (int i = 0; i < 2; ++i)
        {
            CuiColorPicker *const picker = m_colorPicker[i];
            if (picker->isActive() && picker->checkAndResetUserChanged() && m_lastShouldUpdateYawFromColorIndex != i)
            {
                // don't stop here: all the colour pickers are checked
                if (chost().viewerSetCameraYawTarget)
                    chost().viewerSetCameraYawTarget(m_objectViewer, m_defaultCameraYaw, true);
                m_lastShouldUpdateYawFromColorIndex = i;
                m_lastModifiedMorphParameter = nullptr;
            }
        }
    }
    else
    {
        MorphParameter *last = nullptr;
        for (MorphParameterModificationMap::const_iterator it = m_morphParameterModificationMap.begin(); it != m_morphParameterModificationMap.end(); ++it)
        {
            MorphParameter *const param = it->first;
            if (chost().morphUpdate)
                chost().morphUpdate(param, player, it->second);
            param->target = param->current;
            last = param;
            if (param->isScale)
                viewDirty = true;
        }

        if (m_curMorphParameter && m_curMorphParameter == last && m_lastModifiedMorphParameter != last)
        {
            const float yaw = (m_curMorphParameter->cameraYawValid && m_yawOnCustomizationSelection) ? m_curMorphParameter->cameraYaw : m_defaultCameraYaw;
            if (chost().viewerSetCameraYawTarget)
                chost().viewerSetCameraYawTarget(m_objectViewer, yaw, true);
            m_lastModifiedMorphParameter = m_curMorphParameter;
            m_lastShouldUpdateYawFromColorIndex = -1;
        }
        m_morphParameterModificationMap.clear();
    }

    if (viewDirty)
    {
        if (chost().viewerGetCameraLookAtBone && chost().viewerGetCameraLookAtBone(m_objectViewer) == kBoneRoot)
            return;
        SwgCuiCreationUtil::viewerSetViewDirty(m_objectViewer, true);
        if (chost().viewerSetCameraLookAtBoneDirty)
            chost().viewerSetCameraLookAtBoneDirty(m_objectViewer, true);
        if (chost().viewerSetAutoZoomOutOnly)
            chost().viewerSetAutoZoomOutOnly(m_objectViewer, false);
        SwgCuiCreationUtil::viewerSetCameraForceTarget(m_objectViewer, true);
        if (chost().viewerSetCameraZoomInWhileTurn)
            chost().viewerSetCameraZoomInWhileTurn(m_objectViewer, true);
        SwgCuiCreationUtil::viewerRecomputeZoom(m_objectViewer);
        SwgCuiCreationUtil::viewerSetCameraForceTarget(m_objectViewer, false);
        if (chost().viewerSetAutoZoomOutOnly)
            chost().viewerSetAutoZoomOutOnly(m_objectViewer, true);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCustomizationBase::setObject(void *obj, int hairSkillModValue)
{
    if (!obj)
        return;
    setupCustomizationData(obj, hairSkillModValue);
    if (!m_groupButtons.empty())
        OnButtonPressed(m_groupButtons.front());                                                    // callback slot 11: the first tab
}

void *SwgCuiAvatarCustomizationBase::getObject()
{
    void *const object = viewerLastObject(m_objectViewer);
    if (!object)
        return nullptr;
    return chost().isCreature && !chost().isCreature(object) ? nullptr : object;                      // dynamic_cast<CreatureObject *>
}

void SwgCuiAvatarCustomizationBase::findHairObjects(ObjectVector &cov) const
{
    cov.clear();
    UIBaseObject::UIObjectList children;
    m_hairVolumePage->GetChildren(children);
    for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        if (!isViewer(*it))
            continue;
        if (void *const object = viewerLastObject(*it))
            cov.push_back(object);                                                                    // asClientObject()
    }
}

void SwgCuiAvatarCustomizationBase::setupHairStyles(const std::string &templateName, int hairSkillModValue)
{
    m_hairStyleVector.clear();

    m_ignoreHairChange = true;
    m_hairVolumePage->Clear();                                                                       // vtable +0xf0
    m_ignoreHairChange = false;

    std::string dummyDefaultHair;
    if (!(chost().loadHairStyles && chost().loadHairStyles(templateName, m_hairStyleVector, dummyDefaultHair, hairSkillModValue)))
    {
        if (!chost().loadHairStyles)
        {
            if (!templateName.empty())
                unimplemented("CuiCharacterHairManager::loadHairStyles (SwgCuiCustomizationHost::Services::loadHairStyles)");
        }
        else if (!templateName.empty())
            WarningStrictFatal("Error loading hairstyles for template %s", templateName.c_str());
        return;
    }

    if (!m_cdata)
        return;

    UIWidget *selectedViewer = nullptr;

    if (m_allowBald)
    {
        // the bald hair style
        UIWidget *const defaultViewer = chost().createViewer ? chost().createViewer() : nullptr;
        if (defaultViewer)
        {
            defaultViewer->CopyPropertiesFrom(*m_sampleHairBox);                                     // vtable +0x3c
            defaultViewer->SetVisible(true);
            defaultViewer->SetTooltip(SwgCuiLoginUtil::uiTextUI("hairstyle_bald"));
            defaultViewer->AddCallback(this);
            defaultViewer->SetSelectable(true);
            m_hairVolumePage->AddChild(defaultViewer);                                               // vtable +0x40
            defaultViewer->Link();                                                                   // vtable +0x68
            selectedViewer = defaultViewer;
        }
        else
            unimplemented("CuiWidget3dObjectListViewer::CuiWidget3dObjectListViewer (SwgCuiCustomizationHost::Services::createViewer)");
    }

    void *const currentHair = getCurrentHair();

    for (HairStyleVector::const_iterator it = m_hairStyleVector.begin(); it != m_hairStyleVector.end(); ++it)
    {
        const std::string &hairTemplateName = *it;
        void *hair = nullptr;

        if (currentHair && hairTemplateName == SwgCuiCreationUtil::objectTemplateName(currentHair))   // string compare
            hair = currentHair;
        else
        {
            hair = chost().createObject ? chost().createObject(hairTemplateName) : nullptr;
            if (!hair)
                Warning("Invalid hair object template '%s' specified for player template '%s'.", hairTemplateName.c_str(), templateName.c_str());
            else
            {
                if (chost().assignClientNetworkId)
                    chost().assignClientNetworkId(hair);
                if (chost().endBaselines)
                    chost().endBaselines(hair);                                                      // vtable +0x7c
            }
        }

        if (!hair)
            continue;

        createCustomizationLink(hair);

        UIWidget *const viewer = chost().createObjectIcon ? chost().createObjectIcon(hair) : nullptr;
        if (!viewer)
        {
            unimplemented("CuiIconManager::createObjectIcon (SwgCuiCustomizationHost::Services::createObjectIcon)");
            continue;
        }
        // the UI owns the viewer, so it has to alter the object
        if (chost().viewerSetAlterObjects)
            chost().viewerSetAlterObjects(viewer, true);
        if (host().viewerSetCameraLodBias)
            host().viewerSetCameraLodBias(viewer, 100.0f);
        if (host().viewerSetCameraLodBiasOverride)
            host().viewerSetCameraLodBiasOverride(viewer, true);
        viewer->CopyPropertiesFrom(*m_sampleHairBox);

        Unicode::String name = chost().getLocalizedName ? chost().getLocalizedName(hair) : Unicode::String();
        if (debugShowCustomizationPaths())
        {
            name.push_back(static_cast<Unicode::unicode_char_t>('\n'));
            name += Unicode::narrowToWide(SwgCuiCreationUtil::objectTemplateName(hair));
            name.push_back(static_cast<Unicode::unicode_char_t>('\n'));
            if (!(chost().hasAppearance && chost().hasAppearance(hair)))
                name += Unicode::narrowToWide(std::string("No appearance"));
            else
            {
                const std::string atn = chost().getAppearanceTemplateName ? chost().getAppearanceTemplateName(hair) : std::string();
                name += Unicode::narrowToWide(atn.empty() ? std::string("No appearance template name") : atn);
            }
        }
        viewer->SetTooltip(SwgCuiLoginUtil::toUIString(name));
        SwgCuiCreationUtil::viewerSetPaused(viewer, false);
        viewer->SetVisible(true);
        viewer->AddCallback(this);
        viewer->SetSelectable(true);
        m_hairVolumePage->AddChild(viewer);
        viewer->Link();

        if (currentHair == hair)
            selectedViewer = viewer;
        else
            m_ownedHairSet.insert(hair);
    }

    if (selectedViewer)
    {
        m_ignoreHairChange = true;
        m_hairVolumePage->SetSelection(selectedViewer, true);
        m_hairVolumePage->Pack();                                                                    // vtable +0xec
        m_ignoreHairChange = false;
        if (chost().volumePageCenterChild)
            chost().volumePageCenterChild(m_hairVolumePage, selectedViewer);
        else
            unimplemented("UIVolumePage::CenterChild (SwgCuiCustomizationHost::Services::volumePageCenterChild)");
    }

    updateSelectedHairColorState();                                                                  // vtable +0x34
}

void *SwgCuiAvatarCustomizationBase::getCurrentHair()
{
    void *const creature = getObject();                                                              // the CreatureObject of the viewer
    if (!creature)
        return nullptr;
    return chost().getObjectInSlot ? chost().getObjectInSlot(creature, kSlotHair) : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCustomizationBase::setupCustomizationGroups(void *object)
{
    Unicode::String species = Unicode::narrowToWide(SwgCuiCreationUtil::objectTemplateName(object));
    std::string species_gender;

    // "...shared_<species>_<gender>.iff": the species and gender of the template
    static const Unicode::String kShared = Unicode::narrowToWide(std::string("shared_"));
    static const Unicode::String kIff = Unicode::narrowToWide(std::string(".iff"));
    const Unicode::String::size_type sharedPos = species.find(kShared, 0);
    const Unicode::String::size_type iffPos = species.find(kIff, 0);
    if (sharedPos != Unicode::String::npos && iffPos != Unicode::String::npos)
    {
        const Unicode::String::size_type start = sharedPos + kShared.size();
        species = species.substr(start, iffPos - start);
        species_gender = Unicode::wideToNarrow(species);
        species = Unicode::narrowToWide(std::string("creature.")) + species;
    }

    m_allowBald = CustomizationManager::getAllowBald(species_gender);

    const CustomizationManager::CustomizationSpeciesMap &customizationMap = CustomizationManager::getCustomizationSpeciesMap(species_gender);
    for (CustomizationManager::CustomizationSpeciesMap::const_iterator i = customizationMap.begin(); i != customizationMap.end(); ++i)
    {
        CustomizationGroup group;
        if (!(chost().createCustomizationGroup && m_cdata && chost().createCustomizationGroup(object, *m_cdata, species_gender, i->first, i->second, &group)))
        {
            if (!chost().createCustomizationGroup)
                unimplemented("SwgCuiAvatarCustomizationBase::CustomizationGroup::CustomizationGroup (SwgCuiCustomizationHost::Services::createCustomizationGroup)");
            continue;
        }
        m_customizationGroups.push_back(group);
    }
}

void SwgCuiAvatarCustomizationBase::setupCustomizationGroupButtons()
{
    m_compositeGroups->Clear();                                                                      // vtable +0xf0
    m_groupButtons.clear();

    for (CustomizationGroupVector::const_iterator it = m_customizationGroups.begin(); it != m_customizationGroups.end(); ++it)
    {
        const CustomizationGroup &group = *it;
        UIButton *const dupe = static_cast<UIButton *>(m_sampleGroupButton->DuplicateObject());      // vtable +0x6c
        dupe->SetText(SwgCuiLoginUtil::toUIString(textPrefix() + group.name));
        dupe->AddCallback(this);
        dupe->SetProperty(UIWidget::PropertyName::PackSize, SwgCuiLoginUtil::narrowToUI("1,f"));     // vtable +0x2c
        dupe->SetName(Unicode::wideToNarrow(group.name));
        dupe->SetVisible(true);
        m_compositeGroups->AddChild(dupe);
        dupe->Link();
        m_groupButtons.push_back(dupe);
    }
}

SwgCuiAvatarCustomizationBase::CustomizationGroup *SwgCuiAvatarCustomizationBase::findCustomizationGroup(const std::string &groupName)
{
    for (CustomizationGroupVector::iterator it = m_customizationGroups.begin(); it != m_customizationGroups.end(); ++it)
        if (equalsNoCase(it->name, groupName))
            return &*it;
    return nullptr;
}

const SwgCuiAvatarCustomizationBase::CustomizationGroup *SwgCuiAvatarCustomizationBase::findCustomizationGroup(const std::string &groupName) const
{
    return const_cast<SwgCuiAvatarCustomizationBase *>(this)->findCustomizationGroup(groupName);
}

SwgCuiAvatarCustomizationBase::CustomizationGroup *SwgCuiAvatarCustomizationBase::findHairCustomizationGroup()
{
    for (CustomizationGroupVector::iterator it = m_customizationGroups.begin(); it != m_customizationGroups.end(); ++it)
        if (it->isHair)
            return &*it;
    return nullptr;
}

const SwgCuiAvatarCustomizationBase::CustomizationGroup *SwgCuiAvatarCustomizationBase::findHairCustomizationGroup() const
{
    return const_cast<SwgCuiAvatarCustomizationBase *>(this)->findHairCustomizationGroup();
}

void SwgCuiAvatarCustomizationBase::setupPageMorph()
{
    if (!m_pageMorph->IsVisible())
        return;
    if (const CustomizationGroup *const group = findCustomizationGroup(m_currentGroup))
    {
        setupPageMorphWidgets(m_morphSliderPagesH, group->horizontal);
        setupPageMorphWidgets(m_morphSliderPagesV, group->vertical);
    }
    updateMorphSliders(false);
}

void SwgCuiAvatarCustomizationBase::updateMorphSliders(bool notify)
{
    if (!m_pageMorph->IsVisible())
        return;
    if (const CustomizationGroup *const group = findCustomizationGroup(m_currentGroup))
    {
        updateSliderVector(m_morphSlidersH, group->horizontal, notify);
        updateSliderVector(m_morphSlidersV, group->vertical, notify);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCustomizationBase::setGroup(const std::string &groupName)
{
    const CustomizationGroup *const group = findCustomizationGroup(groupName);
    const bool groupChanged = (m_currentGroup != groupName);

    if (!group)
    {
        SwgCuiCreationUtil::clearText(*m_textCurrentGroup);
        m_textCurrentGroup->SetVisible(false);
        m_currentGroup = groupName;
        m_curMorphParameter = nullptr;
        if (!m_currentGroup.empty())
            Warning("No group: %s", groupName.c_str());
        if (!m_disableSubPagesWhenNotSelected)
        {
            m_pageHair->SetVisible(false);
            m_pageMorph->SetVisible(false);
            m_compositeColorPicker->SetVisible(false);
        }
        return;
    }

    if (m_customizationGroupNameVisible)
    {
        m_textCurrentGroup->SetText(SwgCuiLoginUtil::toUIString(group->name));
        m_textCurrentGroup->SetVisible(true);
    }
    m_currentGroup = Unicode::wideToNarrow(group->name);
    m_curMorphParameter = nullptr;

    // the hair page
    if (group->isHair)
    {
        m_pageHair->SetVisible(true);
        m_pageHair->SetEnabled(true);
    }
    else if (m_disableSubPagesWhenNotSelected)
        m_pageHair->SetEnabled(false);
    else
        m_pageHair->SetVisible(false);

    // the morph sliders page
    if (group->horizontal.empty() && group->vertical.empty())
    {
        if (m_disableSubPagesWhenNotSelected)
            m_pageMorph->SetEnabled(false);
        else
            m_pageMorph->SetVisible(false);
    }
    else
    {
        m_pageMorph->SetEnabled(true);
        m_pageMorph->SetVisible(true);
        setupPageMorph();
    }

    // the colour pickers
    if (group->varColors[0].empty())
        m_compositeColorPicker->SetVisible(false);
    else
    {
        m_compositeColorPicker->SetVisible(true);
        m_colorPicker[0]->getPage().SetVisible(false);
        m_colorPicker[1]->getPage().SetVisible(false);
        m_colorPicker[0]->getPage().SetPropertyBoolean(kPropIsOnHair, false);
        m_colorPicker[1]->getPage().SetPropertyBoolean(kPropIsOnHair, false);

        void *hairTarget = nullptr;
        ObjectVector cov;
        findHairObjects(cov);
        if (group->isHair)
        {
            hairTarget = getCurrentHair();
            if (!hairTarget && !cov.empty())
                hairTarget = cov.front();
        }
        void *const target = getObject();

        std::vector<NetworkId> idv;
        if (group->isHair && chost().getNetworkId)
            for (size_t i = 0; i < cov.size(); ++i)
                idv.push_back(chost().getNetworkId(cov[i]));                                         // Watcher<TangibleObject>

        void *const targets[2] = { group->isVarColorHair[0] ? hairTarget : target, group->isVarColorHair[1] ? hairTarget : target };

        if (targets[0])
        {
            for (int i = 0; i < 2; ++i)
            {
                if (i == 1 && (group->varColors[1].empty() || !targets[1]))
                    break;
                if (!group->isVarColorHair[i])
                {
                    m_colorPicker[i]->getPage().SetVisible(true);
                    m_colorPicker[i]->setTarget(chost().getNetworkId ? chost().getNetworkId(targets[i]) : NetworkId(), group->varColors[i], 0, 10000);
                    m_colorPicker[i]->setText(textPrefix() + group->varColorNames[i]);
                }
                else
                    m_colorPicker[i]->setRelated(idv, false);
            }

            m_compositeColorPicker->ForcePackChildren();
            if (m_colorPicker[0])
                m_colorPicker[0]->layoutGrid();
            if (m_colorPicker[1] && m_colorPicker[1]->getPage().IsVisible())
                m_colorPicker[1]->layoutGrid();
        }

        if (group->isHair)
            updateSelectedHairColorState();                                                           // vtable +0x34
    }

    if (groupChanged)
    {
        // the camera follows the group: look at its bone, fit it, face the group's yaw
        if (chost().viewerSetCameraLookAtBone)
            chost().viewerSetCameraLookAtBone(m_objectViewer, group->cameraLookAtBone);
        if (chost().viewerSetFitDistanceFactor)
            chost().viewerSetFitDistanceFactor(m_objectViewer, group->cameraZoomFactor);
        const bool isRoot = group->cameraLookAtBone.empty() || _stricmp(group->cameraLookAtBone.c_str(), kBoneRoot) == 0;
        if (chost().viewerSetCameraCompensateScale)
            chost().viewerSetCameraCompensateScale(m_objectViewer, isRoot);
        const float yaw = (group->cameraYawValid && m_yawOnCustomizationSelection) ? group->cameraYaw : m_defaultCameraYaw;
        if (chost().viewerSetCameraYawTarget)
            chost().viewerSetCameraYawTarget(m_objectViewer, yaw, true);
        if (chost().viewerSetAutoZoomOutOnly)
            chost().viewerSetAutoZoomOutOnly(m_objectViewer, false);
        SwgCuiCreationUtil::viewerRecomputeZoom(m_objectViewer);
        if (chost().viewerSetAutoZoomOutOnly)
            chost().viewerSetAutoZoomOutOnly(m_objectViewer, true);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCustomizationBase::attachToMorphWidgets(PageVector &pages, SliderVector &sliders, const UIPage &pageMorph) const
{
    UIBaseObject::UIObjectList children;
    pageMorph.GetChildren(children);
    for (UIBaseObject::UIObjectList::const_iterator it = children.begin(); it != children.end(); ++it)
    {
        UIPage *const page = dynamic_cast<UIPage *>(*it);
        if (!page)
            continue;
        page->Attach(nullptr);                                                                       // vtable +0x10
        pages.push_back(page);
        UISliderbar *const bar = dynamic_cast<UISliderbar *>(page->GetChild("slider"));              // vtable +0x4c
        if (bar)
        {
            bar->Attach(nullptr);
            sliders.push_back(bar);
        }
    }
}

void SwgCuiAvatarCustomizationBase::manageMorphSliderCallbacks(bool onOff)
{
    manageMorphSliderCallbacks(m_morphSlidersH, m_morphSliderPagesH, onOff);
    manageMorphSliderCallbacks(m_morphSlidersV, m_morphSliderPagesV, onOff);
}

void SwgCuiAvatarCustomizationBase::manageMorphSliderCallbacks(SliderVector &sliders, PageVector &pages, bool onOff)
{
    for (SliderVector::iterator it = sliders.begin(); it != sliders.end(); ++it)
    {
        if (onOff)
            (*it)->AddCallback(this);
        else
            (*it)->RemoveCallback(this);
    }
    for (PageVector::iterator it = pages.begin(); it != pages.end(); ++it)
    {
        if (onOff)
            (*it)->AddCallback(this);
        else
            (*it)->RemoveCallback(this);
    }
}

void SwgCuiAvatarCustomizationBase::detachFromMorphWidgets()
{
    for (PageVector::iterator it = m_morphSliderPagesH.begin(); it != m_morphSliderPagesH.end(); ++it)
        (*it)->Detach(nullptr);                                                                      // vtable +0x14
    m_morphSliderPagesH.clear();
    for (PageVector::iterator it = m_morphSliderPagesV.begin(); it != m_morphSliderPagesV.end(); ++it)
        (*it)->Detach(nullptr);
    m_morphSliderPagesV.clear();
    for (SliderVector::iterator it = m_morphSlidersH.begin(); it != m_morphSlidersH.end(); ++it)
        (*it)->Detach(nullptr);
    m_morphSlidersH.clear();
    for (SliderVector::iterator it = m_morphSlidersV.begin(); it != m_morphSlidersV.end(); ++it)
        (*it)->Detach(nullptr);
    m_morphSlidersV.clear();
}

UISliderbar *SwgCuiAvatarCustomizationBase::findMorphSlider(UIWidget &widget, bool &isMorphH, bool &isMorphV, MorphParameter *&morphParam, bool outputWarning)
{
    UIWidget *current = &widget;
    for (;;)
    {
        if (current->IsA(TUISliderbar))
        {
            const SliderVector::iterator sliderH = std::find(m_morphSlidersH.begin(), m_morphSlidersH.end(), static_cast<UISliderbar *>(current));
            const SliderVector::iterator sliderV = std::find(m_morphSlidersV.begin(), m_morphSlidersV.end(), static_cast<UISliderbar *>(current));
            isMorphH = (sliderH != m_morphSlidersH.end());
            isMorphV = (sliderV != m_morphSlidersV.end());
            if ((isMorphH || isMorphV) && current->GetParent())
            {
                if (CustomizationGroup *const group = findCustomizationGroup(m_currentGroup))
                {
                    const std::string &paramName = current->GetParent()->GetName();
                    UISliderbar *slider;
                    if (isMorphH)
                    {
                        morphParam = findMorphParam(paramName, group->horizontal);
                        slider = *sliderH;
                    }
                    else
                    {
                        morphParam = findMorphParam(paramName, group->vertical);
                        slider = *sliderV;
                    }
                    if (!morphParam && outputWarning)
                        Warning("Unable to find morph param '%s' for '%s'", paramName.c_str(), m_currentGroup.c_str());
                    return slider;
                }
            }
            break;
        }

        // a page of a slider: continue with its slider (the warning is always output)
        if (!current->IsA(TUIWidget))
            break;
        const PageVector::iterator pageH = std::find(m_morphSliderPagesH.begin(), m_morphSliderPagesH.end(), static_cast<UIPage *>(current));
        const PageVector::iterator pageV = std::find(m_morphSliderPagesV.begin(), m_morphSliderPagesV.end(), static_cast<UIPage *>(current));
        isMorphH = (pageH != m_morphSliderPagesH.end());
        isMorphV = (pageV != m_morphSliderPagesV.end());
        UISliderbar *slider = nullptr;
        if (isMorphH)
            slider = m_morphSlidersH[static_cast<size_t>(pageH - m_morphSliderPagesH.begin())];
        else if (isMorphV)
            slider = m_morphSlidersV[static_cast<size_t>(pageV - m_morphSliderPagesV.begin())];
        else
            break;
        if (!slider)
            break;
        outputWarning = true;
        current = slider;
    }
    morphParam = nullptr;
    return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCustomizationBase::randomizeHairColors(const std::string &varName, int value)
{
    if (varName.empty())
        return;

    ObjectVector cov;
    findHairObjects(cov);

    bool done = false;
    int v = value;
    for (ObjectVector::iterator it = cov.begin(); it != cov.end() && !done; ++it)
    {
        CustomizationData *const cdata = chost().fetchCustomizationData ? chost().fetchCustomizationData(*it) : nullptr;
        if (!cdata)
            continue;
        CustomizationManager::PathType type = CustomizationManager::PT_none;
        PaletteColorCustomizationVariable *const var = dynamic_cast<PaletteColorCustomizationVariable *>(CustomizationManager::findVariable(*cdata, varName, type));
        if (var)
        {
            if (const PaletteArgb *const palette = var->fetchPalette())
            {
                const SharedImageDesignerManager::PaletteValues paletteValues = paletteValuesNotADesigner(palette);
                int rangeBegin = 0;
                int rangeEnd = 0;
                var->getRange(rangeBegin, rangeEnd);                                                  // vtable +0x24
                if (paletteValues.maxIndex < rangeEnd)
                    rangeEnd = paletteValues.maxIndex;
                if (v < 0)
                    v = rangeEnd != rangeBegin ? randomInt() % (rangeEnd - rangeBegin) + rangeBegin : rangeBegin;     // idiv (the original divides by zero for an empty range)
                var->setValue(v);                                                                     // vtable +0x20
                palette->release();
            }
            // shared variables are handled by the linking of customization datas
            if (type == CustomizationManager::PT_shared)
                done = true;
        }
        cdata->release();
    }
}

void SwgCuiAvatarCustomizationBase::createCustomizationLink(void *wearable)
{
    if (!m_cdata)
        return;
    CustomizationData *const wearableCd = chost().fetchCustomizationData ? chost().fetchCustomizationData(wearable) : nullptr;
    if (wearableCd)
    {
        wearableCd->mountRemoteCustomizationData(*m_cdata, CustomizationManager::cms_shared_owner, CustomizationManager::cms_shared_owner_no_slash);
        wearableCd->release();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiAvatarCustomizationBase::randomize(bool all)
{
    playSound(kSoundButtonRandom);

    const Unicode::String wideCurrentGroup = Unicode::narrowToWide(m_currentGroup);

    typedef std::map<std::string, int> StringIntMap;
    StringIntMap colorValues;
    StringIntMap colorValuesLinked;
    StringIntMap hairColorValues;
    std::string hairColorVarNames[2];
    bool currentGroupChanged = false;

    // (the original dereferences m_cdata only for the colour variables: the morph / hair style randomization and m_morphInProgress do not need it)
    for (CustomizationGroupVector::iterator it = m_customizationGroups.begin(); it != m_customizationGroups.end(); ++it)
    {
        CustomizationGroup &group = *it;
        if (!all && group.name != wideCurrentGroup)
            continue;

        if (chost().randomizeGroup)
            chost().randomizeGroup(&group, !all);
        else
            unimplemented("SwgCuiAvatarCustomizationBase::CustomizationGroup::randomize (SwgCuiCustomizationHost::Services::randomizeGroup)");

        // randomize the hair style
        if (group.isHair && m_hairVolumePage)
        {
            UIBaseObject::UIObjectList children;
            m_hairVolumePage->GetChildren(children);
            m_hairVolumePage->SetSelectionIndex(randomInt() % (static_cast<int>(children.size()) + 1));
        }

        // store the hair colour variables names
        if (group.isHair || group.isColorLinkedToHair)
        {
            hairColorVarNames[0] = group.varColorLinkedToHair[0];
            hairColorVarNames[1] = group.varColorLinkedToHair[1];
        }

        // randomize the colours that are not the hair's
        bool found = false;
        for (int i = 0; i < 2; ++i)
        {
            if (group.varColors[i].empty() || group.isVarColorHair[i])
                continue;
            found = true;
            if (!(group.isColorRandomizable[i] || (!all && group.isColorRandomizableGroup[i])))
                continue;

            // a colour is not randomized twice
            int value = 0;
            const StringIntMap::const_iterator known = colorValues.find(group.varColors[i]);
            if (known == colorValues.end())
            {
                PaletteColorCustomizationVariable *const var = m_cdata ? dynamic_cast<PaletteColorCustomizationVariable *>(CustomizationManager::findVariable(*m_cdata, group.varColors[i])) : nullptr;
                const PaletteArgb *const palette = var ? var->fetchPalette() : nullptr;
                if (palette)
                {
                    const SharedImageDesignerManager::PaletteValues paletteValues = paletteValuesNotADesigner(palette);
                    int rangeBegin = 0;
                    int rangeEnd = 0;
                    var->getRange(rangeBegin, rangeEnd);
                    if (paletteValues.maxIndex < rangeEnd)
                        rangeEnd = paletteValues.maxIndex;
                    value = rangeEnd != rangeBegin ? randomInt() % (rangeEnd - rangeBegin) + rangeBegin : rangeBegin;     // idiv; the original faults on an empty range
                    var->setValue(value);
                    colorValues[group.varColors[i]] = value;
                    if (!group.varColorLinkedToSelf[i][0].empty())
                        colorValuesLinked[group.varColorLinkedToSelf[i][0]] = value;
                    if (!group.varColorLinkedToSelf[i][1].empty())
                        colorValuesLinked[group.varColorLinkedToSelf[i][1]] = value;
                    palette->release();
                }
            }
            else
                value = known->second;

            if (group.isColorLinkedToHair)
                hairColorValues[group.varColorLinkedToHair[i]] = value;
        }

        if (found && group.name == wideCurrentGroup)
            currentGroupChanged = true;
    }

    // bring the linked variables up to spec
    for (StringIntMap::const_iterator it = colorValuesLinked.begin(); it != colorValuesLinked.end() && m_cdata; ++it)
        if (PaletteColorCustomizationVariable *const var = dynamic_cast<PaletteColorCustomizationVariable *>(CustomizationManager::findVariable(*m_cdata, it->first)))
            var->setValue(it->second);

    // don't randomize the hair colour twice
    if (hairColorVarNames[0] == hairColorVarNames[1])
        hairColorVarNames[1].clear();

    // update or randomize the hair colours as needed
    for (int i = 0; i < 2; ++i)
    {
        if (hairColorVarNames[i].empty())
            continue;
        const StringIntMap::const_iterator it = hairColorValues.find(hairColorVarNames[i]);
        randomizeHairColors(hairColorVarNames[i], it == hairColorValues.end() ? -1 : it->second);
    }

    if (currentGroupChanged)
        setGroup(std::string(m_currentGroup));                                                        // vtable +0x30 (the original passes the member itself)

    updateSelectedHairColorState();                                                                   // vtable +0x34
    m_morphInProgress = true;
}

void SwgCuiAvatarCustomizationBase::resetDefaults()
{
    for (CustomizationGroupVector::iterator it = m_customizationGroups.begin(); it != m_customizationGroups.end(); ++it)
    {
        for (size_t i = 0; i < it->horizontal.size(); ++i)
            it->horizontal[i].current = it->horizontal[i].theDefault;                                // +0x30 <- +0x34
        for (size_t i = 0; i < it->vertical.size(); ++i)
            it->vertical[i].current = it->vertical[i].theDefault;
    }
    const std::string currentGroup = m_currentGroup;
    setGroup(std::string());
    setGroup(currentGroup);
}
